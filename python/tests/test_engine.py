"""
File: test_engine.py
Created Date: Tuesday, December 22nd 2026, 9:06:48 pm
Author: Zentetsu

----

Last Modified: Tue Dec 22 2026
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

from CorState import FINAL, INITIAL, ErrorCode, Event, EventType, State, StateMachine, Status, Transition
from CorState.CorStateError import SMArgumentError, SMBlockedError, SMIntegrityError, SMNestedCallError

from .support import Robot


def makeLine(action=None, evaluation=None):
    """Make the machine inf -> 1 -> 2 -> inf.

    Args:
        action (Callable, optional): action of state 1. Defaults to None.
        evaluation (Callable, optional): evaluation of 1 -> 2. Defaults to None: always true.

    Returns:
        Robot: machine

    """
    robot = Robot()
    robot.addState(1, action=action)
    robot.addState(2)
    robot.addTransition(0, INITIAL, 1)
    robot.addTransition(1, 1, 2, evaluation)
    robot.addTransition(2, 2, FINAL)
    return robot


def makeNested(action=None):
    """Make a machine that jumps from outside into two levels: inf -> 5 -> 3, where 3 is in 2, which is in 1.

    Args:
        action (Callable, optional): action of state 2, in the middle of the jump. Defaults to None.

    Returns:
        Robot: machine

    """
    robot = Robot()
    robot.addState(5)
    robot.addState(1, encapsulation=True)
    robot.addState(2, 1, encapsulation=True, action=action)
    robot.addState(3, 2)
    robot.addTransition(0, INITIAL, 5)
    robot.addTransition(1, 5, 3)
    robot.addTransition(2, 3, -1)
    robot.addTransition(3, 1, FINAL)
    return robot


class RunTest(unittest.TestCase):
    """B2, B15, D1 and "Exact order of a step"."""

    def testStepByStep(self):
        """One step takes one transition, and the end stays the end."""
        robot = makeLine()
        results = []
        for _ in range(5):
            results.append((robot.machine.step(), robot.takeLog()))
        expected = [(Status.RUNNING, "e0 a1"), (Status.RUNNING, "e1 a2"), (Status.FINISHED, "e2"), (Status.FINISHED, ""), (Status.FINISHED, "")]
        self.assertEqual(results, expected)

    def testStepsEqualStart(self):
        """The steps make the same calls and the same reports as start."""
        for make in (makeLine, makeNested):
            started, stepped, events = make(), make(), ([], [])
            started.machine.setReportHandler(lambda _, event, events=events: events[0].append(event))
            stepped.machine.setReportHandler(lambda _, event, events=events: events[1].append(event))
            self.assertIs(started.machine.start(), Status.FINISHED)
            while stepped.machine.step() is Status.RUNNING:
                pass
            self.assertEqual(started.log, stepped.log)
            self.assertEqual(*events)

    def testStartAgain(self):
        """A machine starts from its initial transition after an end, after a block and in the middle of a run."""
        answers = [False, True, True]
        robot = makeLine(evaluation=lambda: answers.pop(0))
        with self.assertRaises(SMBlockedError):
            robot.machine.start()
        robot.machine.step()
        self.assertEqual(robot.takeLog(), "e0 a1 e1")
        self.assertIs(robot.machine.start(), Status.FINISHED)
        self.assertEqual(robot.takeLog(), "e0 a1 e1 a2 e2")
        robot.machine.restart()
        robot.machine.step()
        self.assertIs(robot.machine.start(), Status.FINISHED)
        self.assertEqual(robot.takeLog(), "e0 a1 e0 a1 e1 a2 e2")

    def testBlockedState(self):
        """step returns the error and start raises it, both with the state that is blocked."""
        robot = makeLine(evaluation=lambda: False)
        robot.machine.step()
        self.assertIs(robot.machine.step(), Status.ERROR)
        error = robot.machine.getError()
        self.assertEqual((error.code, error.stateId), (ErrorCode.BLOCKED, 1))
        self.assertEqual(error.message, "state 1 (s1) is blocked: none of its transitions is possible")
        robot.takeLog()
        self.assertIs(robot.machine.step(), Status.ERROR)
        self.assertEqual(robot.takeLog(), "")

        with self.assertRaises(SMBlockedError) as caught:
            robot.machine.start()
        self.assertEqual(caught.exception.getDetail(), error)
        self.assertEqual(str(caught.exception), error.message)

        robot.machine.restart()
        self.assertEqual(robot.machine.getError().code, ErrorCode.OK)

    def testBlockedBeforeFirstState(self):
        """A false initial transition is a block without state."""
        robot = Robot()
        robot.addState(1)
        robot.addTransition(0, INITIAL, 1, lambda: 0)
        self.assertIs(robot.machine.step(), Status.ERROR)
        self.assertEqual((robot.machine.getError().code, robot.machine.getError().stateId), (ErrorCode.BLOCKED, None))

    def testChangeBetweenSteps(self):
        """Adding or removing something puts the machine back at its beginning, and the new machine is checked."""
        robot = makeLine()
        robot.machine.step()
        robot.addState(3)
        robot.takeLog()
        self.assertIs(robot.machine.step(), Status.RUNNING)
        self.assertEqual(robot.takeLog(), "e0 a1")
        robot.machine.removeState(2)
        with self.assertRaises(SMIntegrityError) as caught:
            robot.machine.step()
        self.assertEqual(caught.exception.code, ErrorCode.UNKNOWN_STATE)
        self.assertEqual(robot.takeLog(), "")

    def testStartChecksAgain(self):
        """A change of a state or of a transition between two runs is seen, as start checks the machine."""
        robot = makeLine()
        robot.machine.start()
        robot.machine.getTransitions()[1].setInOutID(1, 7)
        with self.assertRaises(SMIntegrityError):
            robot.machine.start()
        robot.machine.getTransitions()[1].setInOutID(1, FINAL)
        robot.takeLog()
        robot.machine.start()
        self.assertEqual(robot.takeLog(), "e0 a1 e1")

    def testStrictIsKept(self):
        """A run is checked with the strict of the last check."""
        robot = makeLine()
        robot.machine.checkIntegrity(strict=True)
        robot.addTransition(3, 1, FINAL)
        with self.assertRaises(SMIntegrityError) as caught:
            robot.machine.start()
        self.assertEqual(caught.exception.code, ErrorCode.FINAL_TRANSITION)
        robot.machine.checkIntegrity()
        self.assertIs(robot.machine.start(), Status.FINISHED)


class StopTest(unittest.TestCase):
    """B16."""

    def testBeforeStart(self):
        """A request made before the start ends it at once, and the next start is normal."""
        robot = makeLine()
        robot.machine.stop()
        self.assertIs(robot.machine.start(), Status.FINISHED)
        self.assertEqual(robot.takeLog(), "")
        self.assertIs(robot.machine.start(), Status.FINISHED)
        self.assertEqual(robot.takeLog(), "e0 a1 e1 a2 e2")

    def testBetweenSteps(self):
        """The next step takes the request, also after restart, and calls nothing."""
        robot = makeLine()
        robot.machine.step()
        robot.takeLog()
        robot.machine.stop()
        robot.machine.restart()
        self.assertIs(robot.machine.step(), Status.FINISHED)
        self.assertEqual(robot.takeLog(), "")

    def testInAction(self):
        """The action finishes, nothing more is called, and the same step is the last one."""
        robot = makeLine(lambda: (robot.machine.stop(), robot.log.append("rest")))
        self.assertIs(robot.machine.step(), Status.FINISHED)
        self.assertEqual(robot.takeLog(), "e0 a1 rest")
        self.assertIs(robot.machine.step(), Status.FINISHED)

    def testInJump(self):
        """In the middle of a jump into two levels, the states below are not entered."""
        robot = makeNested(lambda: robot.machine.stop())
        entered = []
        robot.machine.setReportHandler(lambda machine, event: event.type is EventType.STATE_ENTERED and entered.append(event.stateId))
        self.assertIs(robot.machine.start(), Status.FINISHED)
        self.assertEqual(robot.takeLog(), "e0 a5 e1 a1 a2")
        self.assertEqual(entered, [5, 1, 2])

    def testInEvaluation(self):
        """After a request in an evaluation, true or false, neither an action nor another evaluation is called."""
        for answer in (True, False):
            robot = Robot()
            robot.addState(1)
            robot.addTransition(0, INITIAL, 1)
            robot.addTransition(1, 1, 1, lambda robot=robot, answer=answer: (robot.machine.stop(), answer)[1])
            robot.addTransition(2, 1, FINAL)
            self.assertIs(robot.machine.start(), Status.FINISHED)
            self.assertEqual(robot.takeLog(), "e0 a1 e1")

    def testInEntryReport(self):
        """A request made when the entry is reported comes before the action."""
        robot = makeLine()
        robot.machine.setReportHandler(lambda machine, event: event.type is EventType.STATE_ENTERED and machine.stop())
        self.assertIs(robot.machine.start(), Status.FINISHED)
        self.assertEqual(robot.takeLog(), "e0")

    def testInEndReport(self):
        """When the end is reported the machine has ended, so the request ends the next start."""
        robot = makeLine()
        robot.machine.setReportHandler(lambda machine, event: event.type is EventType.END and machine.stop())
        robot.machine.start()
        robot.takeLog()
        robot.machine.setReportHandler(None)
        self.assertIs(robot.machine.start(), Status.FINISHED)
        self.assertEqual(robot.takeLog(), "")
        robot.machine.start()
        self.assertEqual(robot.takeLog(), "e0 a1 e1 a2 e2")

    def testAfterError(self):
        """A request made after an error does not change the result, and ends the next start."""
        robot = makeLine(evaluation=lambda: False)
        with self.assertRaises(SMBlockedError):
            robot.machine.start()
        robot.machine.stop()
        self.assertIs(robot.machine.step(), Status.ERROR)
        self.assertIs(robot.machine.start(), Status.FINISHED)

    def testFromThread(self):
        """Another thread requests the end while an action runs."""
        isRunning, isStopped = threading.Event(), threading.Event()
        robot = makeLine(lambda: (isRunning.set(), isStopped.wait(5)))
        thread = threading.Thread(target=lambda: (isRunning.wait(5), robot.machine.stop(), isStopped.set()))
        thread.start()
        self.assertIs(robot.machine.start(), Status.FINISHED)
        thread.join()
        self.assertEqual(robot.takeLog(), "e0 a1")

    def testAnyTime(self):
        """Requests without a pause, at any point of the steps, always end an endless machine."""
        robot = Robot()
        robot.addState(1)
        robot.addTransition(0, INITIAL, 1)
        robot.addTransition(1, 1, 1)
        isOver = threading.Event()

        def stopWithoutPause():
            """Request stops until told to finish."""
            while not isOver.is_set():
                robot.machine.stop()

        thread = threading.Thread(target=stopWithoutPause)
        thread.start()
        try:
            for _ in range(200):
                self.assertIs(robot.machine.start(), Status.FINISHED)
        finally:
            isOver.set()
            thread.join()

    @unittest.skipUnless(hasattr(signal, "setitimer"), "no timer signal on this system")
    def testFromSignalHandler(self):
        """A signal handler requests the end of an endless machine."""
        robot = Robot()
        robot.addState(1)
        robot.addTransition(0, INITIAL, 1)
        robot.addTransition(1, 1, 1)
        previous = signal.signal(signal.SIGALRM, lambda number, frame: robot.machine.stop())
        self.addCleanup(signal.signal, signal.SIGALRM, previous)
        signal.setitimer(signal.ITIMER_REAL, 0.05)
        self.assertIs(robot.machine.start(), Status.FINISHED)


class ReportTest(unittest.TestCase):
    """B17."""

    def testEvents(self):
        """The five kinds of events come in order, with their IDs."""
        robot = makeNested()
        events = []
        robot.machine.setReportHandler(lambda machine, event: events.append((machine, event)))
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

    def testErrorEvent(self):
        """The error is reported once, and getError already has its detail."""
        robot = makeLine(evaluation=lambda: False)
        found = []
        robot.machine.setReportHandler(lambda machine, event: event.type is EventType.ERROR and found.append((event.stateId, machine.getError().code)))
        for _ in range(4):
            robot.machine.step()
        self.assertEqual(found, [(1, ErrorCode.BLOCKED)])

    def testChangeHandlerInStep(self):
        """A handler set from inside a step is used from the next report."""
        robot = makeLine()
        events = []
        robot.machine.setReportHandler(lambda machine, event: machine.setReportHandler(lambda _, later: events.append(later.type)))
        robot.machine.step()
        self.assertEqual(events, [EventType.STATE_ENTERED])

    def testWrongHandler(self):
        """What cannot be called is not a handler."""
        with self.assertRaises(SMArgumentError):
            StateMachine("robot").setReportHandler("print")


class NestedCallTest(unittest.TestCase):
    """B21."""

    def listCalls(self, machine):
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
            "loadJSON": lambda: machine.loadJSON("missing.json"),
            "checkIntegrity": machine.checkIntegrity,
            "addState": lambda: machine.addState(State(9)),
            "addTransition": lambda: machine.addTransition(Transition(9)),
            "removeState": lambda: machine.removeState(1),
            "removeTransition": lambda: machine.removeTransition(0),
        }

    def testRefusedEverywhere(self):
        """From an action, an evaluation and the handler, each call is refused, and the run gives what it would have given."""
        plain = makeLine()
        plain.machine.start()
        for method in self.listCalls(plain.machine):
            for place in ("action", "evaluation", "handler"):
                with self.subTest(method=method, place=place):
                    self.checkRefusal(method, place, plain.log)

    def checkRefusal(self, method, place, expectedLog):
        """Make one refused call in a run.

        Args:
            method (str): name of the method
            place (str): where it is called
            expectedLog (list): calls of the same run without it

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
                self.listCalls(robot.machine)[method]()
            except SMNestedCallError as error:
                refusals.append(error)
            return True

        robot = makeLine(intrude if place == "action" else None, intrude if place == "evaluation" else None)
        if place == "handler":
            robot.machine.setReportHandler(intrude)
        self.assertIs(robot.machine.start(), Status.FINISHED)
        self.assertEqual(robot.log, expectedLog)
        self.assertEqual(len(refusals), 6 if place == "handler" else 1)
        self.assertEqual(refusals[0].code, ErrorCode.NESTED_CALL)
        self.assertIn(method, refusals[0].message)
        self.assertEqual(robot.machine.getError(), refusals[0].getDetail())
        self.assertEqual((list(robot.machine.getStates()), list(robot.machine.getTransitions())), ([1, 2], [0, 1, 2]))
        robot.machine.setReportHandler(None)
        robot.machine.restart()
        self.assertEqual(robot.machine.getError().code, ErrorCode.OK)

    def testBlockReplacesRefusal(self):
        """The blocked state is told, even when a call was refused before it."""

        def intrude():
            """Make a refused call."""
            with self.assertRaises(SMNestedCallError):
                robot.machine.step()

        robot = makeLine(intrude, lambda: False)
        with self.assertRaises(SMBlockedError) as caught:
            robot.machine.start()
        self.assertEqual(caught.exception.stateId, 1)

    def testUncaughtRefusal(self):
        """A refusal that the action does not catch is an exception of this action (B22)."""
        robot = makeLine(lambda: robot.machine.start())
        with self.assertRaises(SMNestedCallError):
            robot.machine.start()
        self.assertIs(robot.machine.step(), Status.ERROR)

    def testAllowedCalls(self):
        """What only reads, and another machine, can be used from an action."""
        other = makeLine()
        robot = makeLine(lambda: (robot.machine.getError(), robot.machine.getStates(), robot.machine.getName(), other.machine.start()))
        self.assertIs(robot.machine.start(), Status.FINISHED)
        self.assertEqual(robot.takeLog(), other.takeLog())


class ExceptionTest(unittest.TestCase):
    """B22."""

    def checkException(self, robot, raised, stateId, start):
        """Check what the caller sees, then that the machine can run again.

        Args:
            robot (Robot): machine, that raises once
            raised (BaseException): exception
            stateId (int): state that must be told, or None
            start (Callable): what runs the machine

        """
        with self.assertRaises(type(raised)) as caught:
            start()
        self.assertIs(caught.exception, raised)
        self.assertIsNone(caught.exception.__cause__)
        error = robot.machine.getError()
        self.assertEqual((error.code, error.stateId), (ErrorCode.EXCEPTION, stateId))
        self.assertIn(type(raised).__name__, error.message)
        robot.takeLog()
        self.assertIs(robot.machine.step(), Status.ERROR)
        self.assertEqual(robot.takeLog(), "")
        self.assertIs(robot.machine.start(), Status.FINISHED)
        self.assertEqual(robot.takeLog(), "e0 a1 e1 a2 e2")

    def testEverywhere(self):
        """From an action, an evaluation and the handler, with start and with step."""
        for raised in (ValueError("no"), KeyboardInterrupt(), SystemExit(3), SMBlockedError(ErrorCode.BLOCKED, "of another machine", 7)):
            for isStepping in (False, True):
                with self.subTest(raised=type(raised).__name__, isStepping=isStepping):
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

                    for robot, stateId in ((makeLine(fail), 1), (makeLine(None, fail), 1), (makeLine(), None)):
                        waiting[:] = [raised]
                        if stateId is None:
                            robot.machine.setReportHandler(fail)
                        run = (lambda robot=robot: [robot.machine.step() for _ in range(3)]) if isStepping else robot.machine.start
                        self.checkException(robot, raised, stateId, run)

    def testInJump(self):
        """The state told is the one whose action raised, and the machine is left there."""
        robot = makeNested(lambda: 1 / 0)
        with self.assertRaises(ZeroDivisionError):
            robot.machine.start()
        self.assertEqual(robot.machine.getError().stateId, 2)
        self.assertEqual(robot.takeLog(), "e0 a5 e1 a1 a2")

    def testTruthThatRaises(self):
        """A result whose truth cannot be told is an exception of the evaluation."""

        class Vague:
            """A result like a comparison of arrays."""

            def __bool__(self):
                """Refuse to be true or false.

                Raises:
                    ValueError: always

                """
                raise ValueError("vague")

        robot = makeLine(evaluation=Vague)
        with self.assertRaises(ValueError):
            robot.machine.start()

    def testStopRequestIsKept(self):
        """A stop requested in an action that raises did not end the machine, so it ends the next start."""

        def fail():
            """Request a stop, and raise.

            Raises:
                ValueError: always

            """
            robot.machine.stop()
            raise ValueError

        robot = makeLine(fail)
        with self.assertRaises(ValueError):
            robot.machine.start()
        robot.takeLog()
        self.assertIs(robot.machine.start(), Status.FINISHED)
        self.assertEqual(robot.takeLog(), "")


class SeveralMachinesTest(unittest.TestCase):
    """B19."""

    def testStepsInTurn(self):
        """Machines that step in turn, and that share their states, do not disturb each other."""
        first = makeLine()
        second = StateMachine("second")
        for state in first.machine.getStates().values():
            second.addState(state)
        for transition in first.machine.getTransitions().values():
            second.addTransition(transition)
        first.machine.step()
        self.assertIs(second.step(), Status.RUNNING)
        first.machine.step()
        self.assertIs(first.machine.step(), Status.FINISHED)
        self.assertIs(second.step(), Status.RUNNING)
        self.assertIs(second.step(), Status.FINISHED)

    def testThreads(self):
        """Eight threads run each its machine, some of which fail."""
        problems = []

        def runMachine(number):
            """Run a machine many times.

            Args:
                number (int): number of the thread; the odd ones have a machine that blocks

            """
            robot = makeLine(evaluation=lambda: number % 2 == 0)
            for _ in range(200):
                status = Status.RUNNING
                robot.machine.restart()
                while status is Status.RUNNING:
                    status = robot.machine.step()
                expected = (Status.ERROR, "e0 a1 e1", 1) if number % 2 else (Status.FINISHED, "e0 a1 e1 a2 e2", None)
                if (status, robot.takeLog(), robot.machine.getError().stateId) != expected:
                    problems.append(number)

        threads = [threading.Thread(target=runMachine, args=(number,)) for number in range(8)]
        for thread in threads:
            thread.start()
        for thread in threads:
            thread.join()
        self.assertEqual(problems, [])


if __name__ == "__main__":
    unittest.main()
