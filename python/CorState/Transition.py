"""
File: Transition.py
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

"""One transition and its evaluation (B6, D2)."""

import itertools
from typing import Callable, Optional, Tuple, Union

from .CorStateError import ErrorCode, SMArgumentError, SMIntegrityError, SMJSONIntegrityError
from .Lookup import findFunctions, isFunctionName
from .Types import FINAL, INITIAL, MAX_ID, isID, isWhole, readNumber


class Transition:
    """Transition class."""

    __ids = itertools.count()

    def __init__(self, transitionId: Optional[int] = None) -> None:
        """Class constructor. The transition is normal, without ends nor evaluation.

        Args:
            transitionId (int, optional): ID, from 0 to MAX_ID. Defaults to None: the next number, from 0, for the whole program.

        Raises:
            SMArgumentError: when the ID is not a whole number

        """
        if transitionId is not None and not isWhole(transitionId):
            raise SMArgumentError(ErrorCode.INVALID_ARGUMENT, f"the ID of a transition is a whole number, and not {transitionId!r}")

        self.__id = next(Transition.__ids) if transitionId is None else transitionId
        self.__ioID = (None, None)
        self.__interrupt = False
        self.__evaluation = None
        self.__evaluationName = None

    def getID(self) -> int:
        """Return Transition ID.

        Returns:
            int: Transition ID

        """
        return self.__id

    def initByTFF(self, tff: dict, module: str) -> None:
        """Initialize a Transition from a JSON file.

        Args:
            tff (dict): transition from file
            module (str): path to the Python file that holds its evaluation, from the current folder

        Raises:
            SMError: when a value is not accepted, or when the evaluation is not found

        """
        self.readFields(tff)
        self.addEvaluation(findFunctions(module, [self.__evaluationName])[self.__evaluationName])

    def readFields(self, tff: dict, name: Optional[str] = None) -> None:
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

        transitionId = readNumber(tff.get("id"))
        if not isID(transitionId):
            raise SMIntegrityError(ErrorCode.INVALID_ID, f"the ID of transition {label} is not a whole number from 0 to {MAX_ID}")

        ends = []
        for key, endless in (("id_in", INITIAL), ("id_out", FINAL)):
            end = readNumber(tff.get(key))
            if end != "inf" and not (isWhole(end) and isID(abs(end))):
                raise SMIntegrityError(ErrorCode.INVALID_ID, f'the {key} of transition {label} is neither the ID of a state nor "inf"')
            ends.append(endless if end == "inf" else end)

        interrupt = tff.get("interrupt", False)
        if not isinstance(interrupt, bool):
            raise SMJSONIntegrityError(ErrorCode.INVALID_FORMAT, f"the interrupt of transition {label} is neither true nor false")

        evaluation = tff.get("evaluation")
        if not isinstance(evaluation, str):
            raise SMJSONIntegrityError(ErrorCode.INVALID_FORMAT, f"transition {label} has no evaluation name")
        if not isFunctionName(evaluation):
            raise SMJSONIntegrityError(ErrorCode.INVALID_FORMAT, f'"{evaluation}" is not a function name: use ASCII letters, digits and _, and do not start with a digit')

        self.__id = transitionId
        self.__ioID = tuple(ends)
        self.__interrupt = interrupt
        self.__evaluationName = evaluation

    def setInOutID(self, ini: Union[int, float], outi: Union[int, float]) -> None:
        """Set the two ends of the transition. They are checked with the machine, not here.

        The opposite of the ID of an encapsulating state means its entry as a start, and its exit as a finish.

        Args:
            ini (Union[int, float]): state it starts at, or INITIAL, which is math.inf
            outi (Union[int, float]): state it goes to, or FINAL, which is -math.inf

        """
        self.__ioID = (ini, outi)

    def getInOutID(self) -> Tuple[Union[int, float], Union[int, float]]:
        """Return the two ends of the transition.

        Returns:
            Tuple[Union[int, float], Union[int, float]]: state it starts at and state it goes to, both None until they are set

        """
        return self.__ioID

    def setInterrupt(self, value: bool) -> None:
        """Set whether the transition interrupts the encapsulating state it starts at, or waits for its inner machine (D2).

        Args:
            value (bool): True for an interrupt

        Raises:
            SMArgumentError: when the value is neither True nor False

        """
        if not isinstance(value, bool):
            raise SMArgumentError(ErrorCode.INVALID_ARGUMENT, f"the interrupt of a transition is True or False, and not {value!r}")

        self.__interrupt = value

    def getInterrupt(self) -> bool:
        """Return whether the transition is an interrupt.

        Returns:
            bool: True for an interrupt

        """
        return self.__interrupt

    def addEvaluation(self, evaluation: Optional[Callable[[], object]]) -> None:
        """Set the evaluation of the transition. Any truthy result is true (B6).

        Args:
            evaluation (Callable): evaluation, called without argument, or None for none

        Raises:
            SMArgumentError: when the evaluation cannot be called

        """
        if evaluation is not None and not callable(evaluation):
            raise SMArgumentError(ErrorCode.INVALID_ARGUMENT, f"an evaluation must be a function, and not {evaluation!r}")

        self.__evaluation = evaluation

    def hasEvaluation(self) -> bool:
        """Check whether the transition has an evaluation.

        Returns:
            bool: whether there is one

        """
        return self.__evaluation is not None

    def getEvaluationName(self) -> Optional[str]:
        """Return the name of the evaluation in the file.

        Returns:
            str: name, or None for a transition built by hand

        """
        return self.__evaluationName

    def evaluate(self) -> object:
        """Run the evaluation.

        Returns:
            object: result of the evaluation, of which only the truth counts (B6)

        """
        return self.__evaluation()

    def __repr__(self) -> str:
        """Redefined method to print value of the Transition class instance.

        Returns:
            str: printable value of Transition class instance

        """
        return f"Transition id: {self.__id}; (in, out): {self.__ioID}"
