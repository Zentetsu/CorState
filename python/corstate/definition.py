"""
File: definition.py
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

"""The states and the transitions of a machine, in the order they were added (B4), whether they make a valid machine or not."""

from typing import Iterable, List

from .corstate_error import ErrorCode, SMAddingStateError, SMAddingTransitionError
from .state import State
from .transition import Transition


class Definition:
    """What a machine is made of. How it runs is in Engine."""

    def __init__(self, states: Iterable[State] = (), transitions: Iterable[Transition] = ()) -> None:
        """Class constructor.

        Args:
            states (Iterable[State], optional): states, all different. Defaults to ().
            transitions (Iterable[Transition], optional): transitions, all different. Defaults to ().

        """
        self._states = list(states)
        self._transitions = list(transitions)

    def is_empty(self) -> bool:
        """Check whether nothing was added.

        Returns:
            bool: whether there is neither a state nor a transition

        """
        return not self._states and not self._transitions

    def get_states(self) -> List[State]:
        """Return the states. Two of them can still have the same ID.

        Returns:
            List[State]: states, in the order they were added

        """
        return self._states

    def get_transitions(self) -> List[Transition]:
        """Return the transitions. Two of them can still have the same ID.

        Returns:
            List[Transition]: transitions, in the order they were added

        """
        return self._transitions

    def add_state(self, state: State) -> None:
        """Add a state at the end.

        Args:
            state (State): state

        Raises:
            SMAddingStateError: when this same state is already there

        """
        if any(known is state for known in self._states):
            raise SMAddingStateError(ErrorCode.ALREADY_ADDED, f"state {state.get_label()} is already in the machine", state.get_id())

        self._states.append(state)

    def add_transition(self, transition: Transition) -> None:
        """Add a transition at the end.

        Args:
            transition (Transition): transition

        Raises:
            SMAddingTransitionError: when this same transition is already there

        """
        if any(known is transition for known in self._transitions):
            raise SMAddingTransitionError(ErrorCode.ALREADY_ADDED, f"transition {transition.get_id()} is already in the machine")

        self._transitions.append(transition)

    def remove_state(self, state_id: int) -> None:
        """Remove the first state that has an ID.

        Args:
            state_id (int): ID of the state

        Raises:
            KeyError: when there is none

        """
        self._remove(self._states, state_id)

    def remove_transition(self, transition_id: int) -> None:
        """Remove the first transition that has an ID.

        Args:
            transition_id (int): ID of the transition

        Raises:
            KeyError: when there is none

        """
        self._remove(self._transitions, transition_id)

    def _remove(self, items: list, item_id: int) -> None:
        """Remove the first item that has an ID.

        Args:
            items (list): states or transitions
            item_id (int): ID

        Raises:
            KeyError: when there is none

        """
        for index, item in enumerate(items):
            if item.get_id() == item_id:
                del items[index]
                return

        raise KeyError(item_id)
