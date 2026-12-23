"""
File: Report.py
Created Date: Tuesday, December 22nd 2026, 9:04:11 pm
Author: Zentetsu

----

Last Modified: Wed Dec 23 2026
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

"""The last error of a machine, and its events, given to its trace and to the report handler of the program (D1, B13, B17, T3)."""

from typing import Callable, Optional

from .CorStateError import ErrorCode, ErrorDetail, SMArgumentError
from .Trace import Trace
from .Types import Event, EventType


class Report:
    """What a machine tells about itself."""

    def __init__(self, machine: object) -> None:
        """Class constructor.

        Args:
            machine (object): machine, given to the handler with each event

        """
        self.__machine = machine
        self.__handler = None
        self.__trace = None
        self.__error = ErrorDetail()

    def setHandler(self, handler: Optional[Callable[[object, Event], object]]) -> None:
        """Set the function that receives the events.

        Args:
            handler (Callable): function, or None for none

        Raises:
            SMArgumentError: when the handler cannot be called

        """
        if handler is not None and not callable(handler):
            raise SMArgumentError(ErrorCode.INVALID_ARGUMENT, f"a report handler must be a function, and not {handler!r}")

        self.__handler = handler

    def send(self, eventType: EventType, transitionId: Optional[int] = None, stateId: Optional[int] = None) -> None:
        """Give an event to the trace, then to the handler, if there are.

        Args:
            eventType (EventType): what happens
            transitionId (int, optional): transition concerned. Defaults to None.
            stateId (int, optional): state concerned. Defaults to None.

        """
        if self.__trace is not None:
            if eventType is EventType.TRANSITION:
                self.__trace.addEvent("transition", transitionId)
            elif eventType is EventType.STATE_ENTERED:
                self.__trace.addEvent("enter", stateId)
            elif eventType is EventType.INNER_FINISHED:
                self.__trace.addEvent("inner", stateId)
            elif eventType is EventType.END:
                self.__trace.addEvent("end", True)
            else:
                self.__trace.addEvent("error", self.__error)

        if self.__handler is not None:
            self.__handler(self.__machine, Event(eventType, transitionId, stateId))

    def setTrace(self, trace: Optional[Trace]) -> None:
        """Set where the steps are recorded.

        Args:
            trace (Trace): trace, or None for none

        """
        self.__trace = trace

    def getTrace(self) -> Optional[Trace]:
        """Return the trace.

        Returns:
            Trace: trace, or None

        """
        return self.__trace

    def openStep(self, isStart: bool) -> None:
        """Tell the trace that a step begins.

        Args:
            isStart (bool): whether it is the first one of a run

        """
        if self.__trace is not None:
            self.__trace.openStep(isStart)

    def closeStep(self) -> None:
        """Tell the trace that the step is complete."""
        if self.__trace is not None:
            self.__trace.closeStep()

    def setException(self, error: ErrorDetail) -> None:
        """Set the error of an exception that leaves a step (B22). The trace records it; the handler does not get it.

        Args:
            error (ErrorDetail): detail

        """
        self.setError(error)
        if self.__trace is not None:
            self.__trace.addEvent("error", error)

    def setError(self, error: ErrorDetail) -> None:
        """Set the last error.

        Args:
            error (ErrorDetail): detail

        """
        self.__error = error

    def clearError(self) -> None:
        """Forget the last error."""
        self.__error = ErrorDetail()

    def getError(self) -> ErrorDetail:
        """Return the last error.

        Returns:
            ErrorDetail: detail, whose code is ErrorCode.OK when there is none

        """
        return self.__error
