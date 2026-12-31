"""
File: test_trace.py
Created Date: Wednesday, December 23rd 2026, 6:27:58 pm
Author: Zentetsu

----

Last Modified: Thu Dec 31 2026
Modified By: Zentetsu

----

Project: CorState
Copyright (c) 2026 Zentetsu

----

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.

----

HISTORY:
Date      	By	Comments
----------	---	---------------------------------------------------------
"""  # noqa

"""The trace of a run and its file: rules T1 to T12, B21 and B22."""

import json
import os
import re
import sys
import threading
import time
import types
import unittest
from unittest import mock

from corstate import FINAL, INITIAL, ErrorCode, SMError, Status
from corstate.corstate_error import SMArgumentError, SMFileError, SMNestedCallError, SMTraceError
from corstate.trace import Room

from .support import FolderTest, Robot

RULES = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "docs", "BEHAVIOR.md")
NAME = "robot.trace.jsonl"


class TraceTest(FolderTest):
    """A trace is recorded with a clock that the test moves by hand, then read from its file."""

    def setUp(self):
        """Replace the clock of the trace, which gives microseconds from `now`."""
        super().setUp()
        self.now = 0
        clock = types.SimpleNamespace(monotonic_ns=lambda: 5000000123 + self.now * 1000, gmtime=time.gmtime, strftime=lambda text, _: "2026-12-23T10:12:03Z")
        patch = mock.patch("corstate.trace.time", clock)
        patch.start()
        self.addCleanup(patch.stop)

    def make_waiting_robot(self, answers=None):
        """Make a machine that waits in state 1 as long as its evaluation 1 is false.

        Args:
            answers (list, optional): results of the evaluation 1, one by one. Defaults to None: always false.

        Returns:
            Robot: machine of the states 1 and 2

        """
        robot = Robot()
        robot.add_state(1)
        robot.add_state(2)
        robot.add_transition(0, INITIAL, 1)
        robot.add_transition(1, 1, 2, (lambda: answers.pop(0)) if answers else (lambda: False))
        robot.add_transition(2, 1, 1)
        robot.add_transition(3, 2, FINAL)
        return robot

    def make_ring(self, count=3):
        """Make a machine that goes round its states, each step with two events and none like the one before.

        Args:
            count (int, optional): number of states. Defaults to 3.

        Returns:
            Robot: machine, whose transition n leaves the state n - 1

        """
        robot = Robot()
        for state_id in range(count):
            robot.add_state(state_id)
            robot.add_transition(state_id + 1, state_id, (state_id + 1) % count)
        robot.add_transition(0, INITIAL, 0)
        return robot

    def run_steps(self, robot, count, duration=10):
        """Run some steps, and move the clock after each one.

        Args:
            robot (Robot): machine
            count (int): number of steps
            duration (int, optional): microseconds. Defaults to 10.

        """
        for _ in range(count):
            robot.machine.step()
            self.now += duration

    def save(self, robot):
        """Save the trace and read it.

        Args:
            robot (Robot): machine

        Returns:
            tuple: first line, and list of the others

        """
        robot.machine.save_trace(NAME)
        lines = [json.loads(line) for line in self.read(NAME).splitlines()]
        return lines[0], lines[1:]

    def test_example_of_the_rules(self):
        """The file of the example is written byte for byte, for a machine built by hand (T5, T8, The trace file)."""
        with open(RULES, encoding="utf-8") as file:
            expected = re.search(r"### The trace file.*?```json\n(.*?)```", file.read(), re.DOTALL).group(1)
        robot = Robot()
        for state_id, parent_id in ((6, None), (1, None), (2, None), (3, None), (5, 3), (4, 3)):
            robot.add_state(state_id, parent_id, state_id == 3)
        found, lost, done = iter([False] * 2 + [True]), iter([True]), iter([False] * 3999 + [True])
        ends = [(INITIAL, 1), (1, 2), (2, 3, lambda: next(found)), (2, 2), (-3, 4), (4, 5), (5, -3, lambda: next(done)), (5, 5), (3, 6, lambda: next(lost)), (3, 6, lambda: False, True), (6, FINAL)]
        for transition_id, values in enumerate(ends):
            robot.add_transition(transition_id, *values)

        times = [0, 2150, 104300, 205900, 307200, 307260, 412800, 446100]
        for wait in [33180, 34050] + [33333] * 3995:
            times.append(times[-1] + wait)
        times += [133712400, 133745700, 133745760, 133751900]
        robot.machine.start_trace(100)
        for self.now in times:
            status = robot.machine.step()
        self.assertIs(status, Status.FINISHED)
        robot.machine.save_trace(NAME)
        self.assertEqual(self.read(NAME), expected)

    def test_nothing_without_trace(self):
        """Without a trace nothing is recorded, and with one the machine does and reports the same (T1, T3)."""
        logs = []
        for is_traced in (False, True):
            robot = self.make_waiting_robot([False, False, True])
            reports = []
            robot.machine.set_report_handler(lambda _, event, reports=reports: reports.append(event))
            if is_traced:
                robot.machine.start_trace(1)
            else:
                with self.assertRaises(SMTraceError) as caught:
                    robot.machine.save_trace(NAME)
                self.assertEqual(caught.exception.code, ErrorCode.NO_TRACE)
                self.assertEqual(os.listdir(), [])
            self.assertIs(robot.machine.start(), Status.FINISHED)
            logs.append((robot.take_log(), reports, robot.machine.get_error()))
        self.assertEqual(logs[0], logs[1])

    def test_handler_is_free(self):
        """The trace records the same with a handler, without one, and when it changes (T3)."""
        contents = []
        for handler in (None, lambda machine, event: machine.set_report_handler(None)):
            robot = self.make_waiting_robot([False, True])
            robot.machine.start_trace(100)
            robot.machine.set_report_handler(handler)
            robot.machine.start()
            robot.machine.save_trace(NAME)
            contents.append(self.read(NAME))
        self.assertEqual(contents[0], contents[1])
        self.assertEqual(contents[0].count("\n"), 5)

    def test_steps_without_report(self):
        """A step after the end or an error is not recorded (T3)."""
        blocked = Robot()
        blocked.add_state(1)
        blocked.add_transition(0, INITIAL, 1, lambda: False)
        for robot in (self.make_waiting_robot([True]), blocked):
            robot.machine.start_trace(100)
            while robot.machine.step() is Status.RUNNING:
                pass
            before = self.save(robot)
            self.run_steps(robot, 3)
            self.assertEqual(self.save(robot), before)

    def test_oldest_steps_are_lost(self):
        """Whole steps are dropped from the oldest, and counted (T2, T4)."""
        for size in range(2, 12):
            with self.subTest(size=size):
                robot = self.make_ring()
                robot.machine.start_trace(size)
                self.run_steps(robot, 20)
                header, steps = self.save(robot)
                self.assertEqual(len(steps), size // 2)
                self.assertEqual(header["lost"], 20 - size // 2)
                self.assertEqual([step["events"][0]["transition"] for step in steps], [1 + (number - 1) % 3 for number in range(20 - size // 2, 20)])

    def test_exact_room(self):
        """The mark of the start is an event of its step, and nothing is lost before the room is full (T4)."""
        for size, lost_count in ((7, 0), (6, 1)):
            robot = self.make_ring()
            robot.machine.start_trace(size)
            self.run_steps(robot, 3)
            header, steps = self.save(robot)
            self.assertEqual((header["lost"], len(steps)), (lost_count, 3 - lost_count))

    def test_lost_group(self):
        """An entry that is dropped counts for all of its steps (T4)."""
        robot = self.make_waiting_robot([False] * 9 + [True])
        robot.machine.start_trace(4)
        robot.machine.start()
        header, steps = self.save(robot)
        self.assertEqual(header["lost"], 1 + 9)
        self.assertEqual([step["events"] for step in steps], [[{"transition": 1}, {"enter": 2}], [{"transition": 3}, {"end": True}]])

    def test_step_larger_than_the_room(self):
        """A step with more events than the room is lost with all those before it, and the next ones are recorded (T4)."""
        robot = Robot()
        robot.add_state(1)
        robot.add_state(2, None, True)
        robot.add_state(3, 2, True)
        robot.add_state(4, 3)
        for transition_id, origin, target in ((0, INITIAL, 1), (1, 1, 4), (2, 4, 1)):
            robot.add_transition(transition_id, origin, target)
        robot.machine.start_trace(3)
        for lost_count, step_count in ((0, 1), (2, 0), (2, 1), (4, 0), (4, 1)):
            self.run_steps(robot, 1)
            header, steps = self.save(robot)
            self.assertEqual((header["lost"], len(steps)), (lost_count, step_count))

    def test_room_stays_bounded(self):
        """What is kept does not grow with the length of the run, grouped or not (T2)."""
        for grouped in (True, False):
            robot = self.make_ring(2)
            robot.machine.start_trace(10, grouped)
            self.run_steps(robot, 3000)
            header, steps = self.save(robot)
            self.assertEqual((header["lost"], sum(len(step["events"]) for step in steps)), (2995, 10))

    def test_grouped(self):
        """Equal steps in a row are one entry with their rhythm, and a step taken once has no count (T5)."""
        robot = self.make_waiting_robot([False] * 4 + [True])
        robot.machine.start_trace(100)
        for duration in (5, 30, 10, 20, 7, 1, 1):
            self.run_steps(robot, 1, duration)
        steps = self.save(robot)[1]
        self.assertEqual(steps[1], {"t": 5, "events": [{"transition": 2}, {"enter": 1}], "count": 4, "last": 65, "shortest": 10, "longest": 30})
        self.assertEqual([list(step) for step in (steps[0], steps[2], steps[3])], [["t", "events"]] * 3)

    def test_not_grouped(self):
        """Without grouping each step has its line, and the first line says it after `lost` (T11)."""
        robot = self.make_waiting_robot([False] * 4 + [True])
        robot.machine.start_trace(100, grouped=False)
        self.run_steps(robot, 7)
        header, steps = self.save(robot)
        self.assertEqual(list(header), ["corstate_trace", "date", "lost", "grouped", "states", "transitions"])
        self.assertIs(header["grouped"], False)
        self.assertEqual([step["t"] for step in steps], [0, 10, 20, 30, 40, 50, 60])
        self.assertNotIn("count", self.read(NAME))
        robot.machine.start_trace(100, True)
        self.assertNotIn("grouped", self.save(robot)[0])

    def test_runs(self):
        """Each run goes on in the same trace after a mark, also with start and after a stop (T6)."""
        robot = self.make_waiting_robot()
        robot.machine.start_trace(100)
        self.run_steps(robot, 1)
        robot.machine.restart()
        self.run_steps(robot, 1)
        robot.machine.stop()
        self.assertIs(robot.machine.step(), Status.FINISHED)
        robot.machine.stop()
        robot.machine.start()
        steps = self.save(robot)[1]
        self.assertEqual([step["events"] for step in steps], [[{"start": True}, {"transition": 0}, {"enter": 1}], [{"end": True}], [{"start": True}, {"end": True}]])
        self.assertEqual(steps[0]["count"], 2)

    def test_turned_on_during_a_run(self):
        """A trace turned on between two steps has no mark for the run that goes on (T6), and turning it on again begins another one."""
        robot = self.make_ring()
        self.run_steps(robot, 2)
        for _ in range(2):
            robot.machine.start_trace(100)
            self.assertEqual(self.save(robot)[1], [])
            self.run_steps(robot, 1)
            header, steps = self.save(robot)
            self.assertEqual((header["lost"], len(steps), steps[0]["t"], len(steps[0]["events"])), (0, 1, 0, 2))
        robot.machine.stop_trace()
        robot.machine.stop_trace()
        with self.assertRaises(SMTraceError):
            robot.machine.save_trace(NAME)

    def test_change_empties_the_trace(self):
        """Every change of the machine empties the trace, which stays on, and the times keep their origin (T9)."""
        robot = self.make_waiting_robot()
        machine = robot.machine
        machine.start_trace(4)
        for change in (lambda: robot.add_state(9), lambda: machine.remove_state(9), lambda: robot.add_transition(8, 2, 1), lambda: machine.remove_transition(8)):
            self.run_steps(robot, 3)
            self.assertGreater(self.save(robot)[0]["lost"], 0)
            change()
            header, steps = self.save(robot)
            self.assertEqual((header["lost"], header["states"], header["transitions"], steps), (0, [], [], []))
            begin = self.now
            self.run_steps(robot, 1)
            self.assertEqual(self.save(robot)[1][0]["t"], begin)

    def test_no_change_keeps_the_trace(self):
        """A call that is refused or that removes nothing, and a check, accepted or not, empty nothing (T9)."""
        self.write("robot.py", "def move():\n    pass\n\n\ndef always():\n    return True\n")
        self.write_machine()
        robot = self.make_waiting_robot()
        machine = robot.machine
        state, transition = machine.get_states()[1], machine.get_transitions()[1]
        machine.start_trace(4)
        self.run_steps(robot, 1)
        self.now += 10
        robot.machine.restart()
        self.run_steps(robot, 3)
        before = self.save(robot)
        self.assertGreater(before[0]["lost"], 0)

        refused = [(SMError, lambda: machine.add_state(state)), (SMError, lambda: machine.add_state(3)), (SMError, lambda: machine.add_state({"id": -1}, "robot.py"))]
        refused += [(SMError, lambda: machine.add_transition(transition)), (SMError, lambda: machine.add_transition("a")), (SMError, lambda: machine.add_transition({}, "robot.py"))]
        refused += [(KeyError, lambda: machine.remove_state(9)), (KeyError, lambda: machine.remove_transition(9))]
        refused += [(SMError, lambda: machine.load_json("robot.json")), (SMError, lambda: machine.load_json("missing.json"))]
        for number, (error, call) in enumerate(refused):
            with self.subTest(number=number):
                self.assertRaises(error, call)
                self.assertEqual(self.save(robot), before)

        machine.check_integrity(True)
        self.assertEqual(self.save(robot), before)
        state.add_action(None)
        self.assertRaises(SMError, machine.check_integrity)
        self.assertEqual(self.save(robot), before)

    def test_change_of_a_transition(self):
        """A transition that changes after it was added empties the trace when the next run begins (T9)."""
        robot = self.make_waiting_robot()
        robot.machine.start_trace(100)
        self.run_steps(robot, 3)
        robot.machine.get_transitions()[0].set_in_out_id(INITIAL, 2)
        robot.machine.restart()
        self.run_steps(robot, 1)
        header, steps = self.save(robot)
        self.assertEqual((len(steps), header["transitions"][0]), (1, {"id": 0, "id_in": "inf", "id_out": 2}))

    def test_loaded_machine(self):
        """A machine can be loaded before the trace is turned on or after, and a check alone changes nothing (T9)."""
        self.write("robot.py", "def move():\n    pass\n\n\ndef always():\n    return True\n")
        self.write_machine()
        contents = []
        for is_early in (True, False):
            robot = Robot()
            if is_early:
                robot.machine.start_trace(100)
            robot.machine.load_json("robot.json")
            if not is_early:
                robot.machine.start_trace(100)
            self.assertEqual(self.save(robot)[0]["states"], [{"id": 1}])
            robot.machine.start()
            robot.machine.check_integrity()
            contents.append(self.save(robot))
        self.assertEqual(contents[0], contents[1])
        self.assertEqual(len(contents[0][1]), 2)

    def test_machine_of_the_first_line(self):
        """States are sorted by ID, transitions stay in the order they are tried, and a parent that no state gives is worked out."""
        robot = Robot()
        for state_id in (5, 0, 3):
            robot.add_state(state_id, None, state_id == 3)
        for values in ((7, INITIAL, 3), (2, -3, 5), (4, 5, -3), (1, 3, 0, None, True), (3, 0, FINAL)):
            robot.add_transition(*values)
        robot.machine.start_trace(10)
        robot.machine.check_integrity()
        robot.machine.save_trace(NAME)
        self.assertEqual(
            self.read(NAME),
            '{"corstate_trace": 1, "date": "2026-12-23T10:12:03Z", "lost": 0, "states": [{"id": 0}, {"id": 3}, {"id": 5, "parent": 3}], "transitions": '
            '[{"id": 7, "id_in": "inf", "id_out": 3}, {"id": 2, "id_in": -3, "id_out": 5}, {"id": 4, "id_in": 5, "id_out": -3}, '
            '{"id": 1, "id_in": 3, "id_out": 0, "interrupt": true}, {"id": 3, "id_in": 0, "id_out": "inf"}]}\n',
        )

    def test_blocked(self):
        """The error of a blocked machine has its state, its code and its message, in strict JSON and raw UTF-8."""
        robot = Robot()
        robot.add_state(1)
        robot.add_transition(0, INITIAL, 1)
        robot.machine.get_states()[1].set_name('é"\\/\n\t\x01\x7f\u2028🤖')
        robot.machine.start_trace(10)
        self.assertRaises(SMError, robot.machine.start)
        robot.machine.save_trace(NAME)
        line = '{"t": 0, "events": [{"error": 1, "code": "BLOCKED", "message": "state 1 (é\\"\\\\/\\n\\t\\u0001\x7f\u2028🤖) is blocked: none of its transitions is possible"}]}'
        self.assertEqual(self.read(NAME).split("\n")[2], line)

        robot = Robot()
        robot.add_state(1)
        robot.add_transition(0, INITIAL, 1, lambda: False)
        robot.machine.start_trace(10)
        self.assertRaises(SMError, robot.machine.start)
        robot.machine.save_trace(NAME)
        line = '{"t": 0, "events": [{"start": true}, {"error": null, "code": "BLOCKED", "message": "the machine cannot start: its initial transition is not possible"}]}'
        self.assertEqual(self.read(NAME).split("\n")[1], line)

    def test_exception(self):
        """An exception reaches the caller unchanged, and is recorded after the events of its step (B22)."""
        problem = ValueError("broken")

        def fail():
            """Raise the exception of the test.

            Raises:
                ValueError: always

            """
            raise problem

        for place, events in (("action", [{"transition": 1}, {"enter": 2}]), ("evaluation", []), ("handler", [{"transition": 1}])):
            with self.subTest(place=place):
                robot = Robot()
                robot.add_state(1)
                robot.add_state(2, action=fail if place == "action" else None)
                robot.add_transition(0, INITIAL, 1)
                robot.add_transition(1, 1, 2, fail if place == "evaluation" else None)
                robot.machine.start_trace(100)
                robot.machine.step()
                if place == "handler":
                    robot.machine.set_report_handler(lambda _machine, _event: fail())
                with self.assertRaises(ValueError) as caught:
                    robot.machine.step()
                self.assertIs(caught.exception, problem)
                detail = robot.machine.get_error()
                error = {"error": 2 if place == "action" else 1, "code": "EXCEPTION", "message": detail.message}
                self.assertEqual(self.save(robot)[1][1]["events"], events + [error])
                self.assertEqual((detail.code, detail.state_id), (ErrorCode.EXCEPTION, error["error"]))

    def test_nested_calls(self):
        """From inside a step the trace cannot be turned on or off, and it can be saved, without the step that is running (T7, T12)."""
        robot = Robot()
        counts = []

        def try_all():
            """Call the three methods."""
            for call in (lambda: robot.machine.start_trace(5), robot.machine.stop_trace):
                with self.assertRaises(SMNestedCallError):
                    call()
            counts.append(len(self.save(robot)[1]))

        robot.add_state(1, action=try_all)
        robot.add_transition(0, INITIAL, 1, lambda: try_all() or True)
        robot.add_transition(1, 1, FINAL, lambda: try_all() or True)
        robot.machine.set_report_handler(lambda _machine, _event: try_all())
        robot.machine.start_trace(100)
        self.assertIs(robot.machine.start(), Status.FINISHED)
        self.assertEqual(counts, [0, 0, 0, 0, 1, 1, 1])
        self.assertEqual(len(self.save(robot)[1]), 2)

    def test_wrong_values(self):
        """A size or a path that is not one is refused, and the trace that was on goes on."""
        robot = self.make_ring()
        robot.machine.start_trace(100)
        self.run_steps(robot, 2)
        for arguments in ((0,), (-1,), (1.5,), (True,), ("10",), (None,), (10, None), (10, 1)):
            with self.assertRaises(SMArgumentError) as caught:
                robot.machine.start_trace(*arguments)
            self.assertEqual(caught.exception.code, ErrorCode.INVALID_ARGUMENT)
        for path in (None, 3, "a\0b"):
            self.assertRaises(SMArgumentError, robot.machine.save_trace, path)
        self.assertEqual(len(self.save(robot)[1]), 2)

    def test_save_that_fails(self):
        """An error in saving is raised, leaves the file and the machine as they were, and no other file (T7)."""
        robot = self.make_ring()
        robot.machine.start_trace(100)
        self.run_steps(robot, 1)
        robot.machine.save_trace(NAME)
        before = self.read(NAME)
        self.run_steps(robot, 1)
        os.mkdir("folder")
        for path in ("folder", "missing/robot.jsonl", os.path.join(NAME, "robot.jsonl")):
            with self.assertRaises(SMFileError) as caught:
                robot.machine.save_trace(path)
            self.assertEqual(caught.exception.code, ErrorCode.FILE_NOT_WRITTEN)
        with mock.patch("corstate.trace.os.replace", side_effect=OSError("disk full")):
            self.assertRaises(SMFileError, robot.machine.save_trace, NAME)
        self.assertEqual((self.read(NAME), sorted(os.listdir())), (before, ["folder", NAME]))
        self.assertEqual(robot.machine.get_error().code, ErrorCode.OK)
        self.assertIs(robot.machine.step(), Status.RUNNING)

    def test_save_that_fails_in_an_action(self):
        """Caught by the action, the step goes on. Not caught, it is an exception of the action like any other (T7, B22)."""
        for is_caught in (True, False):
            robot = Robot()

            def save_badly(robot=robot, is_caught=is_caught):
                """Save where it is not possible.

                Args:
                    robot (Robot, optional): machine. Defaults to the one of this turn.
                    is_caught (bool, optional): whether to catch the error. Defaults to the value of this turn.

                """
                try:
                    robot.machine.save_trace("missing/robot.jsonl")
                except SMFileError:
                    if not is_caught:
                        raise

            robot.add_state(1, action=save_badly)
            robot.add_transition(0, INITIAL, 1)
            robot.add_transition(1, 1, FINAL)
            robot.machine.start_trace(100)
            if is_caught:
                self.assertIs(robot.machine.start(), Status.FINISHED)
            else:
                self.assertRaises(SMFileError, robot.machine.start)
                self.assertIs(robot.machine.step(), Status.ERROR)
                self.assertEqual(self.save(robot)[1][0]["events"][-1]["code"], "EXCEPTION")

    def test_save_through_link(self):
        """A link stays a link, and a path can be any that Python accepts."""
        robot = self.make_ring()
        robot.machine.start_trace(100)
        self.write("real.jsonl", "old")
        os.symlink("real.jsonl", NAME)
        robot.machine.save_trace(NAME.encode())
        self.assertTrue(os.path.islink(NAME))
        self.assertIn("corstate_trace", self.read("real.jsonl"))

    def test_save_inside_the_recording(self):
        """A save at any line of the recording, as another thread may do, finds the trace before the step or after it (T7)."""
        for size in (1, 2, 3, 4, 5):
            with self.subTest(size=size):
                robot = self.make_ring()
                robot.machine.start_trace(size)
                found = []

                def save_at_each_line(frame, _event, _value, robot=robot, found=found):
                    """Save when a line of close_step is about to run.

                    Args:
                        frame (frame): function that runs
                        _event (str): not used
                        _value (object): not used
                        robot (Robot, optional): machine. Defaults to the one of this turn.
                        found (list, optional): receives the number of steps lost, and of steps in the file.

                    Returns:
                        Callable: this function, to be called for the lines of close_step, or None

                    """
                    if frame.f_code.co_name != "close_step" or not frame.f_code.co_filename.endswith("trace.py"):
                        return None
                    header, steps = self.save(robot)
                    found.append((header["lost"], len(steps)))
                    return save_at_each_line

                previous = sys.gettrace()
                self.addCleanup(sys.settrace, previous)
                for count in range(8):
                    found.clear()
                    sys.settrace(save_at_each_line)
                    robot.machine.step()
                    sys.settrace(previous)
                    self.assertGreater(len(found), 5)
                    for lost_count, step_count in found:
                        self.assertIn(lost_count + step_count, (count, count + 1))
                        self.assertLessEqual(step_count, max(1, size // 2))

    def test_copy_is_made_again(self):
        """A copy of the entries that a step disturbs is made again (T7)."""

        class DisturbedOnce(list):
            """Entries that change during the first copy."""

            is_disturbed = False

            def __iter__(self):
                """Give the entries.

                Returns:
                    Iterator[object]: entries

                Raises:
                    RuntimeError: the first time, as a deque does

                """
                if not self.is_disturbed:
                    self.is_disturbed = True
                    raise RuntimeError("deque mutated during iteration")
                return super().__iter__()

        room = Room(None)
        room.entries = DisturbedOnce(["entry"])
        self.assertEqual(room.copy_entries(), ["entry"])

    def test_save_while_stepping(self):
        """A thread that saves in a loop gets a consistent file each time: whole lines, no hole, and the right number of lost steps (T7)."""
        for grouped in (True, False):
            robot = self.make_ring(5)
            robot.machine.start_trace(200, grouped)
            problems, counts, is_done = [], [], threading.Event()

            def save_in_loop(robot=robot, problems=problems, counts=counts, is_done=is_done):
                """Save until the end, and check each file.

                Args:
                    robot (Robot, optional): machine. Defaults to the one of this turn, as for the others.
                    problems (list, optional): receives what is wrong.
                    counts (list, optional): receives the number of lost steps of each file.
                    is_done (Event, optional): tells the end.

                """
                while not is_done.is_set():
                    try:
                        header, steps = self.save(robot)
                        numbers = [step["events"][-1]["enter"] for step in steps]
                        expected = [(header["lost"] + index) % 5 for index in range(len(steps))]
                        if numbers != expected or sum(len(step["events"]) for step in steps) > 200:
                            problems.append((header["lost"], numbers))
                        counts.append(header["lost"])
                    except Exception as error:
                        problems.append(error)

            thread = threading.Thread(target=save_in_loop)
            thread.start()
            end = time.monotonic() + 0.5
            while not problems and (time.monotonic() < end or len(counts) < 5):
                self.run_steps(robot, 100)
            is_done.set()
            thread.join()
            self.assertEqual(problems, [])
            self.assertGreater(counts[-1], 0)


class ClockTest(FolderTest):
    """The real clock (T8)."""

    def test_times(self):
        """Times are whole microseconds since the trace was turned on, and the date is the UTC time of that moment."""
        robot = Robot()
        robot.add_state(1, action=lambda: time.sleep(0.02))
        robot.add_transition(0, INITIAL, 1)
        robot.add_transition(1, 1, 1, lambda: len(robot.log) < 12)
        robot.add_transition(2, 1, FINAL)
        before = int(time.time())
        robot.machine.start_trace(100)
        time.sleep(0.02)
        robot.machine.start()
        robot.machine.save_trace(NAME)
        lines = [json.loads(line) for line in self.read(NAME).splitlines()]
        self.assertIn(lines[0]["date"], [time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime(before + delay)) for delay in range(3)])
        self.assertTrue(20000 <= lines[1]["t"] < 1000000, lines[1])
        self.assertGreaterEqual(lines[2]["shortest"], 20000)
        for key in ("t", "last", "shortest", "longest"):
            self.assertIs(type(lines[2][key]), int)


if __name__ == "__main__":
    unittest.main()
