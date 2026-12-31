"""
File: state.py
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

"""One state and its action (B3)."""

import itertools
from typing import Callable, Optional

from .corstate_error import ErrorCode, SMArgumentError, SMIntegrityError, SMJSONIntegrityError
from .lookup import find_functions, is_function_name
from .types import MAX_ID, is_id, is_whole, read_number


class State:
    """State class."""

    _ids = itertools.count()

    def __init__(self, state_id: Optional[int] = None) -> None:
        """Class constructor. The state has no action, is at the top level and does not encapsulate.

        Args:
            state_id (int, optional): ID of the state, from 0 to MAX_ID. Defaults to None: the next number, from 0, for the whole program.

        Raises:
            SMArgumentError: when the ID is not a whole number

        """
        if state_id is not None and not is_whole(state_id):
            raise SMArgumentError(ErrorCode.INVALID_ARGUMENT, f"the ID of a state is a whole number, and not {state_id!r}")

        self._id = next(State._ids) if state_id is None else state_id
        self._name = None
        self._action = None
        self._action_name = None
        self._encapsulation = False
        self._parent_id = None

    def get_id(self) -> int:
        """Return the State ID.

        Returns:
            int: State ID

        """
        return self._id

    def init_by_sff(self, sff: dict, module: str) -> None:
        """Initialize a State from a JSON file.

        Args:
            sff (dict): state from file
            module (str): path to the Python file that holds its action, from the current folder

        Raises:
            SMError: when a value is not accepted, or when the action is not found

        """
        self.read_fields(sff)
        self.add_action(find_functions(module, [self._action_name])[self._action_name])

    def read_fields(self, sff: dict, name: Optional[str] = None) -> None:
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

        state_id = read_number(sff.get("id"))
        if not is_id(state_id):
            raise SMIntegrityError(ErrorCode.INVALID_ID, f"the ID of state {label} is not a whole number from 0 to {MAX_ID}")

        parent_id = read_number(sff.get("parent"))
        if "parent" in sff and not is_id(parent_id):
            raise SMIntegrityError(ErrorCode.INVALID_PARENT, f"the parent of state {state_id} ({label}) is not the ID of a state", state_id)

        encapsulation = sff.get("encapsulation", False)
        if not isinstance(encapsulation, bool):
            raise SMJSONIntegrityError(ErrorCode.INVALID_FORMAT, f"the encapsulation of state {state_id} ({label}) is neither true nor false", state_id)

        action = sff.get("action")
        if not isinstance(action, str):
            raise SMJSONIntegrityError(ErrorCode.INVALID_FORMAT, f"state {state_id} ({label}) has no action name", state_id)
        if not is_function_name(action):
            raise SMJSONIntegrityError(ErrorCode.INVALID_FORMAT, f'"{action}" is not a function name: use ASCII letters, digits and _, and do not start with a digit', state_id)

        self._id = state_id
        self._name = name
        self._action_name = action
        self._encapsulation = encapsulation
        self._parent_id = parent_id

    def set_name(self, name: Optional[str]) -> None:
        """Set the name of the state, used by the error messages (D1).

        Args:
            name (str): name, or None for none

        """
        self._name = name

    def get_name(self) -> Optional[str]:
        """Return the name of the state.

        Returns:
            str: name, or None

        """
        return self._name

    def get_label(self) -> str:
        """Return what the messages call the state.

        Returns:
            str: ID, and name in parentheses

        """
        return f"{self._id} ({'unnamed' if self._name is None else self._name})"

    def add_action(self, action: Optional[Callable[[], object]]) -> None:
        """Set the action of the state, run each time the state is entered (B3).

        Args:
            action (Callable): action, called without argument, or None for none

        Raises:
            SMArgumentError: when the action cannot be called

        """
        if action is not None and not callable(action):
            raise SMArgumentError(ErrorCode.INVALID_ARGUMENT, f"an action must be a function, and not {action!r}")

        self._action = action

    def has_action(self) -> bool:
        """Check whether the state has an action.

        Returns:
            bool: whether there is one

        """
        return self._action is not None

    def get_action_name(self) -> Optional[str]:
        """Return the name of the action in the file.

        Returns:
            str: name, or None for a state built by hand

        """
        return self._action_name

    def run(self) -> None:
        """Run the action defined for this state."""
        self._action()

    def set_encapsulation(self, value: bool) -> None:
        """Set whether the state contains an inner machine.

        Args:
            value (bool): True for an encapsulating state

        Raises:
            SMArgumentError: when the value is neither True nor False

        """
        if not isinstance(value, bool):
            raise SMArgumentError(ErrorCode.INVALID_ARGUMENT, f"the encapsulation of a state is True or False, and not {value!r}")

        self._encapsulation = value

    def get_encapsulation(self) -> bool:
        """Return whether the state contains an inner machine.

        Returns:
            bool: True for an encapsulating state

        """
        return self._encapsulation

    def set_parent(self, parent_id: Optional[int]) -> None:
        """Set the state that directly contains this one (B11).

        When no state of a machine has a parent, the parents are worked out from the transitions, as for a file without parent keys.

        Args:
            parent_id (int): ID of the containing state, or None at the top level

        Raises:
            SMArgumentError: when the ID is not a whole number

        """
        if parent_id is not None and not is_whole(parent_id):
            raise SMArgumentError(ErrorCode.INVALID_ARGUMENT, f"the parent of a state is the ID of a state, and not {parent_id!r}")

        self._parent_id = parent_id

    def get_parent(self) -> Optional[int]:
        """Return the parent that was given to this state. One that is worked out from the transitions is not told here.

        Returns:
            int: ID of the containing state, or None

        """
        return self._parent_id

    def __repr__(self) -> str:
        """Redefined method to print value of the State class instance.

        Returns:
            str: printable value of State class instance

        """
        return f"State id: {self._id}"
