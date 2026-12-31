"""
File: test_engine.py
Created Date: Tuesday, December 22nd 2026, 9:06:48 pm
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

"""Running a machine: B2, B15, B16, B17, B19, B21 and B22, which the shared cases cannot check."""

import signal
import threading
import unittest

from corstate import FINAL, INITIAL, ErrorCode, Event, EventType, State, StateMachine, Status, Transition
from corstate.corstate_error import SMArgumentError, SMBlockedError, SMIntegrityError, SMNestedCallError

from .support import Robot


def make_line(action=None, evaluation=None):
    """Make the machine inf -> 1 -> 2 -> inf.

    Args:
        action (Callable, optional): action of state 1. Defaults to None.
        evaluation (Callable, optional): evaluation of 1 -> 2. Defaults to None: always true.

    Returns:
        Robot: machine

    """
    robot = Robot()
    robot.add_state(1, action=action)
    robot.add_state(2)
    robot.add_transition(0, INITIAL, 1)
    robot.add_transition(1, 1, 2, evaluation)
    robot.add_transition(2, 2, FINAL)
    return robot


def make_nested(action=None):
    """Make a machine that jumps from outside into two levels: inf -> 5 -> 3, where 3 is in 2, which is in 1.

    Args:
        action (Callable, optional): action of state 2, in the middle of the jump. Defaults to None.

    Returns:
        Robot: machine

    """
    robot = Robot()
    robot.add_state(5)
    robot.add_state(1, encapsulation=True)
    robot.add_state(2, 1, encapsulation=True, action=action)
    robot.add_state(3, 2)
    robot.add_transition(0, INITIAL, 5)
    robot.add_transition(1, 5, 3)
    robot.add_transition(2, 3, -1)
    robot.add_transition(3, 1, FINAL)
    return robot


class RunTest(unittest.TestCase):
    """B2, B15, D1 and "Exact order of a step"."""

    def test_step_by_step(self):
        """One step takes one transition, and the end stays the end."""
        robot = make_line()
        results = []
        for _ in range(5):
            results.append((robot.machine.step(), robot.take_log()))
        expected = [(Status.RUNNING, "e0 a1"), (Status.RUNNING, "e1 a2"), (Status.FINISHED, "e2"), (Status.FINISHED, ""), (Status.FINISHED, "")]
        self.assertEqual(results, expected)

    def test_steps_equal_start(self):
        """The steps make the same calls and the same reports as start."""
        for make in (make_line, make_nested):
            started, stepped, events = make(), make(), ([], [])
            started.machine.set_report_handler(lambda _, event, events=events: events[0].append(event))
            stepped.machine.set_report_handler(lambda _, event, events=events: events[1].append(event))
            self.assertIs(started.machine.start(), Status.FINISHED)
            while stepped.machine.step() is Status.RUNNING:
                pass
            self.assertEqual(started.log, stepped.log)
            self.assertEqual(*events)

    def test_start_again(self):
        """A machine starts from its initial transition after an end, after a block and in the middle of a run."""
        answers = [False, True, True]
        robot = make_line(evaluation=lambda: answers.pop(0))
        with self.assertRaises(SMBlockedError):
            robot.machine.start()
        robot.machine.step()
        self.assertEqual(robot.take_log(), "e0 a1 e1")
        self.assertIs(robot.machine.start(), Status.FINISHED)
        self.assertEqual(robot.take_log(), "e0 a1 e1 a2 e2")
        robot.machine.restart()
        robot.machine.step()
        self.assertIs(robot.machine.start(), Status.FINISHED)
        self.assertEqual(robot.take_log(), "e0 a1 e0 a1 e1 a2 e2")

    def test_blocked_state(self):
        """step returns the error and start raises it, both with the state that is blocked."""
        robot = make_line(evaluation=lambda: False)
        robot.machine.step()
        self.assertIs(robot.machine.step(), Status.ERROR)
        error = robot.machine.get_error()
        self.assertEqual((error.code, error.state_id), (ErrorCode.BLOCKED, 1))
        self.assertEqual(error.message, "state 1 (s1) is blocked: none of its transitions is possible")
        robot.take_log()
        self.assertIs(robot.machine.step(), Status.ERROR)
        self.assertEqual(robot.take_log(), "")

        with self.assertRaises(SMBlockedError) as caught:
            robot.machine.start()
        self.assertEqual(caught.exception.get_detail(), error)
        self.assertEqual(str(caught.exception), error.message)

        robot.machine.restart()
        self.assertEqual(robot.machine.get_error().code, ErrorCode.OK)

    def test_blocked_before_first_state(self):
        """A false initial transition is a block without state."""
        robot = Robot()
        robot.add_state(1)
        robot.add_transition(0, INITIAL, 1, lambda: 0)
        self.assertIs(robot.machine.step(), Status.ERROR)
        self.assertEqual((robot.machine.get_error().code, robot.machine.get_error().state_id), (ErrorCode.BLOCKED, None))

    def test_change_between_steps(self):
        """Adding or removing something puts the machine back at its beginning, and the new machine is checked."""
        robot = make_line()
        robot.machine.step()
        robot.add_state(3)
        robot.take_log()
        self.assertIs(robot.machine.step(), Status.RUNNING)
        self.assertEqual(robot.take_log(), "e0 a1")
        robot.machine.remove_state(2)
        with self.assertRaises(SMIntegrityError) as caught:
            robot.machine.step()
        self.assertEqual(caught.exception.code, ErrorCode.UNKNOWN_STATE)
        self.assertEqual(robot.take_log(), "")

    def test_start_checks_again(self):
        """A change of a state or of a transition between two runs is seen, as start checks the machine."""
        robot = make_line()
        robot.machine.start()
        robot.machine.get_transitions()[1].set_in_out_id(1, 7)
        with self.assertRaises(SMIntegrityError):
            robot.machine.start()
        robot.machine.get_transitions()[1].set_in_out_id(1, FINAL)
        robot.take_log()
        robot.machine.start()
        self.assertEqual(robot.take_log(), "e0 a1 e1")

    def test_strict_is_kept(self):
        """A run is checked with the strict of the last check."""
        robot = make_line()
        robot.machine.check_integrity(strict=True)
        robot.add_transition(3, 1, FINAL)
        with self.assertRaises(SMIntegrityError) as caught:
            robot.machine.start()
        self.assertEqual(caught.exception.code, ErrorCode.FINAL_TRANSITION)
        robot.machine.check_integrity()
        self.assertIs(robot.machine.start(), Status.FINISHED)


class StopTest(unittest.TestCase):
    """B16."""

    def test_before_start(self):
        """A request made before the start ends it at once, and the next start is normal."""
        robot = make_line()
        robot.machine.stop()
        self.assertIs(robot.machine.start(), Status.FINISHED)
        self.assertEqual(robot.take_log(), "")
        self.assertIs(robot.machine.start(), Status.FINISHED)
        self.assertEqual(robot.take_log(), "e0 a1 e1 a2 e2")

    def test_between_steps(self):
        """The next step takes the request, also after restart, and calls nothing."""
        robot = make_line()
        robot.machine.step()
        robot.take_log()
        robot.machine.stop()
        robot.machine.restart()
        self.assertIs(robot.machine.step(), Status.FINISHED)
        self.assertEqual(robot.take_log(), "")

    def test_in_action(self):
        """The action finishes, nothing more is called, and the same step is the last one."""
        robot = make_line(lambda: (robot.machine.stop(), robot.log.append("rest")))
        self.assertIs(robot.machine.step(), Status.FINISHED)
        self.assertEqual(robot.take_log(), "e0 a1 rest")
        self.assertIs(robot.machine.step(), Status.FINISHED)

    def test_in_jump(self):
        """In the middle of a jump into two levels, the states below are not entered."""
        robot = make_nested(lambda: robot.machine.stop())
        entered = []
        robot.machine.set_report_handler(lambda machine, event: event.type is EventType.STATE_ENTERED and entered.append(event.state_id))
        self.assertIs(robot.machine.start(), Status.FINISHED)
        self.assertEqual(robot.take_log(), "e0 a5 e1 a1 a2")
        self.assertEqual(entered, [5, 1, 2])

    def test_in_evaluation(self):
        """After a request in an evaluation, true or false, neither an action nor another evaluation is called."""
        for answer in (True, False):
            robot = Robot()
            robot.add_state(1)
            robot.add_transition(0, INITIAL, 1)
            robot.add_transition(1, 1, 1, lambda robot=robot, answer=answer: (robot.machine.stop(), answer)[1])
            robot.add_transition(2, 1, FINAL)
            self.assertIs(robot.machine.start(), Status.FINISHED)
            self.assertEqual(robot.take_log(), "e0 a1 e1")

    def test_in_entry_report(self):
        """A request made when the entry is reported comes before the action."""
        robot = make_line()
        robot.machine.set_report_handler(lambda machine, event: event.type is EventType.STATE_ENTERED and machine.stop())
        self.assertIs(robot.machine.start(), Status.FINISHED)
        self.assertEqual(robot.take_log(), "e0")

    def test_in_end_report(self):
        """When the end is reported the machine has ended, so the request ends the next start."""
        robot = make_line()
        robot.machine.set_report_handler(lambda machine, event: event.type is EventType.END and machine.stop())
        robot.machine.start()
        robot.take_log()
        robot.machine.set_report_handler(None)
        self.assertIs(robot.machine.start(), Status.FINISHED)
        self.assertEqual(robot.take_log(), "")
        robot.machine.start()
        self.assertEqual(robot.take_log(), "e0 a1 e1 a2 e2")

    def test_after_error(self):
        """A request made after an error does not change the result, and ends the next start."""
        robot = make_line(evaluation=lambda: False)
        with self.assertRaises(SMBlockedError):
            robot.machine.start()
        robot.machine.stop()
        self.assertIs(robot.machine.step(), Status.ERROR)
        self.assertIs(robot.machine.start(), Status.FINISHED)

    def test_from_thread(self):
        """Another thread requests the end while an action runs."""
        is_running, is_stopped = threading.Event(), threading.Event()
        robot = make_line(lambda: (is_running.set(), is_stopped.wait(5)))
        thread = threading.Thread(target=lambda: (is_running.wait(5), robot.machine.stop(), is_stopped.set()))
        thread.start()
        self.assertIs(robot.machine.start(), Status.FINISHED)
        thread.join()
        self.assertEqual(robot.take_log(), "e0 a1")

    def test_any_time(self):
        """Requests without a pause, at any point of the steps, always end an endless machine."""
        robot = Robot()
        robot.add_state(1)
        robot.add_transition(0, INITIAL, 1)
        robot.add_transition(1, 1, 1)
        is_over = threading.Event()

        def stop_without_pause():
            """Request stops until told to finish."""
            while not is_over.is_set():
                robot.machine.stop()

        thread = threading.Thread(target=stop_without_pause)
        thread.start()
        try:
            for _ in range(200):
                self.assertIs(robot.machine.start(), Status.FINISHED)
        finally:
            is_over.set()
            thread.join()

    @unittest.skipUnless(hasattr(signal, "setitimer"), "no timer signal on this system")
    def test_from_signal_handler(self):
        """A signal handler requests the end of an endless machine."""
        robot = Robot()
        robot.add_state(1)
        robot.add_transition(0, INITIAL, 1)
        robot.add_transition(1, 1, 1)
        previous = signal.signal(signal.SIGALRM, lambda number, frame: robot.machine.stop())
        self.addCleanup(signal.signal, signal.SIGALRM, previous)
        signal.setitimer(signal.ITIMER_REAL, 0.05)
        self.assertIs(robot.machine.start(), Status.FINISHED)


class ReportTest(unittest.TestCase):
    """B17."""

    def test_events(self):
        """The five kinds of events come in order, with their IDs."""
        robot = make_nested()
        events = []
        robot.machine.set_report_handler(lambda machine, event: events.append((machine, event)))
        robot.machine.start()
        self.assertTrue(all(machine is robot.machine for machine, _ in events))
        expected = [
            Event(EventType.TRANSITION, 0, None),
            Event(EventType.STATE_ENTERED, None, 5),
            Event(EventType.TRANSITION, 1, 5),
            Event(EventType.STATE_ENTERED, None, 1),
            Event(EventType.STATE_ENTERED, None, 2),
            Event(EventType.STATE_ENTERED, None, 3),
            Event(EventType.TRANSITION, 2, 3),
            Event(EventType.INNER_FINISHED, None, 1),
            Event(EventType.TRANSITION, 3, 1),
            Event(EventType.END, None, None),
        ]
        self.assertEqual([event for _, event in events], expected)

    def test_error_event(self):
        """The error is reported once, and get_error already has its detail."""
        robot = make_line(evaluation=lambda: False)
        found = []
        robot.machine.set_report_handler(lambda machine, event: event.type is EventType.ERROR and found.append((event.state_id, machine.get_error().code)))
        for _ in range(4):
            robot.machine.step()
        self.assertEqual(found, [(1, ErrorCode.BLOCKED)])

    def test_change_handler_in_step(self):
        """A handler set from inside a step is used from the next report."""
        robot = make_line()
        events = []
        robot.machine.set_report_handler(lambda machine, event: machine.set_report_handler(lambda _, later: events.append(later.type)))
        robot.machine.step()
        self.assertEqual(events, [EventType.STATE_ENTERED])

    def test_wrong_handler(self):
        """What cannot be called is not a handler."""
        with self.assertRaises(SMArgumentError):
            StateMachine("robot").set_report_handler("print")


class NestedCallTest(unittest.TestCase):
    """B21."""

    def list_calls(self, machine):
        """List the calls that are refused from inside a step.

        Args:
            machine (StateMachine): machine

        Returns:
            dict: call by name of the method

        """
        return {
            "step": machine.step,
            "start": machine.start,
            "restart": machine.restart,
            "load_json": lambda: machine.load_json("missing.json"),
            "check_integrity": machine.check_integrity,
            "add_state": lambda: machine.add_state(State(9)),
            "add_transition": lambda: machine.add_transition(Transition(9)),
            "remove_state": lambda: machine.remove_state(1),
            "remove_transition": lambda: machine.remove_transition(0),
        }

    def test_refused_everywhere(self):
        """From an action, an evaluation and the handler, each call is refused, and the run gives what it would have given."""
        plain = make_line()
        plain.machine.start()
        for method in self.list_calls(plain.machine):
            for place in ("action", "evaluation", "handler"):
                with self.subTest(method=method, place=place):
                    self.check_refusal(method, place, plain.log)

    def check_refusal(self, method, place, expected_log):
        """Make one refused call in a run.

        Args:
            method (str): name of the method
            place (str): where it is called
            expected_log (list): calls of the same run without it

        """
        refusals = []

        def intrude(*_):
            """Make the call, and keep the refusal.

            Args:
                _ (tuple): machine and event, for the handler

            Returns:
                bool: True, for the evaluation

            """
            try:
                self.list_calls(robot.machine)[method]()
            except SMNestedCallError as error:
                refusals.append(error)
            return True

        robot = make_line(intrude if place == "action" else None, intrude if place == "evaluation" else None)
        if place == "handler":
            robot.machine.set_report_handler(intrude)
        self.assertIs(robot.machine.start(), Status.FINISHED)
        self.assertEqual(robot.log, expected_log)
        self.assertEqual(len(refusals), 6 if place == "handler" else 1)
        self.assertEqual(refusals[0].code, ErrorCode.NESTED_CALL)
        self.assertIn(method, refusals[0].message)
        self.assertEqual(robot.machine.get_error(), refusals[0].get_detail())
        self.assertEqual((list(robot.machine.get_states()), list(robot.machine.get_transitions())), ([1, 2], [0, 1, 2]))
        robot.machine.set_report_handler(None)
        robot.machine.restart()
        self.assertEqual(robot.machine.get_error().code, ErrorCode.OK)

    def test_block_replaces_refusal(self):
        """The blocked state is told, even when a call was refused before it."""

        def intrude():
            """Make a refused call."""
            with self.assertRaises(SMNestedCallError):
                robot.machine.step()

        robot = make_line(intrude, lambda: False)
        with self.assertRaises(SMBlockedError) as caught:
            robot.machine.start()
        self.assertEqual(caught.exception.state_id, 1)

    def test_uncaught_refusal(self):
        """A refusal that the action does not catch is an exception of this action (B22)."""
        robot = make_line(lambda: robot.machine.start())
        with self.assertRaises(SMNestedCallError):
            robot.machine.start()
        self.assertIs(robot.machine.step(), Status.ERROR)

    def test_allowed_calls(self):
        """What only reads, and another machine, can be used from an action."""
        other = make_line()
        robot = make_line(lambda: (robot.machine.get_error(), robot.machine.get_states(), robot.machine.get_name(), other.machine.start()))
        self.assertIs(robot.machine.start(), Status.FINISHED)
        self.assertEqual(robot.take_log(), other.take_log())


class ExceptionTest(unittest.TestCase):
    """B22."""

    def check_exception(self, robot, raised, state_id, start):
        """Check what the caller sees, then that the machine can run again.

        Args:
            robot (Robot): machine, that raises once
            raised (BaseException): exception
            state_id (int): state that must be told, or None
            start (Callable): what runs the machine

        """
        with self.assertRaises(type(raised)) as caught:
            start()
        self.assertIs(caught.exception, raised)
        self.assertIsNone(caught.exception.__cause__)
        error = robot.machine.get_error()
        self.assertEqual((error.code, error.state_id), (ErrorCode.EXCEPTION, state_id))
        self.assertIn(type(raised).__name__, error.message)
        robot.take_log()
        self.assertIs(robot.machine.step(), Status.ERROR)
        self.assertEqual(robot.take_log(), "")
        self.assertIs(robot.machine.start(), Status.FINISHED)
        self.assertEqual(robot.take_log(), "e0 a1 e1 a2 e2")

    def test_everywhere(self):
        """From an action, an evaluation and the handler, with start and with step."""
        for raised in (ValueError("no"), KeyboardInterrupt(), SystemExit(3), SMBlockedError(ErrorCode.BLOCKED, "of another machine", 7)):
            for is_stepping in (False, True):
                with self.subTest(raised=type(raised).__name__, is_stepping=is_stepping):
                    waiting = [raised]

                    def fail(*_, waiting=waiting):
                        """Raise the exception, the first time only.

                        Args:
                            _ (tuple): machine and event, for the handler
                            waiting (list): exceptions to raise

                        Returns:
                            bool: True, for the evaluation

                        Raises:
                            BaseException: the first time

                        """
                        if waiting:
                            raise waiting.pop()
                        return True

                    for robot, state_id in ((make_line(fail), 1), (make_line(None, fail), 1), (make_line(), None)):
                        waiting[:] = [raised]
                        if state_id is None:
                            robot.machine.set_report_handler(fail)
                        run = (lambda robot=robot: [robot.machine.step() for _ in range(3)]) if is_stepping else robot.machine.start
                        self.check_exception(robot, raised, state_id, run)

    def test_in_jump(self):
        """The state told is the one whose action raised, and the machine is left there."""
        robot = make_nested(lambda: 1 / 0)
        with self.assertRaises(ZeroDivisionError):
            robot.machine.start()
        self.assertEqual(robot.machine.get_error().state_id, 2)
        self.assertEqual(robot.take_log(), "e0 a5 e1 a1 a2")

    def test_truth_that_raises(self):
        """A result whose truth cannot be told is an exception of the evaluation."""

        class Vague:
            """A result like a comparison of arrays."""

            def __bool__(self):
                """Refuse to be true or false.

                Raises:
                    ValueError: always

                """
                raise ValueError("vague")

        robot = make_line(evaluation=Vague)
        with self.assertRaises(ValueError):
            robot.machine.start()

    def test_stop_request_is_kept(self):
        """A stop requested in an action that raises did not end the machine, so it ends the next start."""

        def fail():
            """Request a stop, and raise.

            Raises:
                ValueError: always

            """
            robot.machine.stop()
            raise ValueError

        robot = make_line(fail)
        with self.assertRaises(ValueError):
            robot.machine.start()
        robot.take_log()
        self.assertIs(robot.machine.start(), Status.FINISHED)
        self.assertEqual(robot.take_log(), "")


class SeveralMachinesTest(unittest.TestCase):
    """B19."""

    def test_steps_in_turn(self):
        """Machines that step in turn, and that share their states, do not disturb each other."""
        first = make_line()
        second = StateMachine("second")
        for state in first.machine.get_states().values():
            second.add_state(state)
        for transition in first.machine.get_transitions().values():
            second.add_transition(transition)
        first.machine.step()
        self.assertIs(second.step(), Status.RUNNING)
        first.machine.step()
        self.assertIs(first.machine.step(), Status.FINISHED)
        self.assertIs(second.step(), Status.RUNNING)
        self.assertIs(second.step(), Status.FINISHED)

    def test_threads(self):
        """Eight threads run each its machine, some of which fail."""
        problems = []

        def run_machine(number):
            """Run a machine many times.

            Args:
                number (int): number of the thread; the odd ones have a machine that blocks

            """
            robot = make_line(evaluation=lambda: number % 2 == 0)
            for _ in range(200):
                status = Status.RUNNING
                robot.machine.restart()
                while status is Status.RUNNING:
                    status = robot.machine.step()
                expected = (Status.ERROR, "e0 a1 e1", 1) if number % 2 else (Status.FINISHED, "e0 a1 e1 a2 e2", None)
                if (status, robot.take_log(), robot.machine.get_error().state_id) != expected:
                    problems.append(number)

        threads = [threading.Thread(target=run_machine, args=(number,)) for number in range(8)]
        for thread in threads:
            thread.start()
        for thread in threads:
            thread.join()
        self.assertEqual(problems, [])


if __name__ == "__main__":
    unittest.main()
