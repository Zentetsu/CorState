"""
File: corstate_error.py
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

"""The errors: their codes, shared with the C version, and the exceptions that carry them.

A refusal to load or to check a machine is an exception, and so are a blocked machine in start() and a wrong use of the
package. All of them are SMError, with the same three values as the error detail of a machine: code, state_id and message.
"""

from dataclasses import dataclass
from enum import IntEnum
from typing import Optional


class ErrorCode(IntEnum):
    """What went wrong. The numbers are those of error.h in the C version, without the prefix CS_ERR_.

    0x1.. is the use of the package, 0x2.. the file, 0x3.. the definition of the machine, 0x4.. its running. The two numbers that end
    with F0 exist only in Python. NO_MEMORY (0x102) and NOT_CHECKED (0x103) of the C version have no use here.
    """

    OK = 0x0
    INVALID_ARGUMENT = 0x101
    NOT_EMPTY = 0x104
    NESTED_CALL = 0x105
    ALREADY_ADDED = 0x106
    NO_TRACE = 0x107
    FILE_NOT_READ = 0x200
    INVALID_JSON = 0x201
    INVALID_FORMAT = 0x202
    MISSING_FUNCTION = 0x203
    FILE_NOT_WRITTEN = 0x204
    MODULE_NOT_IMPORTED = 0x2F0
    INVALID_ID = 0x300
    DUPLICATE_STATE = 0x301
    DUPLICATE_TRANSITION = 0x302
    UNKNOWN_STATE = 0x303
    INITIAL_TRANSITION = 0x304
    FINAL_TRANSITION = 0x305
    ENCAPSULATION_ZERO = 0x306
    INVALID_INTERRUPT = 0x307
    NOT_ENCAPSULATING = 0x308
    INVALID_EXIT = 0x309
    INVALID_PARENT = 0x30A
    PARENT_LOOP = 0x30B
    AMBIGUOUS_PARENT = 0x30C
    BLOCKED = 0x400
    EXCEPTION = 0x4F0


@dataclass(frozen=True)
class ErrorDetail:
    """The last error of a machine (D1, B13, B14).

    code is ErrorCode.OK and message is empty when there is none. state_id is the state that the error is about: the blocked one with
    BLOCKED, the one that was active with EXCEPTION. It is None when there is none, as for a false initial transition.
    """

    code: ErrorCode = ErrorCode.OK
    state_id: Optional[int] = None
    message: str = ""


class SMError(Exception):
    """Base of every exception of the package."""

    def __init__(self, code: ErrorCode, message: str, state_id: Optional[int] = None) -> None:
        """Class constructor.

        Args:
            code (ErrorCode): what went wrong
            message (str): sentence for the user
            state_id (int, optional): state that the error is about. Defaults to None.

        """
        super().__init__(message)
        self.code = code
        self.message = message
        self.state_id = state_id

    def get_detail(self) -> ErrorDetail:
        """Return the same values as the error detail of a machine.

        Returns:
            ErrorDetail: code, state and message

        """
        return ErrorDetail(self.code, self.state_id, self.message)


class SMArgumentError(SMError, TypeError):
    """A value of the wrong type is given to the package."""


class SMAddingStateError(SMError):
    """What is added to a machine is not a state, or is already in it."""


class SMAddingTransitionError(SMError):
    """What is added to a machine is not a transition, or is already in it."""


class SMNotEmptyError(SMError):
    """A file is loaded into a machine that already has states or transitions."""


class SMNestedCallError(SMError):
    """A machine is run or changed from inside one of its own steps (B21)."""


class SMFileError(SMError, OSError):
    """The file of a machine, or the Python file that it names, cannot be read, or a trace cannot be written."""


class SMTraceError(SMError):
    """A trace is saved, but none is turned on."""


class SMJSONIntegrityError(SMError):
    """The file is not strict JSON, or not a CorState machine (File format)."""


class SMExtensionName(SMError):
    """The `path` of a machine is not a Python file."""


class SMRelativePathFile(SMError):
    """The `path` of a machine leaves the current folder, which the command that writes in it refuses."""


class SMModuleError(SMError):
    """The Python file of a machine cannot be imported. The exception that it raised is the cause of this one."""


class SMIntegrityError(SMError):
    """The definition of a machine breaks a rule (B13, B14, D3)."""


class SMMissingFunctionError(SMIntegrityError):
    """Actions or evaluations do not exist. The message names them all (B13)."""


class SMBlockedError(SMError):
    """No transition is possible (D1). Raised by start() only: step() returns Status.ERROR."""
