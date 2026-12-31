"""
File: reference.py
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

"""Target `reference`: the model of docs/BEHAVIOR.md."""

from reference.model import LoadError, Machine, Trace, read

from .common import RESTART, Outcome, Script, file_content

MAX_STEPS = 1000


def prepare(options):
    """Get the target ready.

    Args:
        options (argparse.Namespace): options of the command line

    Returns:
        str: why the target cannot be used, or None

    """
    return None


def close():
    """Clean after the last case."""
    pass


def run(case, trace=None):
    """Run a case on the model.

    Args:
        case (dict): case, as read from its file
        trace (tuple, optional): size and grouping of the trace to record. Defaults to None, no trace.

    Returns:
        Outcome: what it did

    """
    script = Script(case, limit=10 * MAX_STEPS)
    try:
        data = read(file_content(case)) if "text" in case else case["StateMachine"]
        machine = Machine(data, script.functions, case.get("strict", False))
    except LoadError as error:
        return Outcome("refused", message=str(error))

    script.request_stop = machine.stop
    if trace:
        machine.trace = Trace(machine, *trace)
    calls = []
    for start in range(case.get("starts", 1)):
        if start:
            machine.restart()
            calls.append(RESTART)
        for _ in range(case.get("steps", MAX_STEPS)):
            script.log.clear()
            result = machine.step()
            if script.log:
                calls.append(" ".join(script.log))
            if result != "running" and "steps" not in case:
                break
    if result == "running" and "steps" not in case:
        result = "endless"
    saved = machine.trace.write() if trace else None
    return Outcome(result, calls, blocked=machine.blocked, message=machine.message, saved=saved)
