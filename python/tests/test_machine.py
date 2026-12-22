"""
File: test_machine.py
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

"""Building a machine by hand, the checks of its definition (B14, D3), and a wrong use of the package."""

import unittest

from CorState import FINAL, INITIAL, MAX_ID, ErrorCode, SMError, State, StateMachine, Status, Transition
from CorState.CorStateError import (
    SMAddingStateError,
    SMAddingTransitionError,
    SMArgumentError,
    SMExtensionName,
    SMIntegrityError,
    SMMissingFunctionError,
)

from .support import Robot


class OldInterfaceTest(unittest.TestCase):
    """What a program written for the first versions does."""

    def testImports(self):
        """Both ways to import give the same classes."""
        from CorState.State import State as stateClass
        from CorState.StateMachine import StateMachine as machineClass
        from CorState.Transition import Transition as transitionClass

        self.assertEqual((stateClass, machineClass, transitionClass), (State, StateMachine, Transition))

    def testAutomaticIDs(self):
        """A state and a transition without ID get the next number."""
        first, second = State(), State()
        self.assertEqual(second.getID(), first.getID() + 1)
        first, second = Transition(), Transition()
        self.assertEqual(second.getID(), first.getID() + 1)

    def testSimpleMachine(self):
        """The machine of the old tests runs, with math.inf for the two ends and without any check asked."""
        calls = []
        machine = StateMachine("test")
        state, first, last = State(), Transition(), Transition()
        machine.addState(state)
        machine.addTransition(first)
        machine.addTransition(last)
        state.addAction(lambda: calls.append("move"))
        first.setInOutID(float("inf"), state.getID())
        first.addEvaluation(lambda: True)
        last.setInOutID(state.getID(), -float("inf"))
        last.addEvaluation(lambda: True)
        self.assertIs(machine.start(), Status.FINISHED)
        self.assertEqual((calls, machine.getName(), len(machine.getStates()), len(machine.getTransitions())), (["move"], "test", 1, 2))
        self.assertIn("State Machine name: test", repr(machine))

    def testAddNothing(self):
        """addState and addTransition without value add an empty one, which the check refuses."""
        machine = StateMachine("test")
        machine.addState()
        machine.addTransition()
        self.assertEqual((len(machine.getStates()), len(machine.getTransitions())), (1, 1))
        with self.assertRaises(SMIntegrityError):
            machine.start()

    def testRemove(self):
        """An ID that does not exist is a KeyError, as before, and what is given back is a copy."""
        robot = Robot()
        robot.addState(1)
        robot.addTransition(0, INITIAL, 1)
        robot.machine.getStates().clear()
        robot.machine.getTransitions().clear()
        robot.machine.removeState(1)
        robot.machine.removeTransition(0)
        self.assertEqual((robot.machine.getStates(), robot.machine.getTransitions()), ({}, {}))
        with self.assertRaises(KeyError):
            robot.machine.removeState(1)
        with self.assertRaises(KeyError):
            robot.machine.removeTransition(0)


class MisuseTest(unittest.TestCase):
    """Wrong types, None, and the same object twice."""

    def testWrongValues(self):
        """A wrong type is refused where it is given."""
        calls = [
            lambda: State("1"),
            lambda: State(True),
            lambda: State(1.0),
            lambda: Transition("1"),
            lambda: State(1).addAction("move"),
            lambda: State(1).setEncapsulation(1),
            lambda: State(1).setEncapsulation(None),
            lambda: State(1).setParent("2"),
            lambda: Transition(1).addEvaluation(True),
            lambda: Transition(1).setInterrupt("yes"),
            lambda: StateMachine("robot").loadJSON(None),
            lambda: StateMachine("robot").loadJSON(3),
        ]
        for number, call in enumerate(calls):
            with self.subTest(number=number), self.assertRaises(SMArgumentError) as caught:
                call()
            self.assertIsInstance(caught.exception, TypeError)
            self.assertEqual(caught.exception.code, ErrorCode.INVALID_ARGUMENT)

    def testAddWrongValues(self):
        """Only a state is added as a state, and only a transition as a transition."""
        machine = StateMachine("robot")
        for value in ("state", 1, Transition(1), State):
            with self.assertRaises(SMAddingStateError):
                machine.addState(value)
        for value in ("transition", 1, State(1), Transition):
            with self.assertRaises(SMAddingTransitionError):
                machine.addTransition(value)
        with self.assertRaises(SMError):
            machine.addState({"id": 1})
        with self.assertRaises(SMExtensionName):
            machine.addState({"id": 1, "action": "move"})
        self.assertEqual((machine.getStates(), machine.getTransitions()), ({}, {}))

    def testAddTwice(self):
        """The same object is refused the second time, and accepted again once removed."""
        machine, state, transition = StateMachine("robot"), State(1), Transition(1)
        machine.addState(state)
        machine.addTransition(transition)
        with self.assertRaises(SMAddingStateError) as caught:
            machine.addState(state)
        self.assertEqual(caught.exception.code, ErrorCode.ALREADY_ADDED)
        with self.assertRaises(SMAddingTransitionError) as caught:
            machine.addTransition(transition)
        self.assertEqual(caught.exception.code, ErrorCode.ALREADY_ADDED)
        machine.removeState(1)
        machine.addState(state)

    def testMissingFunctions(self):
        """Every state without action and every transition without evaluation is named."""
        machine = StateMachine("robot")
        machine.addState(State(1))
        first = Transition(0)
        first.setInOutID(INITIAL, 1)
        machine.addTransition(first)
        with self.assertRaises(SMMissingFunctionError) as caught:
            machine.checkIntegrity()
        self.assertEqual(caught.exception.message, "without action or evaluation: state 1 (unnamed), transition 0")
        self.assertEqual(machine.getError(), caught.exception.getDetail())


class IntegrityTest(unittest.TestCase):
    """The code of each refusal."""

    def checkRefusal(self, code, states, transitions, strict=False):
        """Check that a machine is refused, by the check and by the first step, without any call.

        Args:
            code (ErrorCode): code that is expected
            states (list): arguments of Robot.addState
            transitions (list): origin and target of each transition, and whether it is an interrupt
            strict (bool, optional): value for the check. Defaults to False.

        """
        robot = Robot()
        for arguments in states:
            robot.addState(*arguments)
        for number, (origin, target, *interrupt) in enumerate(transitions):
            robot.addTransition(number, origin, target, None, *interrupt)
        with self.assertRaises(SMIntegrityError) as caught:
            robot.machine.checkIntegrity(strict)
        self.assertEqual(caught.exception.code, code, caught.exception.message)
        self.assertEqual(robot.machine.getError().code, code)
        with self.assertRaises(SMIntegrityError):
            robot.machine.step()
        self.assertEqual(robot.log, [])

    def testCodes(self):
        """Each rule has its own code."""
        start = (INITIAL, 1)
        inside = [(1, None, True), (2, 1)]
        self.checkRefusal(ErrorCode.INITIAL_TRANSITION, [], [])
        self.checkRefusal(ErrorCode.INITIAL_TRANSITION, [(1,)], [start, start])
        self.checkRefusal(ErrorCode.INITIAL_TRANSITION, inside, [(INITIAL, -1), (-1, 2)])
        self.checkRefusal(ErrorCode.INVALID_ID, [(-1,)], [start])
        self.checkRefusal(ErrorCode.INVALID_ID, [(MAX_ID + 1,)], [start])
        self.checkRefusal(ErrorCode.DUPLICATE_STATE, [(1,), (1,)], [start])
        self.checkRefusal(ErrorCode.UNKNOWN_STATE, [(1,)], [start, (1, 4)])
        self.checkRefusal(ErrorCode.UNKNOWN_STATE, [(1,)], [start, (4, 1)])
        self.checkRefusal(ErrorCode.UNKNOWN_STATE, [(1,)], [start, (1, INITIAL)])
        self.checkRefusal(ErrorCode.UNKNOWN_STATE, [(1,)], [start, (None, None)])
        self.checkRefusal(ErrorCode.UNKNOWN_STATE, [(1,)], [start, (True, "1")])
        self.checkRefusal(ErrorCode.FINAL_TRANSITION, [(1,)], [start], True)
        self.checkRefusal(ErrorCode.ENCAPSULATION_ZERO, [(0, None, True), (1, 0)], [start])
        self.checkRefusal(ErrorCode.INVALID_INTERRUPT, [(1,)], [start, (1, 1, True)])
        self.checkRefusal(ErrorCode.INVALID_INTERRUPT, inside, [start, (-1, 2, True)])
        self.checkRefusal(ErrorCode.NOT_ENCAPSULATING, [(1,), *[(3, None, True), (4, 3)]], [start, (1, -1)])
        self.checkRefusal(ErrorCode.INVALID_EXIT, [*inside, (3,)], [start, (3, -1)])
        self.checkRefusal(ErrorCode.INVALID_PARENT, [(1, 7)], [start])
        self.checkRefusal(ErrorCode.INVALID_PARENT, [(1,), (2, 1)], [start])
        self.checkRefusal(ErrorCode.INVALID_PARENT, [(1, None, True)], [start])
        self.checkRefusal(ErrorCode.PARENT_LOOP, [(1,), (2, 3, True), (3, 2, True)], [start])
        self.checkRefusal(ErrorCode.AMBIGUOUS_PARENT, [(1, None, True), (2,)], [start, (-1, 2), (1, 2)])

    def testDuplicateTransition(self):
        """Two transitions with one ID are found by the check."""
        robot = Robot()
        robot.addState(1)
        robot.addTransition(0, INITIAL, 1)
        robot.addTransition(0, 1, FINAL)
        with self.assertRaises(SMIntegrityError) as caught:
            robot.machine.checkIntegrity()
        self.assertEqual(caught.exception.code, ErrorCode.DUPLICATE_TRANSITION)

    def testParentsAreWorkedOutAgain(self):
        """Parents worked out by a check are not given ones for the next check, nor told by getParent."""
        robot = Robot()
        robot.addState(1, encapsulation=True)
        robot.addState(2)
        robot.addTransition(0, INITIAL, 1)
        robot.addTransition(1, -1, 2)
        robot.machine.checkIntegrity()
        self.assertIsNone(robot.machine.getStates()[2].getParent())
        robot.addState(3)
        robot.addTransition(2, 2, 3)
        robot.addTransition(3, 3, -1)
        robot.machine.checkIntegrity()

    def testDeepMachine(self):
        """A thousand levels are neither a problem of depth nor of time."""
        robot = Robot()
        for stateId in range(1, 1001):
            robot.addState(stateId, stateId - 1 or None, stateId < 1000)
        robot.addTransition(0, INITIAL, 1000)
        robot.machine.step()
        self.assertEqual(robot.log[-1], "a1000")
        self.assertEqual(len(robot.log), 1001)


if __name__ == "__main__":
    unittest.main()
