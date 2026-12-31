"""
File: transition.py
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

"""One transition and its evaluation (B6, D2)."""

import itertools
from typing import Callable, Optional, Tuple, Union

from .corstate_error import ErrorCode, SMArgumentError, SMIntegrityError, SMJSONIntegrityError
from .lookup import find_functions, is_function_name
from .types import FINAL, INITIAL, MAX_ID, is_id, is_whole, read_number


class Transition:
    """Transition class."""

    _ids = itertools.count()

    def __init__(self, transition_id: Optional[int] = None) -> None:
        """Class constructor. The transition is normal, without ends nor evaluation.

        Args:
            transition_id (int, optional): ID, from 0 to MAX_ID. Defaults to None: the next number, from 0, for the whole program.

        Raises:
            SMArgumentError: when the ID is not a whole number

        """
        if transition_id is not None and not is_whole(transition_id):
            raise SMArgumentError(ErrorCode.INVALID_ARGUMENT, f"the ID of a transition is a whole number, and not {transition_id!r}")

        self._id = next(Transition._ids) if transition_id is None else transition_id
        self._io_id = (None, None)
        self._interrupt = False
        self._evaluation = None
        self._evaluation_name = None

    def get_id(self) -> int:
        """Return Transition ID.

        Returns:
            int: Transition ID

        """
        return self._id

    def init_by_tff(self, tff: dict, module: str) -> None:
        """Initialize a Transition from a JSON file.

        Args:
            tff (dict): transition from file
            module (str): path to the Python file that holds its evaluation, from the current folder

        Raises:
            SMError: when a value is not accepted, or when the evaluation is not found

        """
        self.read_fields(tff)
        self.add_evaluation(find_functions(module, [self._evaluation_name])[self._evaluation_name])

    def read_fields(self, tff: dict, name: Optional[str] = None) -> None:
        """Read the values that a file gives for a transition, but not its evaluation, of which only the name is kept.

        Args:
            tff (dict): transition from file
            name (str, optional): name of the transition in the file. Defaults to None.

        Raises:
            SMIntegrityError: when the ID or an end is not an ID
            SMJSONIntegrityError: when another value is not accepted

        """
        label = "unnamed" if name is None else name
        if not isinstance(tff, dict):
            raise SMJSONIntegrityError(ErrorCode.INVALID_FORMAT, f"transition {label} is not an object")

        transition_id = read_number(tff.get("id"))
        if not is_id(transition_id):
            raise SMIntegrityError(ErrorCode.INVALID_ID, f"the ID of transition {label} is not a whole number from 0 to {MAX_ID}")

        ends = []
        for key, endless in (("id_in", INITIAL), ("id_out", FINAL)):
            end = read_number(tff.get(key))
            if end != "inf" and not (is_whole(end) and is_id(abs(end))):
                raise SMIntegrityError(ErrorCode.INVALID_ID, f'the {key} of transition {label} is neither the ID of a state nor "inf"')
            ends.append(endless if end == "inf" else end)

        interrupt = tff.get("interrupt", False)
        if not isinstance(interrupt, bool):
            raise SMJSONIntegrityError(ErrorCode.INVALID_FORMAT, f"the interrupt of transition {label} is neither true nor false")

        evaluation = tff.get("evaluation")
        if not isinstance(evaluation, str):
            raise SMJSONIntegrityError(ErrorCode.INVALID_FORMAT, f"transition {label} has no evaluation name")
        if not is_function_name(evaluation):
            raise SMJSONIntegrityError(ErrorCode.INVALID_FORMAT, f'"{evaluation}" is not a function name: use ASCII letters, digits and _, and do not start with a digit')

        self._id = transition_id
        self._io_id = tuple(ends)
        self._interrupt = interrupt
        self._evaluation_name = evaluation

    def set_in_out_id(self, ini: Union[int, float], outi: Union[int, float]) -> None:
        """Set the two ends of the transition. They are checked with the machine, not here.

        The opposite of the ID of an encapsulating state means its entry as a start, and its exit as a finish.

        Args:
            ini (Union[int, float]): state it starts at, or INITIAL, which is math.inf
            outi (Union[int, float]): state it goes to, or FINAL, which is -math.inf

        """
        self._io_id = (ini, outi)

    def get_in_out_id(self) -> Tuple[Union[int, float], Union[int, float]]:
        """Return the two ends of the transition.

        Returns:
            Tuple[Union[int, float], Union[int, float]]: state it starts at and state it goes to, both None until they are set

        """
        return self._io_id

    def set_interrupt(self, value: bool) -> None:
        """Set whether the transition interrupts the encapsulating state it starts at, or waits for its inner machine (D2).

        Args:
            value (bool): True for an interrupt

        Raises:
            SMArgumentError: when the value is neither True nor False

        """
        if not isinstance(value, bool):
            raise SMArgumentError(ErrorCode.INVALID_ARGUMENT, f"the interrupt of a transition is True or False, and not {value!r}")

        self._interrupt = value

    def get_interrupt(self) -> bool:
        """Return whether the transition is an interrupt.

        Returns:
            bool: True for an interrupt

        """
        return self._interrupt

    def add_evaluation(self, evaluation: Optional[Callable[[], object]]) -> None:
        """Set the evaluation of the transition. Any truthy result is true (B6).

        Args:
            evaluation (Callable): evaluation, called without argument, or None for none

        Raises:
            SMArgumentError: when the evaluation cannot be called

        """
        if evaluation is not None and not callable(evaluation):
            raise SMArgumentError(ErrorCode.INVALID_ARGUMENT, f"an evaluation must be a function, and not {evaluation!r}")

        self._evaluation = evaluation

    def has_evaluation(self) -> bool:
        """Check whether the transition has an evaluation.

        Returns:
            bool: whether there is one

        """
        return self._evaluation is not None

    def get_evaluation_name(self) -> Optional[str]:
        """Return the name of the evaluation in the file.

        Returns:
            str: name, or None for a transition built by hand

        """
        return self._evaluation_name

    def evaluate(self) -> object:
        """Run the evaluation.

        Returns:
            object: result of the evaluation, of which only the truth counts (B6)

        """
        return self._evaluation()

    def __repr__(self) -> str:
        """Redefined method to print value of the Transition class instance.

        Returns:
            str: printable value of Transition class instance

        """
        return f"Transition id: {self._id}; (in, out): {self._io_id}"
