"""
File: integrity.py
Created Date: Tuesday, December 22nd 2026, 9:04:11 pm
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

"""Every check of a machine, loaded or built by hand (B13, B14, D3), and the tables that the steps use.

The checks stop at the first refusal. Each one relies on those before it: the parents are only followed between states that exist,
and the exits are only compared once the parents form no loop.
"""

from typing import Dict, List, Optional

from .corstate_error import ErrorCode, SMIntegrityError, SMMissingFunctionError
from .definition import Definition
from .parents import PARENT_ADVICE, find_loop, find_path, has_parents, infer_parents
from .state import State
from .transition import Transition
from .types import FINAL, INITIAL, MAX_ID, is_id, is_whole


class Structure:
    """The tables of a machine whose definition is accepted."""

    def __init__(self, states: Dict[int, State], parents: Dict[int, Optional[int]], transitions: List[Transition]) -> None:
        """Class constructor.

        Args:
            states (Dict[int, State]): states by ID
            parents (Dict[int, Optional[int]]): container of each state, None at the top level
            transitions (List[Transition]): transitions, in file order

        """
        self._states = states
        self._parents = parents
        self._transitions = {}
        self._all_transitions = list(transitions)
        for transition in transitions:
            key = (transition.get_in_out_id()[0], transition.get_interrupt())
            self._transitions.setdefault(key, []).append(transition)

    def get_state(self, state_id: int) -> State:
        """Return a state.

        Args:
            state_id (int): ID of the state

        Returns:
            State: state

        """
        return self._states[state_id]

    def get_path(self, state_id: int) -> List[int]:
        """List a state and those that contain it.

        Args:
            state_id (int): ID of the state

        Returns:
            List[int]: IDs, from the outermost container to the state itself

        """
        return find_path(self._parents, state_id)

    def get_transitions_from(self, origin: object, is_interrupt: bool) -> List[Transition]:
        """List the transitions of one kind that start at the same place (B4).

        Args:
            origin (object): INITIAL, a state, or the opposite of a state for its entry
            is_interrupt (bool): whether to list the interrupts, or the others

        Returns:
            List[Transition]: transitions, in file order

        """
        return self._transitions.get((origin, is_interrupt), [])

    def describe(self) -> dict:
        """Describe the machine by its IDs, with the keys and the values of a machine file, for its trace.

        Returns:
            dict: `states`, sorted by ID and with their effective parent, and `transitions`, in file order

        """
        states = []
        for state_id in sorted(self._states):
            parent_id = self._parents[state_id]
            states.append({"id": state_id} if parent_id is None else {"id": state_id, "parent": parent_id})

        transitions = []
        for transition in self._all_transitions:
            origin, target = transition.get_in_out_id()
            line = {"id": transition.get_id(), "id_in": "inf" if origin == INITIAL else origin, "id_out": "inf" if target == FINAL else target}
            transitions.append(dict(line, interrupt=True) if transition.get_interrupt() else line)

        return {"states": states, "transitions": transitions}


def check_definition(definition: Definition, is_strict: bool) -> Structure:
    """Check everything but the functions, so that a wrong machine is refused before the code of the user is imported.

    Args:
        definition (Definition): states and transitions
        is_strict (bool): whether there must be exactly one final transition (D3)

    Returns:
        Structure: tables for the steps

    Raises:
        SMIntegrityError: at the first rule that is broken

    """
    transitions = definition.get_transitions()
    states = check_states(definition.get_states())
    check_transitions(transitions, states)
    check_ends(transitions, is_strict)
    check_interrupts(transitions, states)

    are_given = has_parents(definition.get_states())
    parents = {state_id: state.get_parent() for state_id, state in states.items()} if are_given else infer_parents(states, transitions)
    check_parents(states, parents, transitions, are_given)
    check_exits(transitions, states, parents, are_given)

    return Structure(states, parents, transitions)


def check_functions(definition: Definition) -> None:
    """Check that every state has an action and every transition an evaluation (B13).

    Args:
        definition (Definition): states and transitions

    Raises:
        SMMissingFunctionError: with all those that have none

    """
    missing = [f"state {state.get_label()}" for state in definition.get_states() if not state.has_action()]
    missing += [f"transition {transition.get_id()}" for transition in definition.get_transitions() if not transition.has_evaluation()]
    if missing:
        raise SMMissingFunctionError(ErrorCode.MISSING_FUNCTION, f"without action or evaluation: {', '.join(missing)}")


def check_states(states: List[State]) -> Dict[int, State]:
    """Check the IDs of the states (B14).

    Args:
        states (List[State]): states

    Returns:
        Dict[int, State]: states by ID

    Raises:
        SMIntegrityError: when an ID is not one, is used twice, or is 0 for an encapsulating state

    """
    found = {}
    for state in states:
        state_id = state.get_id()
        if not is_id(state_id):
            raise SMIntegrityError(ErrorCode.INVALID_ID, f"state {state.get_label()} has a wrong ID: use whole numbers from 0 to {MAX_ID}")
        if state_id in found:
            raise SMIntegrityError(ErrorCode.DUPLICATE_STATE, f"two states have the ID {state_id}: {found[state_id].get_name()} and {state.get_name()}", state_id)
        if state_id == 0 and state.get_encapsulation():
            raise SMIntegrityError(ErrorCode.ENCAPSULATION_ZERO, f"the encapsulating state {state.get_name()} has the ID 0: -0 cannot be told from 0, use another ID", 0)
        found[state_id] = state
    return found


def check_transitions(transitions: List[Transition], states: Dict[int, State]) -> None:
    """Check the IDs of the transitions, and that their ends exist (B14).

    Args:
        transitions (List[Transition]): transitions
        states (Dict[int, State]): states by ID

    Raises:
        SMIntegrityError: when an ID is not one or is used twice, or when an end is not a state

    """
    known = set()
    for transition in transitions:
        transition_id = transition.get_id()
        if not is_id(transition_id):
            raise SMIntegrityError(ErrorCode.INVALID_ID, f"a transition has the ID {transition_id}: use whole numbers from 0 to {MAX_ID}")
        if transition_id in known:
            raise SMIntegrityError(ErrorCode.DUPLICATE_TRANSITION, f"two transitions have the ID {transition_id}")
        known.add(transition_id)

        origin, target = transition.get_in_out_id()
        if origin != INITIAL and not (is_whole(origin) and abs(origin) in states):
            raise SMIntegrityError(ErrorCode.UNKNOWN_STATE, f"transition {transition_id} starts at {origin}, which is not a state")
        if target != FINAL and not (is_whole(target) and abs(target) in states):
            raise SMIntegrityError(ErrorCode.UNKNOWN_STATE, f"transition {transition_id} goes to {target}, which is not a state")


def check_ends(transitions: List[Transition], is_strict: bool) -> None:
    """Count the initial and the final transitions (B14, D3).

    Args:
        transitions (List[Transition]): transitions
        is_strict (bool): whether there must be exactly one final transition

    Raises:
        SMIntegrityError: when there are too many, or too few

    """
    origins = [transition.get_in_out_id()[0] for transition in transitions]
    if origins.count(INITIAL) != 1:
        raise SMIntegrityError(ErrorCode.INITIAL_TRANSITION, f"there must be exactly one initial transition, and there are {origins.count(INITIAL)}")

    targets = [transition.get_in_out_id()[1] for transition in transitions]
    if is_strict and targets.count(FINAL) != 1:
        raise SMIntegrityError(ErrorCode.FINAL_TRANSITION, f"strict: there must be exactly one final transition, and there are {targets.count(FINAL)}")


def check_interrupts(transitions: List[Transition], states: Dict[int, State]) -> None:
    """Check that each interrupt leaves an encapsulating state (B14).

    Args:
        transitions (List[Transition]): transitions, whose ends exist
        states (Dict[int, State]): states by ID

    Raises:
        SMIntegrityError: when one does not

    """
    for transition in transitions:
        origin = transition.get_in_out_id()[0]
        if transition.get_interrupt() and not (origin in states and states[origin].get_encapsulation()):
            raise SMIntegrityError(ErrorCode.INVALID_INTERRUPT, f"transition {transition.get_id()} is an interrupt, but it does not start at an encapsulating state")


def check_parents(states: Dict[int, State], parents: Dict[int, Optional[int]], transitions: List[Transition], are_given: bool) -> None:
    """Check that the parents agree with the encapsulation, and form no loop (B14).

    When the parents are worked out, the states that contain others are those that have an entry (File format).

    Args:
        states (Dict[int, State]): states by ID
        parents (Dict[int, Optional[int]]): container of each state
        transitions (List[Transition]): transitions, whose ends exist
        are_given (bool): whether the parents were given, or worked out

    Raises:
        SMIntegrityError: when they do not agree

    """
    advice = "" if are_given else PARENT_ADVICE
    for state_id, parent_id in parents.items():
        if parent_id is not None and parent_id not in states:
            raise SMIntegrityError(ErrorCode.INVALID_PARENT, f"state {states[state_id].get_label()} has the parent {parent_id}, which is not a state", state_id)

    containers = set(parents.values()) if are_given else {-origin for origin, _ in map(Transition.get_in_out_id, transitions) if origin < 0}
    for state_id, state in states.items():
        if state.get_encapsulation() and state_id not in containers:
            raise SMIntegrityError(ErrorCode.INVALID_PARENT, f"state {state.get_label()} is encapsulating, but contains no state{advice}", state_id)
        if not state.get_encapsulation() and state_id in containers:
            raise SMIntegrityError(ErrorCode.INVALID_PARENT, f"state {state.get_label()} contains others, but is not encapsulating{advice}", state_id)

    looping = find_loop(parents)
    if looping is not None:
        raise SMIntegrityError(ErrorCode.PARENT_LOOP, f"state {states[looping].get_label()} is in states that contain each other{advice}", looping)


def check_exits(transitions: List[Transition], states: Dict[int, State], parents: Dict[int, Optional[int]], are_given: bool) -> None:
    """Check the ends written -X: X encapsulates, and its exit is reached from X, from inside it or from its entry (B14).

    Args:
        transitions (List[Transition]): transitions, whose ends exist
        states (Dict[int, State]): states by ID
        parents (Dict[int, Optional[int]]): container of each state, without loop
        are_given (bool): whether the parents were given, or worked out

    Raises:
        SMIntegrityError: when one is not possible

    """
    for transition in transitions:
        transition_id = transition.get_id()
        origin, target = transition.get_in_out_id()
        for end in (origin, target):
            if is_whole(end) and end < 0 and not states[-end].get_encapsulation():
                raise SMIntegrityError(ErrorCode.NOT_ENCAPSULATING, f"transition {transition_id} uses {end}, but state {-end} is not encapsulating")

        if target == FINAL or target >= 0:
            continue
        if origin == INITIAL:
            raise SMIntegrityError(ErrorCode.INITIAL_TRANSITION, f"the initial transition goes to {target}, the exit of a state that is not active")
        if -target not in find_path(parents, abs(origin)):
            advice = "" if are_given else PARENT_ADVICE
            raise SMIntegrityError(ErrorCode.INVALID_EXIT, f"transition {transition_id} goes to {target} from outside state {-target}{advice}")
