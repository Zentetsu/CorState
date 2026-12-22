"""
File: StateMachine.py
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

"""The public interface of a machine. Each method hands over to the module that does the work."""

import os
from typing import Callable, Dict, Optional, Union

from .CorStateError import (
    ErrorCode,
    ErrorDetail,
    SMAddingStateError,
    SMAddingTransitionError,
    SMBlockedError,
    SMError,
    SMNestedCallError,
    SMNotEmptyError,
)
from .Definition import Definition
from .Engine import Engine
from .Integrity import checkDefinition, checkFunctions
from .Loader import connectFunctions, readMachineFile
from .Report import Report
from .State import State
from .Transition import Transition
from .Types import Event, Status


class StateMachine:
    """StateMachine class. Any number of machines can live in one program, also in several threads (B19).

    A machine is used by one thread at a time, except stop(). It must not be disturbed from inside one of its own steps, that is from
    an action, an evaluation or the report handler: the methods that run or change it do nothing there, and raise SMNestedCallError
    (B21). stop(), setReportHandler() and those that only read can be called there, and all of them on another machine.
    """

    def __init__(self, name: str) -> None:
        """Class constructor, for an empty machine.

        Args:
            name (str): name of the machine

        """
        self.__name = name
        self.__definition = Definition()
        self.__isStrict = False
        self.__report = Report(self)
        self.__engine = Engine(self.__report)

    def getName(self) -> str:
        """Return the StateMachine name.

        Returns:
            str: StateMachine name

        """
        return self.__name

    def loadJSON(self, path: Union[str, os.PathLike], strict: bool = False) -> None:
        """Load a machine from a JSON file and check it, so that it is ready to run. Nothing is ever written (B20).

        The actions and the evaluations are looked for by their names in the Python file that `path` gives in the JSON file, from the
        current folder. This file is imported last, once the rest is accepted. On a refusal the machine stays empty.

        Args:
            path (Union[str, os.PathLike]): path to the JSON file
            strict (bool, optional): whether there must be exactly one final transition (D3). Defaults to False.

        Raises:
            SMError: when the machine is refused, with every missing name (B13, B14)

        """
        self.__refuseNestedCall("loadJSON")
        try:
            if not self.__definition.isEmpty():
                raise SMNotEmptyError(ErrorCode.NOT_EMPTY, "a file is loaded into an empty machine only")

            machineFile = readMachineFile(path)
            structure = checkDefinition(machineFile.definition, strict)
            connectFunctions(machineFile)
        except SMError as error:
            self.__report.setError(error.getDetail())
            raise

        self.__definition = machineFile.definition
        self.__isStrict = strict
        self.__report.clearError()
        self.__engine.setStructure(structure)

    def checkIntegrity(self, strict: bool = False) -> None:
        """Check a machine built by hand with the rules of a file (B13, B14), and go back before its initial transition.

        This is not required: each run begins with this check, with the last value of `strict`.

        Args:
            strict (bool, optional): whether there must be exactly one final transition (D3). Defaults to False.

        Raises:
            SMIntegrityError: when the machine is refused

        """
        self.__refuseNestedCall("checkIntegrity")
        self.__isStrict = strict
        try:
            structure = checkDefinition(self.__definition, strict)
            checkFunctions(self.__definition)
        except SMError as error:
            self.__report.setError(error.getDetail())
            raise

        self.__report.clearError()
        self.__engine.setStructure(structure)

    def addState(self, value: Union[dict, State, None] = None, path: Optional[str] = None) -> None:
        """Add a state to the StateMachine. If it was running, it goes back before its initial transition.

        The ID is not compared with those of the other states: the check finds the duplicates.

        Args:
            value (Union[dict, State, None], optional): state, or state from a file. Defaults to None: a new state, without action.
            path (str, optional): path to the Python file that holds the action of a state from a file. Defaults to None.

        Raises:
            SMAddingStateError: when the value is not a state, or is already in the machine

        """
        self.__refuseNestedCall("addState")
        if isinstance(value, dict):
            state = State()
            state.initBySFF(value, path)
        elif value is None:
            state = State()
        elif isinstance(value, State):
            state = value
        else:
            raise SMAddingStateError(ErrorCode.INVALID_ARGUMENT, f"{value!r} is not a state")

        self.__definition.addState(state)
        self.restart()

    def removeState(self, stateId: int) -> None:
        """Remove a state from the StateMachine. If it was running, it goes back before its initial transition.

        Args:
            stateId (int): state id

        Raises:
            KeyError: when there is no such state

        """
        self.__refuseNestedCall("removeState")
        self.__definition.removeState(stateId)
        self.restart()

    def getStates(self) -> Dict[int, State]:
        """Return the States dict. It is a copy: use addState and removeState to change the machine.

        Returns:
            Dict[int, State]: states by ID

        """
        return {state.getID(): state for state in self.__definition.getStates()}

    def addTransition(self, value: Union[dict, Transition, None] = None, path: Optional[str] = None) -> None:
        """Add a transition to the StateMachine. If it was running, it goes back before its initial transition.

        Transitions are tried in the order they are added (B4). The ID is not compared with those of the other transitions: the check
        finds the duplicates.

        Args:
            value (Union[dict, Transition, None], optional): transition, or transition from a file. Defaults to None: a new transition.
            path (str, optional): path to the Python file that holds the evaluation of a transition from a file. Defaults to None.

        Raises:
            SMAddingTransitionError: when the value is not a transition, or is already in the machine

        """
        self.__refuseNestedCall("addTransition")
        if isinstance(value, dict):
            transition = Transition()
            transition.initByTFF(value, path)
        elif value is None:
            transition = Transition()
        elif isinstance(value, Transition):
            transition = value
        else:
            raise SMAddingTransitionError(ErrorCode.INVALID_ARGUMENT, f"{value!r} is not a transition")

        self.__definition.addTransition(transition)
        self.restart()

    def removeTransition(self, transitionId: int) -> None:
        """Remove a Transition from the StateMachine. If it was running, it goes back before its initial transition.

        Args:
            transitionId (int): Transition id

        Raises:
            KeyError: when there is no such transition

        """
        self.__refuseNestedCall("removeTransition")
        self.__definition.removeTransition(transitionId)
        self.restart()

    def getTransitions(self) -> Dict[int, Transition]:
        """Return the Transitions dict. It is a copy: use addTransition and removeTransition to change the machine.

        Returns:
            Dict[int, Transition]: transitions by ID

        """
        return {transition.getID(): transition for transition in self.__definition.getTransitions()}

    def step(self) -> Status:
        """Run one step: take at most one transition, and run the action of the state it reaches (B1).

        A step never waits (B2). After the end or an error, it calls nothing and gives the same result until the machine is started
        again. An exception raised by an action, an evaluation or the report handler reaches the caller unchanged, and the machine is
        then in error, with the state that was active in getError() (B22).

        Returns:
            Status: RUNNING, FINISHED, or ERROR with the detail in getError() (D1)

        Raises:
            SMIntegrityError: when the machine is refused by the check that begins each run

        """
        self.__refuseNestedCall("step")
        if self.__engine.isBeforeStart():
            self.checkIntegrity(self.__isStrict)
        return self.__engine.step()

    def start(self) -> Status:
        """Start the machine from its initial transition, and repeat step(), without any pause, until the end (B2, B15).

        Returns:
            Status: FINISHED

        Raises:
            SMBlockedError: when no transition is possible (D1), with the blocked state
            SMIntegrityError: when the machine is refused by the check that begins each run

        """
        self.__refuseNestedCall("start")
        self.restart()

        status = Status.RUNNING
        while status is Status.RUNNING:
            status = self.step()

        if status is Status.ERROR:
            error = self.getError()
            raise SMBlockedError(error.code, error.message, error.stateId)
        return status

    def restart(self) -> None:
        """Put the machine back before its initial transition, whatever happened before, for a caller that uses step() (B15).

        The last error is forgotten, but not a stop request that is still waiting (B16). No function is called.
        """
        self.__refuseNestedCall("restart")
        self.__report.clearError()
        self.__engine.restart()

    def stop(self) -> None:
        """Request the end of the machine, from any thread or from a signal handler (B16).

        The function that is running finishes, nothing more is called, and the step gives Status.FINISHED, as does start(). A request
        is never lost: made before the machine is started, or after it ended, it ends the next start at once, and the start after that
        one runs normally.
        """
        self.__engine.requestStop()

    def getError(self) -> ErrorDetail:
        """Return the last error, from loading, checking or running the machine.

        ErrorCode.NESTED_CALL tells that a call was refused from inside a step. It does not stop the machine by itself, and the error of
        the step replaces it.

        Returns:
            ErrorDetail: detail, whose code is ErrorCode.OK when there is none

        """
        return self.__report.getError()

    def setReportHandler(self, handler: Optional[Callable[["StateMachine", Event], object]]) -> None:
        """Set the function that receives what the machine does while it runs (B17). From inside a step, it applies from the next report.

        Args:
            handler (Callable): function called with the machine and the event, or None for none

        Raises:
            SMArgumentError: when the handler cannot be called

        """
        self.__report.setHandler(handler)

    def __refuseNestedCall(self, method: str) -> None:
        """Refuse a call made from inside a step of this machine (B21). The error is kept, unless there is already one.

        Args:
            method (str): name of the method that was called

        Raises:
            SMNestedCallError: when a step is running

        """
        if self.__engine.isStepping():
            error = SMNestedCallError(ErrorCode.NESTED_CALL, f"{method} was called from inside a step of the same machine, and did nothing")
            if self.getError().code == ErrorCode.OK:
                self.__report.setError(error.getDetail())
            raise error

    def __repr__(self) -> str:
        """Redefined method to print value of the StateMachine class instance.

        Returns:
            str: printable value of StateMachine class instance

        """
        lines = [f"State Machine name: {self.__name}"]
        lines += [repr(state) for state in self.__definition.getStates()]
        lines += [repr(transition) for transition in self.__definition.getTransitions()]
        return "\n".join(lines) + "\n"
