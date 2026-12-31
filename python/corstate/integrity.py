"""
File: Integrity.py
Created Date: Tuesday, December 22nd 2026, 9:04:11 pm
Author: Zentetsu

----

Last Modified: Wed Dec 23 2026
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

from .CorStateError import ErrorCode, SMIntegrityError, SMMissingFunctionError
from .Definition import Definition
from .Parents import PARENT_ADVICE, findLoop, findPath, hasParents, inferParents
from .State import State
from .Transition import Transition
from .Types import FINAL, INITIAL, MAX_ID, isID, isWhole


class Structure:
    """The tables of a machine whose definition is accepted."""

    def __init__(self, states: Dict[int, State], parents: Dict[int, Optional[int]], transitions: List[Transition]) -> None:
        """Class constructor.

        Args:
            states (Dict[int, State]): states by ID
            parents (Dict[int, Optional[int]]): container of each state, None at the top level
            transitions (List[Transition]): transitions, in file order

        """
        self.__states = states
        self.__parents = parents
        self.__transitions = {}
        self.__allTransitions = list(transitions)
        for transition in transitions:
            key = (transition.getInOutID()[0], transition.getInterrupt())
            self.__transitions.setdefault(key, []).append(transition)

    def getState(self, stateId: int) -> State:
        """Return a state.

        Args:
            stateId (int): ID of the state

        Returns:
            State: state

        """
        return self.__states[stateId]

    def getPath(self, stateId: int) -> List[int]:
        """List a state and those that contain it.

        Args:
            stateId (int): ID of the state

        Returns:
            List[int]: IDs, from the outermost container to the state itself

        """
        return findPath(self.__parents, stateId)

    def getTransitionsFrom(self, origin: object, isInterrupt: bool) -> List[Transition]:
        """List the transitions of one kind that start at the same place (B4).

        Args:
            origin (object): INITIAL, a state, or the opposite of a state for its entry
            isInterrupt (bool): whether to list the interrupts, or the others

        Returns:
            List[Transition]: transitions, in file order

        """
        return self.__transitions.get((origin, isInterrupt), [])

    def describe(self) -> dict:
        """Describe the machine by its IDs, with the keys and the values of a machine file, for its trace.

        Returns:
            dict: `states`, sorted by ID and with their effective parent, and `transitions`, in file order

        """
        states = []
        for stateId in sorted(self.__states):
            parentId = self.__parents[stateId]
            states.append({"id": stateId} if parentId is None else {"id": stateId, "parent": parentId})

        transitions = []
        for transition in self.__allTransitions:
            origin, target = transition.getInOutID()
            line = {"id": transition.getID(), "id_in": "inf" if origin == INITIAL else origin, "id_out": "inf" if target == FINAL else target}
            transitions.append(dict(line, interrupt=True) if transition.getInterrupt() else line)

        return {"states": states, "transitions": transitions}


def checkDefinition(definition: Definition, isStrict: bool) -> Structure:
    """Check everything but the functions, so that a wrong machine is refused before the code of the user is imported.

    Args:
        definition (Definition): states and transitions
        isStrict (bool): whether there must be exactly one final transition (D3)

    Returns:
        Structure: tables for the steps

    Raises:
        SMIntegrityError: at the first rule that is broken

    """
    transitions = definition.getTransitions()
    states = checkStates(definition.getStates())
    checkTransitions(transitions, states)
    checkEnds(transitions, isStrict)
    checkInterrupts(transitions, states)

    areGiven = hasParents(definition.getStates())
    parents = {stateId: state.getParent() for stateId, state in states.items()} if areGiven else inferParents(states, transitions)
    checkParents(states, parents, transitions, areGiven)
    checkExits(transitions, states, parents, areGiven)

    return Structure(states, parents, transitions)


def checkFunctions(definition: Definition) -> None:
    """Check that every state has an action and every transition an evaluation (B13).

    Args:
        definition (Definition): states and transitions

    Raises:
        SMMissingFunctionError: with all those that have none

    """
    missing = [f"state {state.getLabel()}" for state in definition.getStates() if not state.hasAction()]
    missing += [f"transition {transition.getID()}" for transition in definition.getTransitions() if not transition.hasEvaluation()]
    if missing:
        raise SMMissingFunctionError(ErrorCode.MISSING_FUNCTION, f"without action or evaluation: {', '.join(missing)}")


def checkStates(states: List[State]) -> Dict[int, State]:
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
        stateId = state.getID()
        if not isID(stateId):
            raise SMIntegrityError(ErrorCode.INVALID_ID, f"state {state.getLabel()} has a wrong ID: use whole numbers from 0 to {MAX_ID}")
        if stateId in found:
            raise SMIntegrityError(ErrorCode.DUPLICATE_STATE, f"two states have the ID {stateId}: {found[stateId].getName()} and {state.getName()}", stateId)
        if stateId == 0 and state.getEncapsulation():
            raise SMIntegrityError(ErrorCode.ENCAPSULATION_ZERO, f"the encapsulating state {state.getName()} has the ID 0: -0 cannot be told from 0, use another ID", 0)
        found[stateId] = state
    return found


def checkTransitions(transitions: List[Transition], states: Dict[int, State]) -> None:
    """Check the IDs of the transitions, and that their ends exist (B14).

    Args:
        transitions (List[Transition]): transitions
        states (Dict[int, State]): states by ID

    Raises:
        SMIntegrityError: when an ID is not one or is used twice, or when an end is not a state

    """
    known = set()
    for transition in transitions:
        transitionId = transition.getID()
        if not isID(transitionId):
            raise SMIntegrityError(ErrorCode.INVALID_ID, f"a transition has the ID {transitionId}: use whole numbers from 0 to {MAX_ID}")
        if transitionId in known:
            raise SMIntegrityError(ErrorCode.DUPLICATE_TRANSITION, f"two transitions have the ID {transitionId}")
        known.add(transitionId)

        origin, target = transition.getInOutID()
        if origin != INITIAL and not (isWhole(origin) and abs(origin) in states):
            raise SMIntegrityError(ErrorCode.UNKNOWN_STATE, f"transition {transitionId} starts at {origin}, which is not a state")
        if target != FINAL and not (isWhole(target) and abs(target) in states):
            raise SMIntegrityError(ErrorCode.UNKNOWN_STATE, f"transition {transitionId} goes to {target}, which is not a state")


def checkEnds(transitions: List[Transition], isStrict: bool) -> None:
    """Count the initial and the final transitions (B14, D3).

    Args:
        transitions (List[Transition]): transitions
        isStrict (bool): whether there must be exactly one final transition

    Raises:
        SMIntegrityError: when there are too many, or too few

    """
    origins = [transition.getInOutID()[0] for transition in transitions]
    if origins.count(INITIAL) != 1:
        raise SMIntegrityError(ErrorCode.INITIAL_TRANSITION, f"there must be exactly one initial transition, and there are {origins.count(INITIAL)}")

    targets = [transition.getInOutID()[1] for transition in transitions]
    if isStrict and targets.count(FINAL) != 1:
        raise SMIntegrityError(ErrorCode.FINAL_TRANSITION, f"strict: there must be exactly one final transition, and there are {targets.count(FINAL)}")


def checkInterrupts(transitions: List[Transition], states: Dict[int, State]) -> None:
    """Check that each interrupt leaves an encapsulating state (B14).

    Args:
        transitions (List[Transition]): transitions, whose ends exist
        states (Dict[int, State]): states by ID

    Raises:
        SMIntegrityError: when one does not

    """
    for transition in transitions:
        origin = transition.getInOutID()[0]
        if transition.getInterrupt() and not (origin in states and states[origin].getEncapsulation()):
            raise SMIntegrityError(ErrorCode.INVALID_INTERRUPT, f"transition {transition.getID()} is an interrupt, but it does not start at an encapsulating state")


def checkParents(states: Dict[int, State], parents: Dict[int, Optional[int]], transitions: List[Transition], areGiven: bool) -> None:
    """Check that the parents agree with the encapsulation, and form no loop (B14).

    When the parents are worked out, the states that contain others are those that have an entry (File format).

    Args:
        states (Dict[int, State]): states by ID
        parents (Dict[int, Optional[int]]): container of each state
        transitions (List[Transition]): transitions, whose ends exist
        areGiven (bool): whether the parents were given, or worked out

    Raises:
        SMIntegrityError: when they do not agree

    """
    advice = "" if areGiven else PARENT_ADVICE
    for stateId, parentId in parents.items():
        if parentId is not None and parentId not in states:
            raise SMIntegrityError(ErrorCode.INVALID_PARENT, f"state {states[stateId].getLabel()} has the parent {parentId}, which is not a state", stateId)

    containers = set(parents.values()) if areGiven else {-origin for origin, _ in map(Transition.getInOutID, transitions) if origin < 0}
    for stateId, state in states.items():
        if state.getEncapsulation() and stateId not in containers:
            raise SMIntegrityError(ErrorCode.INVALID_PARENT, f"state {state.getLabel()} is encapsulating, but contains no state{advice}", stateId)
        if not state.getEncapsulation() and stateId in containers:
            raise SMIntegrityError(ErrorCode.INVALID_PARENT, f"state {state.getLabel()} contains others, but is not encapsulating{advice}", stateId)

    looping = findLoop(parents)
    if looping is not None:
        raise SMIntegrityError(ErrorCode.PARENT_LOOP, f"state {states[looping].getLabel()} is in states that contain each other{advice}", looping)


def checkExits(transitions: List[Transition], states: Dict[int, State], parents: Dict[int, Optional[int]], areGiven: bool) -> None:
    """Check the ends written -X: X encapsulates, and its exit is reached from X, from inside it or from its entry (B14).

    Args:
        transitions (List[Transition]): transitions, whose ends exist
        states (Dict[int, State]): states by ID
        parents (Dict[int, Optional[int]]): container of each state, without loop
        areGiven (bool): whether the parents were given, or worked out

    Raises:
        SMIntegrityError: when one is not possible

    """
    for transition in transitions:
        transitionId = transition.getID()
        origin, target = transition.getInOutID()
        for end in (origin, target):
            if isWhole(end) and end < 0 and not states[-end].getEncapsulation():
                raise SMIntegrityError(ErrorCode.NOT_ENCAPSULATING, f"transition {transitionId} uses {end}, but state {-end} is not encapsulating")

        if target == FINAL or target >= 0:
            continue
        if origin == INITIAL:
            raise SMIntegrityError(ErrorCode.INITIAL_TRANSITION, f"the initial transition goes to {target}, the exit of a state that is not active")
        if -target not in findPath(parents, abs(origin)):
            advice = "" if areGiven else PARENT_ADVICE
            raise SMIntegrityError(ErrorCode.INVALID_EXIT, f"transition {transitionId} goes to {target} from outside state {-target}{advice}")
