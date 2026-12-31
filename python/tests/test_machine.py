"""
File: test_machine.py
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

"""Building a machine by hand, the checks of its definition (B14, D3), and a wrong use of the package."""

import unittest

from corstate import FINAL, INITIAL, MAX_ID, ErrorCode, SMError, State, StateMachine, Status, Transition
from corstate.corstate_error import (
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

    def test_imports(self):
        """Both ways to import give the same classes."""
        from corstate.state import State as ModuleState
        from corstate.state_machine import StateMachine as ModuleStateMachine
        from corstate.transition import Transition as ModuleTransition

        self.assertEqual((ModuleState, ModuleStateMachine, ModuleTransition), (State, StateMachine, Transition))

    def test_automatic_ids(self):
        """A state and a transition without ID get the next number."""
        first, second = State(), State()
        self.assertEqual(second.get_id(), first.get_id() + 1)
        first, second = Transition(), Transition()
        self.assertEqual(second.get_id(), first.get_id() + 1)

    def test_simple_machine(self):
        """The machine of the old tests runs, with math.inf for the two ends and without any check asked."""
        calls = []
        machine = StateMachine("test")
        state, first, last = State(), Transition(), Transition()
        machine.add_state(state)
        machine.add_transition(first)
        machine.add_transition(last)
        state.add_action(lambda: calls.append("move"))
        first.set_in_out_id(float("inf"), state.get_id())
        first.add_evaluation(lambda: True)
        last.set_in_out_id(state.get_id(), -float("inf"))
        last.add_evaluation(lambda: True)
        self.assertIs(machine.start(), Status.FINISHED)
        self.assertEqual((calls, machine.get_name(), len(machine.get_states()), len(machine.get_transitions())), (["move"], "test", 1, 2))
        self.assertIn("State Machine name: test", repr(machine))

    def test_add_nothing(self):
        """add_state and add_transition without value add an empty one, which the check refuses."""
        machine = StateMachine("test")
        machine.add_state()
        machine.add_transition()
        self.assertEqual((len(machine.get_states()), len(machine.get_transitions())), (1, 1))
        with self.assertRaises(SMIntegrityError):
            machine.start()

    def test_remove(self):
        """An ID that does not exist is a KeyError, as before, and what is given back is a copy."""
        robot = Robot()
        robot.add_state(1)
        robot.add_transition(0, INITIAL, 1)
        robot.machine.get_states().clear()
        robot.machine.get_transitions().clear()
        robot.machine.remove_state(1)
        robot.machine.remove_transition(0)
        self.assertEqual((robot.machine.get_states(), robot.machine.get_transitions()), ({}, {}))
        with self.assertRaises(KeyError):
            robot.machine.remove_state(1)
        with self.assertRaises(KeyError):
            robot.machine.remove_transition(0)


class MisuseTest(unittest.TestCase):
    """Wrong types, None, and the same object twice."""

    def test_wrong_values(self):
        """A wrong type is refused where it is given."""
        calls = [
            lambda: State("1"),
            lambda: State(True),
            lambda: State(1.0),
            lambda: Transition("1"),
            lambda: State(1).add_action("move"),
            lambda: State(1).set_encapsulation(1),
            lambda: State(1).set_encapsulation(None),
            lambda: State(1).set_parent("2"),
            lambda: Transition(1).add_evaluation(True),
            lambda: Transition(1).set_interrupt("yes"),
            lambda: StateMachine("robot").load_json(None),
            lambda: StateMachine("robot").load_json(3),
        ]
        for number, call in enumerate(calls):
            with self.subTest(number=number), self.assertRaises(SMArgumentError) as caught:
                call()
            self.assertIsInstance(caught.exception, TypeError)
            self.assertEqual(caught.exception.code, ErrorCode.INVALID_ARGUMENT)

    def test_add_wrong_values(self):
        """Only a state is added as a state, and only a transition as a transition."""
        machine = StateMachine("robot")
        for value in ("state", 1, Transition(1), State):
            with self.assertRaises(SMAddingStateError):
                machine.add_state(value)
        for value in ("transition", 1, State(1), Transition):
            with self.assertRaises(SMAddingTransitionError):
                machine.add_transition(value)
        with self.assertRaises(SMError):
            machine.add_state({"id": 1})
        with self.assertRaises(SMExtensionName):
            machine.add_state({"id": 1, "action": "move"})
        self.assertEqual((machine.get_states(), machine.get_transitions()), ({}, {}))

    def test_add_twice(self):
        """The same object is refused the second time, and accepted again once removed."""
        machine, state, transition = StateMachine("robot"), State(1), Transition(1)
        machine.add_state(state)
        machine.add_transition(transition)
        with self.assertRaises(SMAddingStateError) as caught:
            machine.add_state(state)
        self.assertEqual(caught.exception.code, ErrorCode.ALREADY_ADDED)
        with self.assertRaises(SMAddingTransitionError) as caught:
            machine.add_transition(transition)
        self.assertEqual(caught.exception.code, ErrorCode.ALREADY_ADDED)
        machine.remove_state(1)
        machine.add_state(state)

    def test_missing_functions(self):
        """Every state without action and every transition without evaluation is named."""
        machine = StateMachine("robot")
        machine.add_state(State(1))
        first = Transition(0)
        first.set_in_out_id(INITIAL, 1)
        machine.add_transition(first)
        with self.assertRaises(SMMissingFunctionError) as caught:
            machine.check_integrity()
        self.assertEqual(caught.exception.message, "without action or evaluation: state 1 (unnamed), transition 0")
        self.assertEqual(machine.get_error(), caught.exception.get_detail())


class IntegrityTest(unittest.TestCase):
    """The code of each refusal."""

    def check_refusal(self, code, states, transitions, strict=False):
        """Check that a machine is refused, by the check and by the first step, without any call.

        Args:
            code (ErrorCode): code that is expected
            states (list): arguments of Robot.add_state
            transitions (list): origin and target of each transition, and whether it is an interrupt
            strict (bool, optional): value for the check. Defaults to False.

        """
        robot = Robot()
        for arguments in states:
            robot.add_state(*arguments)
        for number, (origin, target, *interrupt) in enumerate(transitions):
            robot.add_transition(number, origin, target, None, *interrupt)
        with self.assertRaises(SMIntegrityError) as caught:
            robot.machine.check_integrity(strict)
        self.assertEqual(caught.exception.code, code, caught.exception.message)
        self.assertEqual(robot.machine.get_error().code, code)
        with self.assertRaises(SMIntegrityError):
            robot.machine.step()
        self.assertEqual(robot.log, [])

    def test_codes(self):
        """Each rule has its own code."""
        start = (INITIAL, 1)
        inside = [(1, None, True), (2, 1)]
        self.check_refusal(ErrorCode.INITIAL_TRANSITION, [], [])
        self.check_refusal(ErrorCode.INITIAL_TRANSITION, [(1,)], [start, start])
        self.check_refusal(ErrorCode.INITIAL_TRANSITION, inside, [(INITIAL, -1), (-1, 2)])
        self.check_refusal(ErrorCode.INVALID_ID, [(-1,)], [start])
        self.check_refusal(ErrorCode.INVALID_ID, [(MAX_ID + 1,)], [start])
        self.check_refusal(ErrorCode.DUPLICATE_STATE, [(1,), (1,)], [start])
        self.check_refusal(ErrorCode.UNKNOWN_STATE, [(1,)], [start, (1, 4)])
        self.check_refusal(ErrorCode.UNKNOWN_STATE, [(1,)], [start, (4, 1)])
        self.check_refusal(ErrorCode.UNKNOWN_STATE, [(1,)], [start, (1, INITIAL)])
        self.check_refusal(ErrorCode.UNKNOWN_STATE, [(1,)], [start, (None, None)])
        self.check_refusal(ErrorCode.UNKNOWN_STATE, [(1,)], [start, (True, "1")])
        self.check_refusal(ErrorCode.FINAL_TRANSITION, [(1,)], [start], True)
        self.check_refusal(ErrorCode.ENCAPSULATION_ZERO, [(0, None, True), (1, 0)], [start])
        self.check_refusal(ErrorCode.INVALID_INTERRUPT, [(1,)], [start, (1, 1, True)])
        self.check_refusal(ErrorCode.INVALID_INTERRUPT, inside, [start, (-1, 2, True)])
        self.check_refusal(ErrorCode.NOT_ENCAPSULATING, [(1,), *[(3, None, True), (4, 3)]], [start, (1, -1)])
        self.check_refusal(ErrorCode.INVALID_EXIT, [*inside, (3,)], [start, (3, -1)])
        self.check_refusal(ErrorCode.INVALID_PARENT, [(1, 7)], [start])
        self.check_refusal(ErrorCode.INVALID_PARENT, [(1,), (2, 1)], [start])
        self.check_refusal(ErrorCode.INVALID_PARENT, [(1, None, True)], [start])
        self.check_refusal(ErrorCode.PARENT_LOOP, [(1,), (2, 3, True), (3, 2, True)], [start])
        self.check_refusal(ErrorCode.AMBIGUOUS_PARENT, [(1, None, True), (2,)], [start, (-1, 2), (1, 2)])

    def test_duplicate_transition(self):
        """Two transitions with one ID are found by the check."""
        robot = Robot()
        robot.add_state(1)
        robot.add_transition(0, INITIAL, 1)
        robot.add_transition(0, 1, FINAL)
        with self.assertRaises(SMIntegrityError) as caught:
            robot.machine.check_integrity()
        self.assertEqual(caught.exception.code, ErrorCode.DUPLICATE_TRANSITION)

    def test_parents_are_worked_out_again(self):
        """Parents worked out by a check are not given ones for the next check, nor told by get_parent."""
        robot = Robot()
        robot.add_state(1, encapsulation=True)
        robot.add_state(2)
        robot.add_transition(0, INITIAL, 1)
        robot.add_transition(1, -1, 2)
        robot.machine.check_integrity()
        self.assertIsNone(robot.machine.get_states()[2].get_parent())
        robot.add_state(3)
        robot.add_transition(2, 2, 3)
        robot.add_transition(3, 3, -1)
        robot.machine.check_integrity()

    def test_deep_machine(self):
        """A thousand levels are neither a problem of depth nor of time."""
        robot = Robot()
        for state_id in range(1, 1001):
            robot.add_state(state_id, state_id - 1 or None, state_id < 1000)
        robot.add_transition(0, INITIAL, 1000)
        robot.machine.step()
        self.assertEqual(robot.log[-1], "a1000")
        self.assertEqual(len(robot.log), 1001)


if __name__ == "__main__":
    unittest.main()
