"""
File: Types.py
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

"""The values that a program and a machine exchange: IDs, status and reports."""

from dataclasses import dataclass
from enum import Enum
from math import inf
from typing import Optional

INITIAL = inf
FINAL = -inf
MAX_ID = 2147483646


class Status(Enum):
    """What a step gives back (B2)."""

    RUNNING = 0
    FINISHED = 1
    ERROR = 2


class EventType(Enum):
    """What a machine reports while it runs (B17).

    TRANSITION: transitionId is taken, from the state stateId (None for the initial one).
    STATE_ENTERED: stateId is entered, its action runs next unless a stop is requested.
    INNER_FINISHED: the inner machine of stateId reached its exit.
    END: the machine is finished, by a final transition or by a stop request.
    ERROR: the machine is blocked in stateId; getError gives the detail.
    """

    TRANSITION = 0
    STATE_ENTERED = 1
    INNER_FINISHED = 2
    END = 3
    ERROR = 4


@dataclass(frozen=True)
class Event:
    """One report. An ID that has no meaning for the type is None."""

    type: EventType
    transitionId: Optional[int] = None
    stateId: Optional[int] = None


def isWhole(value: object) -> bool:
    """Check whether a value is a whole number. True and False are not, although Python counts them as numbers.

    Args:
        value (object): value

    Returns:
        bool: whether it is an int, and not a bool

    """
    return isinstance(value, int) and not isinstance(value, bool)


def isID(value: object) -> bool:
    """Check whether a value can be the ID of a state or of a transition (B14).

    Args:
        value (object): value

    Returns:
        bool: whether it is a whole number from 0 to MAX_ID

    """
    return isWhole(value) and 0 <= value <= MAX_ID


def readNumber(value: object) -> object:
    """Read a number of a file, where only the value counts: 1.0 is 1.

    Args:
        value (object): value, as the JSON parser gives it

    Returns:
        object: the whole number for a float that is one, or the value unchanged

    """
    return int(value) if isinstance(value, float) and value.is_integer() else value
