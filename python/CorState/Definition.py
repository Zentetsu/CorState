"""
File: Definition.py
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

"""The states and the transitions of a machine, in the order they were added (B4), whether they make a valid machine or not."""

from typing import Iterable, List

from .CorStateError import ErrorCode, SMAddingStateError, SMAddingTransitionError
from .State import State
from .Transition import Transition


class Definition:
    """What a machine is made of. How it runs is in Engine."""

    def __init__(self, states: Iterable[State] = (), transitions: Iterable[Transition] = ()) -> None:
        """Class constructor.

        Args:
            states (Iterable[State], optional): states, all different. Defaults to ().
            transitions (Iterable[Transition], optional): transitions, all different. Defaults to ().

        """
        self.__states = list(states)
        self.__transitions = list(transitions)

    def isEmpty(self) -> bool:
        """Check whether nothing was added.

        Returns:
            bool: whether there is neither a state nor a transition

        """
        return not self.__states and not self.__transitions

    def getStates(self) -> List[State]:
        """Return the states. Two of them can still have the same ID.

        Returns:
            List[State]: states, in the order they were added

        """
        return self.__states

    def getTransitions(self) -> List[Transition]:
        """Return the transitions. Two of them can still have the same ID.

        Returns:
            List[Transition]: transitions, in the order they were added

        """
        return self.__transitions

    def addState(self, state: State) -> None:
        """Add a state at the end.

        Args:
            state (State): state

        Raises:
            SMAddingStateError: when this same state is already there

        """
        if any(known is state for known in self.__states):
            raise SMAddingStateError(ErrorCode.ALREADY_ADDED, f"state {state.getLabel()} is already in the machine", state.getID())

        self.__states.append(state)

    def addTransition(self, transition: Transition) -> None:
        """Add a transition at the end.

        Args:
            transition (Transition): transition

        Raises:
            SMAddingTransitionError: when this same transition is already there

        """
        if any(known is transition for known in self.__transitions):
            raise SMAddingTransitionError(ErrorCode.ALREADY_ADDED, f"transition {transition.getID()} is already in the machine")

        self.__transitions.append(transition)

    def removeState(self, stateId: int) -> None:
        """Remove the first state that has an ID.

        Args:
            stateId (int): ID of the state

        Raises:
            KeyError: when there is none

        """
        self.__remove(self.__states, stateId)

    def removeTransition(self, transitionId: int) -> None:
        """Remove the first transition that has an ID.

        Args:
            transitionId (int): ID of the transition

        Raises:
            KeyError: when there is none

        """
        self.__remove(self.__transitions, transitionId)

    def __remove(self, items: list, itemId: int) -> None:
        """Remove the first item that has an ID.

        Args:
            items (list): states or transitions
            itemId (int): ID

        Raises:
            KeyError: when there is none

        """
        for index, item in enumerate(items):
            if item.getID() == itemId:
                del items[index]
                return

        raise KeyError(itemId)
