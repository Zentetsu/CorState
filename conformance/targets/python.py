"""
File: python.py
Created Date: Tuesday, December 22nd 2026, 2:14:03 pm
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

"""Target `python`: the Python package of this repository, in python/corstate.

Each case is written as a CorState file, with a Python file that holds its functions, in a new temporary folder. The machine is loaded
with load_json, then driven with step. A name that the case declares missing is not in the Python file, and neither is one that is not
the name of a function. A case that gives the text of its file names a C header and a C source, that the C version does not read when it
loads: the Python file takes their place, and nothing else changes.
"""

import json
import os
import re
import sys
import tempfile
import types

from .common import RESTART, Outcome, Script, file_content

PACKAGE_FOLDER = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "python")
MAX_STEPS = 1000
C_PATH = b'"path": ["machine.h", "machine.c"]'
HOOK = "conformance_hook"


def prepare(options):
    """Import the CorState package of this repository. A missing package is a failure, and not a reason to skip the cases.

    Args:
        options (argparse.Namespace): options of the command line

    Returns:
        str: why the target cannot be used: always None

    Raises:
        RuntimeError: when another CorState package was imported

    """
    global corstate
    sys.path.insert(0, PACKAGE_FOLDER)
    import corstate

    if os.path.dirname(os.path.dirname(os.path.abspath(corstate.__file__))) != PACKAGE_FOLDER:
        raise RuntimeError(f"{corstate.__file__} is not the package of this repository")
    return None


def close():
    """Clean after the last case."""
    sys.path.remove(PACKAGE_FOLDER)


def run(case, trace=None):
    """Run a case on the Python package.

    Args:
        case (dict): case, as read from its file
        trace (tuple, optional): size and grouping of the trace to record. Defaults to None, no trace.

    Returns:
        Outcome: what it did

    """
    script = Script(case, limit=10 * MAX_STEPS)
    machine = corstate.StateMachine("conformance")
    script.request_stop = machine.stop
    path, modules = list(sys.path), set(sys.modules)
    sys.modules[HOOK] = types.ModuleType(HOOK)
    sys.modules[HOOK].functions = script.functions

    try:
        with tempfile.TemporaryDirectory() as folder:
            machine_path = write_files(folder, case, script)
            try:
                machine.load_json(machine_path, case.get("strict", False))
            except corstate.SMError as error:
                return Outcome("refused", message=str(error), code=int(error.code))
        if trace:
            machine.start_trace(*trace)
        outcome = drive(machine, case, script)
        if trace:
            outcome.saved = save_trace(machine)
        return outcome
    except Exception as error:
        return Outcome("crash", message=f"{type(error).__name__}: {error}")
    finally:
        sys.path[:] = path
        for name in set(sys.modules) - modules:
            del sys.modules[name]


def save_trace(machine):
    """Save the trace of a machine, and read the file.

    Args:
        machine (StateMachine): machine

    Returns:
        bytes: content of the file

    """
    with tempfile.TemporaryDirectory() as folder:
        path = os.path.join(folder, "machine.trace.jsonl")
        machine.save_trace(path)
        with open(path, "rb") as file:
            return file.read()


def write_files(folder, case, script):
    """Write the machine of a case, and the Python file that holds its functions.

    Args:
        folder (str): folder to write in
        case (dict): case, as read from its file
        script (Script): functions of the run

    Returns:
        str: path of the machine

    Raises:
        ValueError: when the text of the case does not name its files as expected

    """
    code_path = os.path.join(folder, "machine.py")
    names = [name for name in script.functions if re.fullmatch("[A-Za-z_][A-Za-z0-9_]*", name)]
    with open(code_path, "w") as file:
        file.write(f"import {HOOK}\n")
        for name in names:
            file.write(f"\n\ndef {name}():\n    return {HOOK}.functions[{name!r}]()\n")

    content = json.dumps({"SM": {"path": code_path, "StateMachine": case["StateMachine"]}}).encode()
    if "text" in case:
        content = file_content(case)
        if content.count(C_PATH) != 1:
            raise ValueError(f"the text of the case has not {C_PATH.decode()} once")
        content = content.replace(C_PATH, b'"path": ' + json.dumps(code_path).encode())

    machine_path = os.path.join(folder, "machine.json")
    with open(machine_path, "wb") as file:
        file.write(content)
    return machine_path


def drive(machine, case, script):
    """Run a loaded machine step by step, as many times as the case asks.

    Args:
        machine (StateMachine): machine
        case (dict): case, as read from its file
        script (Script): functions of the run

    Returns:
        Outcome: what the machine did

    """
    trace, status = [], None
    for start in range(case.get("starts", 1)):
        if start:
            machine.restart()
            trace.append(RESTART)
        for _ in range(case.get("steps", MAX_STEPS)):
            script.log.clear()
            status = machine.step()
            if script.log:
                trace.append(" ".join(script.log))
            if status is not corstate.Status.RUNNING and "steps" not in case:
                break

    result = status.name.lower()
    if result == "running" and "steps" not in case:
        result = "endless"
    error = machine.get_error()
    return Outcome(result, trace, blocked=error.state_id, message=error.message, code=int(error.code))
