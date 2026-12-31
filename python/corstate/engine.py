"""
File: Engine.py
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

"""The step, on which start is built (B1 to B12, B15, B16, B22, D1, D2)."""

from enum import Enum
from typing import Optional

from .CorStateError import ErrorCode, ErrorDetail
from .Integrity import Structure
from .Report import Report
from .Transition import Transition
from .Types import FINAL, INITIAL, EventType, Status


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
        self.__report = report
        self.__structure = None
        self.__statesStack = []
        self.__situation = Situation.NONE
        self.__status = Status.RUNNING
        self.__isStepping = False
        self.__isStopRequested = False

    def setStructure(self, structure: Structure) -> None:
        """Set the tables of the machine, and go back before the initial transition.

        Args:
            structure (Structure): tables of a checked machine

        """
        self.__structure = structure
        self.restart()

    def restart(self) -> None:
        """Go back before the initial transition, whatever happened before (B15). A stop request that waits is kept (B16)."""
        self.__statesStack = []
        self.__situation = Situation.NONE
        self.__status = Status.RUNNING

    def requestStop(self) -> None:
        """Request the end (B16). It is one assignment and no lock, so any thread and any signal handler can do it."""
        self.__isStopRequested = True

    def isStepping(self) -> bool:
        """Check whether a step is running, so that a call made from inside it is refused (B21).

        Returns:
            bool: whether a step is running

        """
        return self.__isStepping

    def isBeforeStart(self) -> bool:
        """Check whether the next step tries the initial transition.

        Returns:
            bool: whether nothing was done since the last restart

        """
        return self.__status is Status.RUNNING and not self.__statesStack

    def step(self) -> Status:
        """Run one step. After the end or an error, call nothing and give the same result.

        Returns:
            Status: status of the machine after the step

        Raises:
            BaseException: what an action, an evaluation or the report handler raised, unchanged (B22)

        """
        if self.__status is not Status.RUNNING:
            return self.__status

        try:
            self.__isStepping = True
            self.__report.openStep(self.isBeforeStart())
            self.__status = self.__runStep()
        except BaseException as error:
            self.__status = Status.ERROR
            self.__report.setException(self.__describeException(error))
            raise
        finally:
            self.__report.closeStep()
            self.__isStepping = False

        return self.__status

    def __runStep(self) -> Status:
        """Take the first possible transition, unless a stop is requested meanwhile (B1, B16).

        Returns:
            Status: status of the machine after the step

        """
        transition = self.__selectTransition()

        if self.__isStopRequested:
            return self.__finish()

        return self.__block() if transition is None else self.__take(transition)

    def __selectTransition(self) -> Optional[Transition]:
        """Try the candidates in the order of the rules: the interrupts of each active state, then the innermost state.

        Returns:
            Optional[Transition]: first one that is possible, or None

        """
        if not self.__statesStack:
            return self.__tryTransitions(INITIAL, False)

        for stateId in self.__statesStack:
            transition = self.__tryTransitions(stateId, True)
            if transition is not None:
                return transition

        innermost = self.__statesStack[-1]
        return self.__tryTransitions(-innermost if self.__situation is Situation.ENTERED else innermost, False)

    def __tryTransitions(self, origin: object, isInterrupt: bool) -> Optional[Transition]:
        """Try the transitions of one kind that start at the same place, in file order (B4).

        Args:
            origin (object): place they start at
            isInterrupt (bool): whether to try the interrupts, or the others

        Returns:
            Optional[Transition]: first one that is possible, or None, also when a stop is requested

        """
        for transition in self.__structure.getTransitionsFrom(origin, isInterrupt):
            if self.__isUselessExit(transition):
                continue
            if self.__isStopRequested:
                return None
            if transition.evaluate():
                return transition
        return None

    def __isUselessExit(self, transition: Transition) -> bool:
        """Check whether a transition is the exception of D2: an interrupt X -> -X once X is done.

        Args:
            transition (Transition): transition

        Returns:
            bool: whether it is not to be tried

        """
        origin, target = transition.getInOutID()
        return transition.getInterrupt() and target == -origin and origin == self.__statesStack[-1] and self.__situation is Situation.DONE

    def __take(self, transition: Transition) -> Status:
        """Take a transition ("Exact order of a step", point 4).

        Args:
            transition (Transition): transition

        Returns:
            Status: RUNNING, or FINISHED after a final transition or a stop request

        """
        target = transition.getInOutID()[1]
        self.__report.send(EventType.TRANSITION, transition.getID(), self.__getActiveID())

        if target == FINAL:
            return self.__finish()

        if target < 0:
            self.__finishInner(-target)
        else:
            self.__goTo(target)

        return self.__finish() if self.__isStopRequested else Status.RUNNING

    def __finishInner(self, stateId: int) -> None:
        """Leave every level inside an encapsulating state, whose inner machine is then done (B8).

        Args:
            stateId (int): ID of the encapsulating state, which is active

        """
        del self.__statesStack[self.__statesStack.index(stateId) + 1 :]
        self.__situation = Situation.DONE
        self.__report.send(EventType.INNER_FINISHED, stateId=stateId)

    def __goTo(self, target: int) -> None:
        """Leave the levels that do not contain a state, then enter those that lead to it, outermost first (B11).

        Args:
            target (int): ID of the state to reach

        """
        path = self.__structure.getPath(target)
        containers = path[:-1]
        kept = 0
        while kept < len(self.__statesStack) and self.__statesStack[kept] in containers:
            kept += 1
        del self.__statesStack[kept:]

        for stateId in path[kept:]:
            if self.__isStopRequested:
                return
            self.__enter(stateId)

    def __enter(self, stateId: int) -> None:
        """Enter a state and run its action (B3), unless a stop is requested by the report of the entry.

        Args:
            stateId (int): ID of the state

        """
        state = self.__structure.getState(stateId)
        self.__statesStack.append(stateId)
        self.__situation = Situation.ENTERED if state.getEncapsulation() else Situation.NONE
        self.__report.send(EventType.STATE_ENTERED, stateId=stateId)

        if not self.__isStopRequested:
            state.run()

    def __finish(self) -> Status:
        """End the machine, by a final transition or by a stop request, which is used up (B12, B16).

        Returns:
            Status: FINISHED

        """
        self.__isStopRequested = False
        self.__statesStack = []
        self.__report.send(EventType.END)
        return Status.FINISHED

    def __block(self) -> Status:
        """Stop a machine that has no possible transition (D1).

        Returns:
            Status: ERROR

        """
        stateId = self.__getActiveID()
        message = "the machine cannot start: its initial transition is not possible"
        if stateId is not None:
            message = f"state {self.__structure.getState(stateId).getLabel()} is blocked: none of its transitions is possible"

        self.__report.setError(ErrorDetail(ErrorCode.BLOCKED, stateId, message))
        self.__report.send(EventType.ERROR, stateId=stateId)
        return Status.ERROR

    def __describeException(self, error: BaseException) -> ErrorDetail:
        """Make the error detail of an exception that leaves a step (B22).

        Args:
            error (BaseException): exception

        Returns:
            ErrorDetail: detail, with the state that was active

        """
        stateId = self.__getActiveID()
        place = "no state was active" if stateId is None else f"state {self.__structure.getState(stateId).getLabel()} was active"
        return ErrorDetail(ErrorCode.EXCEPTION, stateId, f"{type(error).__name__} was raised during a step, while {place}")

    def __getActiveID(self) -> Optional[int]:
        """Return the innermost active state.

        Returns:
            Optional[int]: ID of the state, or None when nothing is active

        """
        return self.__statesStack[-1] if self.__statesStack else None
