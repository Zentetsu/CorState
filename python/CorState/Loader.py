"""
File: Loader.py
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

"""From a JSON file to states and transitions (B13, B14, B20). Both files, the machine and its functions, are only read."""

import os
from typing import Dict, List, Optional, Tuple, Union

from .Content import readContent
from .CorStateError import ErrorCode, SMJSONIntegrityError
from .Definition import Definition
from .Lookup import checkPath, findFunctions
from .State import State
from .Transition import Transition


class MachineFile:
    """What a file says about a machine, before its functions are looked for."""

    def __init__(self, definition: Definition, path: str, variables: Dict[str, object]) -> None:
        """Class constructor.

        Args:
            definition (Definition): states and transitions, still without functions
            path (str): Python file that holds the functions
            variables (Dict[str, object]): variables by name, which only the command that creates the functions uses

        """
        self.definition = definition
        self.path = path
        self.variables = variables

    def getActionNames(self) -> List[str]:
        """List the actions that the file names.

        Returns:
            List[str]: names, once each, in file order

        """
        return list(dict.fromkeys(state.getActionName() for state in self.definition.getStates()))

    def getEvaluationNames(self) -> List[str]:
        """List the evaluations that the file names.

        Returns:
            List[str]: names, once each, in file order

        """
        return list(dict.fromkeys(transition.getEvaluationName() for transition in self.definition.getTransitions()))


def readMachineFile(path: Union[str, os.PathLike]) -> MachineFile:
    """Read the states and the transitions of a file, each with its own values checked (File format).

    Args:
        path (Union[str, os.PathLike]): path to the JSON file

    Returns:
        MachineFile: what the file says

    Raises:
        SMError: when the file cannot be read, or when a value is not accepted

    """
    details = getObject(readContent(path), "SM")
    machine = getObject(details, "StateMachine")
    states, transitions = getObject(machine, "State"), getObject(machine, "Transition")
    if states is None or transitions is None:
        raise SMJSONIntegrityError(ErrorCode.INVALID_FORMAT, "the file has no SM.StateMachine with State and Transition")

    checkPath(details.get("path"))

    definition = Definition(map(readState, states.items()), map(readTransition, transitions.items()))
    machineFile = MachineFile(definition, details["path"], getObject(machine, "Variable") or {})
    checkKinds(machineFile)
    return machineFile


def readState(entry: Tuple[str, object]) -> State:
    """Read one state.

    Args:
        entry (Tuple[str, object]): name and values in the file

    Returns:
        State: state, still without its action

    """
    state = State(0)
    state.readFields(entry[1], entry[0])
    return state


def readTransition(entry: Tuple[str, object]) -> Transition:
    """Read one transition.

    Args:
        entry (Tuple[str, object]): name and values in the file

    Returns:
        Transition: transition, still without its evaluation

    """
    transition = Transition(0)
    transition.readFields(entry[1], entry[0])
    return transition


def getObject(container: object, key: str) -> Optional[dict]:
    """Get an object inside another one.

    Args:
        container (object): object, or any other value
        key (str): key of the wanted object

    Returns:
        Optional[dict]: object, or None if there is no such one

    """
    value = container.get(key) if isinstance(container, dict) else None
    return value if isinstance(value, dict) else None


def checkKinds(machineFile: MachineFile) -> None:
    """Check that no name is used both as an action and as an evaluation (File format).

    Args:
        machineFile (MachineFile): what the file says

    Raises:
        SMJSONIntegrityError: when one is

    """
    evaluations = set(machineFile.getEvaluationNames())
    for name in machineFile.getActionNames():
        if name in evaluations:
            raise SMJSONIntegrityError(ErrorCode.INVALID_FORMAT, f"{name} is used both as an action and as an evaluation")


def connectFunctions(machineFile: MachineFile) -> None:
    """Give their functions to the states and to the transitions of a file (B13).

    Args:
        machineFile (MachineFile): what the file says, completed

    Raises:
        SMError: when the Python file cannot be imported, or when functions are missing, with all their names

    """
    functions = findFunctions(machineFile.path, machineFile.getActionNames() + machineFile.getEvaluationNames())
    for state in machineFile.definition.getStates():
        state.addAction(functions[state.getActionName()])
    for transition in machineFile.definition.getTransitions():
        transition.addEvaluation(functions[transition.getEvaluationName()])
