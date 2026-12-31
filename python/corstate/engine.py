"""
File: engine.py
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

"""The step, on which start is built (B1 to B12, B15, B16, B22, D1, D2)."""

from enum import Enum
from typing import Optional

from .corstate_error import ErrorCode, ErrorDetail
from .integrity import Structure
from .report import Report
from .transition import Transition
from .types import FINAL, INITIAL, EventType, Status


class Situation(Enum):
    """Where the innermost active state is, when it is encapsulating ("Exact order of a step")."""

    NONE = 0
    ENTERED = 1
    DONE = 2


class Engine:
    """One run of a machine: the active states and what they became.

    An encapsulating state that has an active state inside it is running. So only the innermost active state needs a Situation: just
    entered, done, or none when it does not encapsulate.
    """

    def __init__(self, report: Report) -> None:
        """Class constructor.

        Args:
            report (Report): receives the events and the errors of the steps

        """
        self._report = report
        self._structure = None
        self._states_stack = []
        self._situation = Situation.NONE
        self._status = Status.RUNNING
        self._is_stepping = False
        self._is_stop_requested = False

    def set_structure(self, structure: Structure) -> None:
        """Set the tables of the machine, and go back before the initial transition.

        Args:
            structure (Structure): tables of a checked machine

        """
        self._structure = structure
        self.restart()

    def restart(self) -> None:
        """Go back before the initial transition, whatever happened before (B15). A stop request that waits is kept (B16)."""
        self._states_stack = []
        self._situation = Situation.NONE
        self._status = Status.RUNNING

    def request_stop(self) -> None:
        """Request the end (B16). It is one assignment and no lock, so any thread and any signal handler can do it."""
        self._is_stop_requested = True

    def is_stepping(self) -> bool:
        """Check whether a step is running, so that a call made from inside it is refused (B21).

        Returns:
            bool: whether a step is running

        """
        return self._is_stepping

    def is_before_start(self) -> bool:
        """Check whether the next step tries the initial transition.

        Returns:
            bool: whether nothing was done since the last restart

        """
        return self._status is Status.RUNNING and not self._states_stack

    def step(self) -> Status:
        """Run one step. After the end or an error, call nothing and give the same result.

        Returns:
            Status: status of the machine after the step

        Raises:
            BaseException: what an action, an evaluation or the report handler raised, unchanged (B22)

        """
        if self._status is not Status.RUNNING:
            return self._status

        try:
            self._is_stepping = True
            self._report.open_step(self.is_before_start())
            self._status = self._run_step()
        except BaseException as error:
            self._status = Status.ERROR
            self._report.set_exception(self._describe_exception(error))
            raise
        finally:
            self._report.close_step()
            self._is_stepping = False

        return self._status

    def _run_step(self) -> Status:
        """Take the first possible transition, unless a stop is requested meanwhile (B1, B16).

        Returns:
            Status: status of the machine after the step

        """
        transition = self._select_transition()

        if self._is_stop_requested:
            return self._finish()

        return self._block() if transition is None else self._take(transition)

    def _select_transition(self) -> Optional[Transition]:
        """Try the candidates in the order of the rules: the interrupts of each active state, then the innermost state.

        Returns:
            Optional[Transition]: first one that is possible, or None

        """
        if not self._states_stack:
            return self._try_transitions(INITIAL, False)

        for state_id in self._states_stack:
            transition = self._try_transitions(state_id, True)
            if transition is not None:
                return transition

        innermost = self._states_stack[-1]
        return self._try_transitions(-innermost if self._situation is Situation.ENTERED else innermost, False)

    def _try_transitions(self, origin: object, is_interrupt: bool) -> Optional[Transition]:
        """Try the transitions of one kind that start at the same place, in file order (B4).

        Args:
            origin (object): place they start at
            is_interrupt (bool): whether to try the interrupts, or the others

        Returns:
            Optional[Transition]: first one that is possible, or None, also when a stop is requested

        """
        for transition in self._structure.get_transitions_from(origin, is_interrupt):
            if self._is_useless_exit(transition):
                continue
            if self._is_stop_requested:
                return None
            if transition.evaluate():
                return transition
        return None

    def _is_useless_exit(self, transition: Transition) -> bool:
        """Check whether a transition is the exception of D2: an interrupt X -> -X once X is done.

        Args:
            transition (Transition): transition

        Returns:
            bool: whether it is not to be tried

        """
        origin, target = transition.get_in_out_id()
        return transition.get_interrupt() and target == -origin and origin == self._states_stack[-1] and self._situation is Situation.DONE

    def _take(self, transition: Transition) -> Status:
        """Take a transition ("Exact order of a step", point 4).

        Args:
            transition (Transition): transition

        Returns:
            Status: RUNNING, or FINISHED after a final transition or a stop request

        """
        target = transition.get_in_out_id()[1]
        self._report.send(EventType.TRANSITION, transition.get_id(), self._get_active_id())

        if target == FINAL:
            return self._finish()

        if target < 0:
            self._finish_inner(-target)
        else:
            self._go_to(target)

        return self._finish() if self._is_stop_requested else Status.RUNNING

    def _finish_inner(self, state_id: int) -> None:
        """Leave every level inside an encapsulating state, whose inner machine is then done (B8).

        Args:
            state_id (int): ID of the encapsulating state, which is active

        """
        del self._states_stack[self._states_stack.index(state_id) + 1 :]
        self._situation = Situation.DONE
        self._report.send(EventType.INNER_FINISHED, state_id=state_id)

    def _go_to(self, target: int) -> None:
        """Leave the levels that do not contain a state, then enter those that lead to it, outermost first (B11).

        Args:
            target (int): ID of the state to reach

        """
        path = self._structure.get_path(target)
        containers = path[:-1]
        kept = 0
        while kept < len(self._states_stack) and self._states_stack[kept] in containers:
            kept += 1
        del self._states_stack[kept:]

        for state_id in path[kept:]:
            if self._is_stop_requested:
                return
            self._enter(state_id)

    def _enter(self, state_id: int) -> None:
        """Enter a state and run its action (B3), unless a stop is requested by the report of the entry.

        Args:
            state_id (int): ID of the state

        """
        state = self._structure.get_state(state_id)
        self._states_stack.append(state_id)
        self._situation = Situation.ENTERED if state.get_encapsulation() else Situation.NONE
        self._report.send(EventType.STATE_ENTERED, state_id=state_id)

        if not self._is_stop_requested:
            state.run()

    def _finish(self) -> Status:
        """End the machine, by a final transition or by a stop request, which is used up (B12, B16).

        Returns:
            Status: FINISHED

        """
        self._is_stop_requested = False
        self._states_stack = []
        self._report.send(EventType.END)
        return Status.FINISHED

    def _block(self) -> Status:
        """Stop a machine that has no possible transition (D1).

        Returns:
            Status: ERROR

        """
        state_id = self._get_active_id()
        message = "the machine cannot start: its initial transition is not possible"
        if state_id is not None:
            message = f"state {self._structure.get_state(state_id).get_label()} is blocked: none of its transitions is possible"

        self._report.set_error(ErrorDetail(ErrorCode.BLOCKED, state_id, message))
        self._report.send(EventType.ERROR, state_id=state_id)
        return Status.ERROR

    def _describe_exception(self, error: BaseException) -> ErrorDetail:
        """Make the error detail of an exception that leaves a step (B22).

        Args:
            error (BaseException): exception

        Returns:
            ErrorDetail: detail, with the state that was active

        """
        state_id = self._get_active_id()
        place = "no state was active" if state_id is None else f"state {self._structure.get_state(state_id).get_label()} was active"
        return ErrorDetail(ErrorCode.EXCEPTION, state_id, f"{type(error).__name__} was raised during a step, while {place}")

    def _get_active_id(self) -> Optional[int]:
        """Return the innermost active state.

        Returns:
            Optional[int]: ID of the state, or None when nothing is active

        """
        return self._states_stack[-1] if self._states_stack else None
