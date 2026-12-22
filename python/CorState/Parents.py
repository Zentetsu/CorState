"""
File: Parents.py
Created Date: Tuesday, December 22nd 2026, 9:04:11 pm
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

"""Which state contains which (B11), and how it is worked out when no state says it (File format)."""

from typing import Dict, List, Optional

from .CorStateError import ErrorCode, SMIntegrityError
from .State import State
from .Transition import Transition
from .Types import FINAL, INITIAL

PARENT_ADVICE = "; no state has a `parent` key, so the machine may not be read as it was drawn: add `parent` keys"


def hasParents(states: List[State]) -> bool:
    """Check whether the parents are given, by one state at least.

    Args:
        states (List[State]): states of the machine

    Returns:
        bool: False when they have to be worked out

    """
    return any(state.getParent() is not None for state in states)


def inferParents(states: Dict[int, State], transitions: List[Transition]) -> Dict[int, Optional[int]]:
    """Work out the parents by following the transitions from the start of each level.

    Args:
        states (Dict[int, State]): states by ID
        transitions (List[Transition]): transitions, whose ends are known states

    Returns:
        Dict[int, Optional[int]]: container of each state, None at the top level and for a state that nothing reaches

    Raises:
        SMIntegrityError: when a state is reached at two levels

    """
    targets = {stateId: [] for stateId in states}
    waiting = []
    for transition in transitions:
        origin, target = transition.getInOutID()
        if target == FINAL or target < 0:
            continue
        if origin == INITIAL:
            waiting.append((target, None))
        elif origin < 0:
            waiting.append((target, -origin))
        else:
            targets[origin].append(target)

    levels = {}
    while waiting:
        stateId, level = waiting.pop()
        if stateId not in levels:
            levels[stateId] = level
            waiting += [(target, level) for target in targets[stateId]]
        elif levels[stateId] != level:
            raise SMIntegrityError(ErrorCode.AMBIGUOUS_PARENT, f"state {states[stateId].getLabel()} is reached at two levels{PARENT_ADVICE}", stateId)

    return {stateId: levels.get(stateId) for stateId in states}


def findLoop(parents: Dict[int, Optional[int]]) -> Optional[int]:
    """Look for states that contain each other.

    Args:
        parents (Dict[int, Optional[int]]): container of each state

    Returns:
        Optional[int]: ID of a state that contains itself, or None

    """
    safe = {None}
    for stateId in parents:
        path = {}
        while stateId not in safe:
            if stateId in path:
                return stateId
            path[stateId] = True
            stateId = parents[stateId]
        safe.update(path)
    return None


def findPath(parents: Dict[int, Optional[int]], stateId: int) -> List[int]:
    """List a state and those that contain it.

    Args:
        parents (Dict[int, Optional[int]]): container of each state, without loop
        stateId (int): ID of the state

    Returns:
        List[int]: IDs, from the outermost container to the state itself

    """
    path = []
    while stateId is not None:
        path.append(stateId)
        stateId = parents[stateId]
    path.reverse()
    return path
