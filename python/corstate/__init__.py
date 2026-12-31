"""
File: __init__.py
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

"""CorState, a lightweight and versatile State Machine library. See docs/BEHAVIOR.md for what a machine does."""

from .corstate_error import ErrorCode, ErrorDetail, SMError
from .state import State
from .state_machine import StateMachine
from .transition import Transition
from .types import FINAL, INITIAL, MAX_ID, Event, EventType, Status

__version__ = "2.0.0"

__all__ = [
    "FINAL",
    "INITIAL",
    "MAX_ID",
    "ErrorCode",
    "ErrorDetail",
    "Event",
    "EventType",
    "SMError",
    "State",
    "StateMachine",
    "Status",
    "Transition",
]
