"""
File: State.py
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

"""One state and its action (B3)."""

import itertools
from typing import Callable, Optional

from .CorStateError import ErrorCode, SMArgumentError, SMIntegrityError, SMJSONIntegrityError
from .Lookup import findFunctions, isFunctionName
from .Types import MAX_ID, isID, isWhole, readNumber


class State:
    """State class."""

    __ids = itertools.count()

    def __init__(self, stateId: Optional[int] = None) -> None:
        """Class constructor. The state has no action, is at the top level and does not encapsulate.

        Args:
            stateId (int, optional): ID of the state, from 0 to MAX_ID. Defaults to None: the next number, from 0, for the whole program.

        Raises:
            SMArgumentError: when the ID is not a whole number

        """
        if stateId is not None and not isWhole(stateId):
            raise SMArgumentError(ErrorCode.INVALID_ARGUMENT, f"the ID of a state is a whole number, and not {stateId!r}")

        self.__id = next(State.__ids) if stateId is None else stateId
        self.__name = None
        self.__action = None
        self.__actionName = None
        self.__encapsulation = False
        self.__parentId = None

    def getID(self) -> int:
        """Return the State ID.

        Returns:
            int: State ID

        """
        return self.__id

    def initBySFF(self, sff: dict, module: str) -> None:
        """Initialize a State from a JSON file.

        Args:
            sff (dict): state from file
            module (str): path to the Python file that holds its action, from the current folder

        Raises:
            SMError: when a value is not accepted, or when the action is not found

        """
        self.readFields(sff)
        self.addAction(findFunctions(module, [self.__actionName])[self.__actionName])

    def readFields(self, sff: dict, name: Optional[str] = None) -> None:
        """Read the values that a file gives for a state, but not its action, of which only the name is kept.

        Args:
            sff (dict): state from file
            name (str, optional): name of the state in the file. Defaults to None.

        Raises:
            SMIntegrityError: when the ID or the parent is not an ID
            SMJSONIntegrityError: when another value is not accepted

        """
        label = "unnamed" if name is None else name
        if not isinstance(sff, dict):
            raise SMJSONIntegrityError(ErrorCode.INVALID_FORMAT, f"state {label} is not an object")

        stateId = readNumber(sff.get("id"))
        if not isID(stateId):
            raise SMIntegrityError(ErrorCode.INVALID_ID, f"the ID of state {label} is not a whole number from 0 to {MAX_ID}")

        parentId = readNumber(sff.get("parent"))
        if "parent" in sff and not isID(parentId):
            raise SMIntegrityError(ErrorCode.INVALID_PARENT, f"the parent of state {stateId} ({label}) is not the ID of a state", stateId)

        encapsulation = sff.get("encapsulation", False)
        if not isinstance(encapsulation, bool):
            raise SMJSONIntegrityError(ErrorCode.INVALID_FORMAT, f"the encapsulation of state {stateId} ({label}) is neither true nor false", stateId)

        action = sff.get("action")
        if not isinstance(action, str):
            raise SMJSONIntegrityError(ErrorCode.INVALID_FORMAT, f"state {stateId} ({label}) has no action name", stateId)
        if not isFunctionName(action):
            raise SMJSONIntegrityError(ErrorCode.INVALID_FORMAT, f'"{action}" is not a function name: use ASCII letters, digits and _, and do not start with a digit', stateId)

        self.__id = stateId
        self.__name = name
        self.__actionName = action
        self.__encapsulation = encapsulation
        self.__parentId = parentId

    def setName(self, name: Optional[str]) -> None:
        """Set the name of the state, used by the error messages (D1).

        Args:
            name (str): name, or None for none

        """
        self.__name = name

    def getName(self) -> Optional[str]:
        """Return the name of the state.

        Returns:
            str: name, or None

        """
        return self.__name

    def getLabel(self) -> str:
        """Return what the messages call the state.

        Returns:
            str: ID, and name in parentheses

        """
        return f"{self.__id} ({'unnamed' if self.__name is None else self.__name})"

    def addAction(self, action: Optional[Callable[[], object]]) -> None:
        """Set the action of the state, run each time the state is entered (B3).

        Args:
            action (Callable): action, called without argument, or None for none

        Raises:
            SMArgumentError: when the action cannot be called

        """
        if action is not None and not callable(action):
            raise SMArgumentError(ErrorCode.INVALID_ARGUMENT, f"an action must be a function, and not {action!r}")

        self.__action = action

    def hasAction(self) -> bool:
        """Check whether the state has an action.

        Returns:
            bool: whether there is one

        """
        return self.__action is not None

    def getActionName(self) -> Optional[str]:
        """Return the name of the action in the file.

        Returns:
            str: name, or None for a state built by hand

        """
        return self.__actionName

    def run(self) -> None:
        """Run the action defined for this state."""
        self.__action()

    def setEncapsulation(self, value: bool) -> None:
        """Set whether the state contains an inner machine.

        Args:
            value (bool): True for an encapsulating state

        Raises:
            SMArgumentError: when the value is neither True nor False

        """
        if not isinstance(value, bool):
            raise SMArgumentError(ErrorCode.INVALID_ARGUMENT, f"the encapsulation of a state is True or False, and not {value!r}")

        self.__encapsulation = value

    def getEncapsulation(self) -> bool:
        """Return whether the state contains an inner machine.

        Returns:
            bool: True for an encapsulating state

        """
        return self.__encapsulation

    def setParent(self, parentId: Optional[int]) -> None:
        """Set the state that directly contains this one (B11).

        When no state of a machine has a parent, the parents are worked out from the transitions, as for a file without parent keys.

        Args:
            parentId (int): ID of the containing state, or None at the top level

        Raises:
            SMArgumentError: when the ID is not a whole number

        """
        if parentId is not None and not isWhole(parentId):
            raise SMArgumentError(ErrorCode.INVALID_ARGUMENT, f"the parent of a state is the ID of a state, and not {parentId!r}")

        self.__parentId = parentId

    def getParent(self) -> Optional[int]:
        """Return the parent that was given to this state. One that is worked out from the transitions is not told here.

        Returns:
            int: ID of the containing state, or None

        """
        return self.__parentId

    def __repr__(self) -> str:
        """Redefined method to print value of the State class instance.

        Returns:
            str: printable value of State class instance

        """
        return f"State id: {self.__id}"
