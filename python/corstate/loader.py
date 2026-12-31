"""
File: loader.py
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

"""From a JSON file to states and transitions (B13, B14, B20). Both files, the machine and its functions, are only read."""

import os
from typing import Dict, List, Optional, Tuple, Union

from .content import read_content
from .corstate_error import ErrorCode, SMJSONIntegrityError
from .definition import Definition
from .lookup import check_path, find_functions
from .state import State
from .transition import Transition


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

    def get_action_names(self) -> List[str]:
        """List the actions that the file names.

        Returns:
            List[str]: names, once each, in file order

        """
        return list(dict.fromkeys(state.get_action_name() for state in self.definition.get_states()))

    def get_evaluation_names(self) -> List[str]:
        """List the evaluations that the file names.

        Returns:
            List[str]: names, once each, in file order

        """
        return list(dict.fromkeys(transition.get_evaluation_name() for transition in self.definition.get_transitions()))


def read_machine_file(path: Union[str, os.PathLike]) -> MachineFile:
    """Read the states and the transitions of a file, each with its own values checked (File format).

    Args:
        path (Union[str, os.PathLike]): path to the JSON file

    Returns:
        MachineFile: what the file says

    Raises:
        SMError: when the file cannot be read, or when a value is not accepted

    """
    details = get_object(read_content(path), "SM")
    machine = get_object(details, "StateMachine")
    states, transitions = get_object(machine, "State"), get_object(machine, "Transition")
    if states is None or transitions is None:
        raise SMJSONIntegrityError(ErrorCode.INVALID_FORMAT, "the file has no SM.StateMachine with State and Transition")

    check_path(details.get("path"))

    definition = Definition(map(read_state, states.items()), map(read_transition, transitions.items()))
    machine_file = MachineFile(definition, details["path"], get_object(machine, "Variable") or {})
    check_kinds(machine_file)
    return machine_file


def read_state(entry: Tuple[str, object]) -> State:
    """Read one state.

    Args:
        entry (Tuple[str, object]): name and values in the file

    Returns:
        State: state, still without its action

    """
    state = State(0)
    state.read_fields(entry[1], entry[0])
    return state


def read_transition(entry: Tuple[str, object]) -> Transition:
    """Read one transition.

    Args:
        entry (Tuple[str, object]): name and values in the file

    Returns:
        Transition: transition, still without its evaluation

    """
    transition = Transition(0)
    transition.read_fields(entry[1], entry[0])
    return transition


def get_object(container: object, key: str) -> Optional[dict]:
    """Get an object inside another one.

    Args:
        container (object): object, or any other value
        key (str): key of the wanted object

    Returns:
        Optional[dict]: object, or None if there is no such one

    """
    value = container.get(key) if isinstance(container, dict) else None
    return value if isinstance(value, dict) else None


def check_kinds(machine_file: MachineFile) -> None:
    """Check that no name is used both as an action and as an evaluation (File format).

    Args:
        machine_file (MachineFile): what the file says

    Raises:
        SMJSONIntegrityError: when one is

    """
    evaluations = set(machine_file.get_evaluation_names())
    for name in machine_file.get_action_names():
        if name in evaluations:
            raise SMJSONIntegrityError(ErrorCode.INVALID_FORMAT, f"{name} is used both as an action and as an evaluation")


def connect_functions(machine_file: MachineFile) -> None:
    """Give their functions to the states and to the transitions of a file (B13).

    Args:
        machine_file (MachineFile): what the file says, completed

    Raises:
        SMError: when the Python file cannot be imported, or when functions are missing, with all their names

    """
    functions = find_functions(machine_file.path, machine_file.get_action_names() + machine_file.get_evaluation_names())
    for state in machine_file.definition.get_states():
        state.add_action(functions[state.get_action_name()])
    for transition in machine_file.definition.get_transitions():
        transition.add_evaluation(functions[transition.get_evaluation_name()])
