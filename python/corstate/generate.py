"""
File: generate.py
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

"""The command that creates the functions that a machine names and that its Python file does not have (B20).

    python3 -m corstate.generate robot.json            creates them
    python3 -m corstate.generate --check robot.json    tells whether the machine will find its functions, and writes nothing

It is the counterpart of the command cs_generate of the C version, with the same exit codes. It never runs the Python file.
"""

import argparse
import keyword
import math
import os
import sys
from decimal import Decimal
from typing import List, Optional

from . import __version__
from .corstate_error import ErrorCode, SMError, SMJSONIntegrityError, SMRelativePathFile
from .integrity import check_definition
from .loader import MachineFile, read_machine_file
from .lookup import is_function_name
from .user_file import Binding, UserFile

EXIT_OK = 0
EXIT_NOT_LOADABLE = 1
EXIT_USAGE = 2
EXIT_MACHINE = 3
EXIT_CODE_FILE = 4
REASONS = {Binding.MISSING: "missing", Binding.NOT_CALLABLE: "not callable"}

DESCRIPTION = """\
Creates the actions and the evaluations that a state machine names, and that the Python file of its key "path" does not
have yet. What this file contains is never changed: the functions are added to it. An action does nothing, and an
evaluation returns False. The variables of the machine are created too, with their value, when the file does not have them:
a whole number is an int, however it is written (1.0 gives 1), and any other number is a float.

A function or a variable that the file imports is there: this is how to keep some of them in other files. The key "sources"
of a machine is for C and C++, and is ignored.

The path of the Python file starts from the current folder. A file that is not a .py is refused.
"""

EPILOG = """\
--check prints a line for each function that would not be found when the machine is loaded: its name, a tab, and one of
these reasons:
  missing         it can be created by this command
  not callable    the name is given to something else, such as a number
Then it prints a line for each variable that the file does not have: its name, a tab, and the word variable. The machine
loads without them, so they do not change the exit code.

The Python file is read but not run, so an exception that it raises when it is imported is not seen. A function that
depends on a condition, on a call or on "import *" gives a warning only.

Exit codes:
  0  every function is there, or was created; variables may be missing
  1  the machine would not load: functions listed by --check, or left to you
  2  wrong command line
  3  the machine file cannot be read, or is refused
  4  the Python file cannot be read, completed or written; it has not changed
"""


def main(arguments: Optional[List[str]] = None) -> int:
    """Run what the command line asks for.

    Args:
        arguments (List[str], optional): arguments. Defaults to None: those of the program.

    Returns:
        int: exit code

    """
    parser = argparse.ArgumentParser(prog="python3 -m corstate.generate", description=DESCRIPTION, epilog=EPILOG, formatter_class=argparse.RawDescriptionHelpFormatter, allow_abbrev=False)
    parser.add_argument("file", metavar="file.json", help="machine")
    parser.add_argument("--check", action="store_true", help="list what is missing, and write nothing")
    parser.add_argument("--allow-outside", action="store_true", dest="is_outside_allowed", help="accept a path that leads out of the current folder")
    parser.add_argument("--version", action="version", version=f"CorState {__version__}")
    options = parser.parse_args(arguments)

    try:
        machine = read_machine(options.file, options.is_outside_allowed)
    except SMError as error:
        print(error, file=sys.stderr)
        return EXIT_MACHINE

    try:
        user_file = UserFile(machine.path)
        return check(machine, user_file) if options.check else create(machine, user_file)
    except SMError as error:
        print(error, file=sys.stderr)
        return EXIT_CODE_FILE


def read_machine(path: str, is_outside_allowed: bool) -> MachineFile:
    """Read a machine as load_json does, with the same refusals, and refuse what cannot be written.

    Args:
        path (str): path to the JSON file
        is_outside_allowed (bool): whether its Python file can be out of the current folder

    Returns:
        MachineFile: what the file says

    Raises:
        SMError: when the machine is refused

    """
    machine = read_machine_file(path)
    check_definition(machine.definition, False)

    for name in machine.get_action_names() + machine.get_evaluation_names():
        if keyword.iskeyword(name):
            raise SMJSONIntegrityError(ErrorCode.INVALID_FORMAT, f"{name} is a word of the Python language: it cannot be the name of a function")

    folder = os.path.realpath(os.curdir)
    if not is_outside_allowed and not os.path.realpath(machine.path).startswith(os.path.join(folder, "")):
        raise SMRelativePathFile(ErrorCode.INVALID_FORMAT, f"{machine.path}, the `path` of the machine, is out of the current folder: add --allow-outside if you trust this machine")

    return machine


def check(machine: MachineFile, user_file: UserFile) -> int:
    """Print the functions that would not be found when the machine is loaded, then the missing variables, that it does not need.

    Args:
        machine (MachineFile): machine
        user_file (UserFile): its Python file

    Returns:
        int: exit code, which depends on the functions only

    """
    code = EXIT_OK
    for name in machine.get_action_names() + machine.get_evaluation_names():
        binding = user_file.get_binding(name)
        if binding in REASONS:
            print(f"{name}\t{REASONS[binding]}")
            code = EXIT_NOT_LOADABLE
        elif binding is Binding.UNCERTAIN:
            warn_uncertain(machine, name)
    for name in list_variables(machine, user_file):
        print(f"{name}\tvariable")
    return code


def create(machine: MachineFile, user_file: UserFile) -> int:
    """Create the missing functions and variables, and name the functions that are left to the user.

    Args:
        machine (MachineFile): machine
        user_file (UserFile): its Python file

    Returns:
        int: exit code

    """
    code = EXIT_OK
    for name in machine.get_action_names() + machine.get_evaluation_names():
        binding = user_file.get_binding(name)
        if binding is Binding.NOT_CALLABLE:
            print(f"{name} is not callable in {machine.path}: this is left to you", file=sys.stderr)
            code = EXIT_NOT_LOADABLE
        elif binding is Binding.UNCERTAIN:
            warn_uncertain(machine, name)

    variables = []
    for name in list_variables(machine, user_file):
        if is_writable(machine.variables[name]):
            variables.append(name)
        else:
            print(f"the variable {name} is left to you: it holds a number too large for Python", file=sys.stderr)

    actions = [name for name in machine.get_action_names() if user_file.get_binding(name) is Binding.MISSING]
    evaluations = [name for name in machine.get_evaluation_names() if user_file.get_binding(name) is Binding.MISSING]
    if not variables and not actions and not evaluations:
        print("nothing to create")
        return code

    blocks = ["".join(f"{name} = {ascii(simplify_numbers(machine.variables[name]))}\n" for name in variables)] if variables else []
    blocks += [f"def {name}():\n    pass\n" for name in actions]
    blocks += [f"def {name}():\n    return False\n" for name in evaluations]
    user_file.add("\n\n".join(blocks))
    print(f"{'created' if user_file.is_new() else 'completed'} {machine.path}: {', '.join(variables + actions + evaluations)}")
    return code


def warn_uncertain(machine: MachineFile, name: str) -> None:
    """Tell that the command cannot know whether a function will be found.

    Args:
        machine (MachineFile): machine
        name (str): name of the function

    """
    print(f"warning: {name} depends on a condition, on a call or on another module in {machine.path}: it is taken to be there", file=sys.stderr)


def list_variables(machine: MachineFile, user_file: UserFile) -> List[str]:
    """List the variables of the machine that its Python file does not have, and tell those that no file can have.

    Args:
        machine (MachineFile): machine
        user_file (UserFile): its Python file

    Returns:
        List[str]: names, in file order

    """
    functions = machine.get_action_names() + machine.get_evaluation_names()
    names = []
    for name in machine.variables:
        if not is_function_name(name) or keyword.iskeyword(name):
            print(f'the variable "{name}" is left to you: this is not a name for a variable', file=sys.stderr)
        elif name in functions:
            print(f"the variable {name} is left to you: a function of the machine has the same name", file=sys.stderr)
        elif user_file.get_binding(name) is Binding.MISSING:
            names.append(name)
    return names


def is_writable(value: object) -> bool:
    """Check whether a value of JSON can be written in Python. Only the numbers too large for a float cannot.

    Args:
        value (object): value

    Returns:
        bool: whether it holds no such number

    """
    if isinstance(value, dict):
        return all(is_writable(item) for item in value.values())
    if isinstance(value, list):
        return all(is_writable(item) for item in value)
    try:
        return not isinstance(value, (int, float)) or math.isfinite(value)
    except OverflowError:
        return False


def simplify_numbers(value: object) -> object:
    """Give the whole numbers of a value as int, whatever their spelling: 1.0 is 1, and 1e30 is a one and thirty zeros.

    Args:
        value (object): value of JSON, without number too large

    Returns:
        object: same value

    """
    if isinstance(value, dict):
        return {key: simplify_numbers(item) for key, item in value.items()}
    if isinstance(value, list):
        return [simplify_numbers(item) for item in value]
    return int(Decimal(repr(value))) if isinstance(value, float) and value.is_integer() else value


if __name__ == "__main__":
    sys.exit(main())
