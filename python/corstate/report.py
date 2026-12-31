"""
File: report.py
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

"""The last error of a machine, and its events, given to its trace and to the report handler of the program (D1, B13, B17, T3)."""

from typing import Callable, Optional

from .corstate_error import ErrorCode, ErrorDetail, SMArgumentError
from .trace import Trace
from .types import Event, EventType


class Report:
    """What a machine tells about itself."""

    def __init__(self, machine: object) -> None:
        """Class constructor.

        Args:
            machine (object): machine, given to the handler with each event

        """
        self._machine = machine
        self._handler = None
        self._trace = None
        self._error = ErrorDetail()

    def set_handler(self, handler: Optional[Callable[[object, Event], object]]) -> None:
        """Set the function that receives the events.

        Args:
            handler (Callable): function, or None for none

        Raises:
            SMArgumentError: when the handler cannot be called

        """
        if handler is not None and not callable(handler):
            raise SMArgumentError(ErrorCode.INVALID_ARGUMENT, f"a report handler must be a function, and not {handler!r}")

        self._handler = handler

    def send(self, event_type: EventType, transition_id: Optional[int] = None, state_id: Optional[int] = None) -> None:
        """Give an event to the trace, then to the handler, if there are.

        Args:
            event_type (EventType): what happens
            transition_id (int, optional): transition concerned. Defaults to None.
            state_id (int, optional): state concerned. Defaults to None.

        """
        if self._trace is not None:
            if event_type is EventType.TRANSITION:
                self._trace.add_event("transition", transition_id)
            elif event_type is EventType.STATE_ENTERED:
                self._trace.add_event("enter", state_id)
            elif event_type is EventType.INNER_FINISHED:
                self._trace.add_event("inner", state_id)
            elif event_type is EventType.END:
                self._trace.add_event("end", True)
            else:
                self._trace.add_event("error", self._error)

        if self._handler is not None:
            self._handler(self._machine, Event(event_type, transition_id, state_id))

    def set_trace(self, trace: Optional[Trace]) -> None:
        """Set where the steps are recorded.

        Args:
            trace (Trace): trace, or None for none

        """
        self._trace = trace

    def get_trace(self) -> Optional[Trace]:
        """Return the trace.

        Returns:
            Trace: trace, or None

        """
        return self._trace

    def open_step(self, is_start: bool) -> None:
        """Tell the trace that a step begins.

        Args:
            is_start (bool): whether it is the first one of a run

        """
        if self._trace is not None:
            self._trace.open_step(is_start)

    def close_step(self) -> None:
        """Tell the trace that the step is complete."""
        if self._trace is not None:
            self._trace.close_step()

    def set_exception(self, error: ErrorDetail) -> None:
        """Set the error of an exception that leaves a step (B22). The trace records it; the handler does not get it.

        Args:
            error (ErrorDetail): detail

        """
        self.set_error(error)
        if self._trace is not None:
            self._trace.add_event("error", error)

    def set_error(self, error: ErrorDetail) -> None:
        """Set the last error.

        Args:
            error (ErrorDetail): detail

        """
        self._error = error

    def clear_error(self) -> None:
        """Forget the last error."""
        self._error = ErrorDetail()

    def get_error(self) -> ErrorDetail:
        """Return the last error.

        Returns:
            ErrorDetail: detail, whose code is ErrorCode.OK when there is none

        """
        return self._error
