"""
File: parents.py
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

"""Which state contains which (B11), and how it is worked out when no state says it (File format)."""

from typing import Dict, List, Optional

from .corstate_error import ErrorCode, SMIntegrityError
from .state import State
from .transition import Transition
from .types import FINAL, INITIAL

PARENT_ADVICE = "; no state has a `parent` key, so the machine may not be read as it was drawn: add `parent` keys"


def has_parents(states: List[State]) -> bool:
    """Check whether the parents are given, by one state at least.

    Args:
        states (List[State]): states of the machine

    Returns:
        bool: False when they have to be worked out

    """
    return any(state.get_parent() is not None for state in states)


def infer_parents(states: Dict[int, State], transitions: List[Transition]) -> Dict[int, Optional[int]]:
    """Work out the parents by following the transitions from the start of each level.

    Args:
        states (Dict[int, State]): states by ID
        transitions (List[Transition]): transitions, whose ends are known states

    Returns:
        Dict[int, Optional[int]]: container of each state, None at the top level and for a state that nothing reaches

    Raises:
        SMIntegrityError: when a state is reached at two levels

    """
    targets = {state_id: [] for state_id in states}
    waiting = []
    for transition in transitions:
        origin, target = transition.get_in_out_id()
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
        state_id, level = waiting.pop()
        if state_id not in levels:
            levels[state_id] = level
            waiting += [(target, level) for target in targets[state_id]]
        elif levels[state_id] != level:
            raise SMIntegrityError(ErrorCode.AMBIGUOUS_PARENT, f"state {states[state_id].get_label()} is reached at two levels{PARENT_ADVICE}", state_id)

    return {state_id: levels.get(state_id) for state_id in states}


def find_loop(parents: Dict[int, Optional[int]]) -> Optional[int]:
    """Look for states that contain each other.

    Args:
        parents (Dict[int, Optional[int]]): container of each state

    Returns:
        Optional[int]: ID of a state that contains itself, or None

    """
    safe = {None}
    for state_id in parents:
        path = {}
        while state_id not in safe:
            if state_id in path:
                return state_id
            path[state_id] = True
            state_id = parents[state_id]
        safe.update(path)
    return None


def find_path(parents: Dict[int, Optional[int]], state_id: int) -> List[int]:
    """List a state and those that contain it.

    Args:
        parents (Dict[int, Optional[int]]): container of each state, without loop
        state_id (int): ID of the state

    Returns:
        List[int]: IDs, from the outermost container to the state itself

    """
    path = []
    while state_id is not None:
        path.append(state_id)
        state_id = parents[state_id]
    path.reverse()
    return path
