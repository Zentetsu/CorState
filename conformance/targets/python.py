"""
File: python.py
Created Date: Tuesday, December 22nd 2026, 2:14:03 pm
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

"""Target `python`: today's CorState package, driven through its public API.

The machine is built with State, Transition, addState and addTransition. Cases
with missing functions go through loadJSON instead, on files in a temporary
folder, because the API has no notion of a missing name and because loadJSON
writes into the user's Python file (B20).
"""

import contextlib
import io
import json
import os
import signal
import sys
import tempfile
import types
from math import inf

from .common import RESTART, Outcome, Script, Stop, call_limit
from .today import inexpressible

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TIMEOUT = 5  # seconds


class Timeout(BaseException):
    """Leaves an engine that does not return."""


def prepare(options):
    """Import the CorState package of this repository.

    Args:
        options (argparse.Namespace): options of the command line

    Returns:
        str: why the target cannot be used, or None

    """
    global StateMachine, State, Transition, SMIntegrityError, SMJSONIntegrityError
    sys.path.insert(0, REPO)
    try:
        from CorState.CorStateError import SMIntegrityError, SMJSONIntegrityError
        from CorState.State import State
        from CorState.StateMachine import StateMachine
        from CorState.Transition import Transition
    except ImportError as error:
        return "cannot import the CorState package: %s" % error
    return None


def close():
    """Clean after the last case."""
    pass


def run(case):
    """Run a case on the Python package.

    Args:
        case (dict): case, as read from its file

    Returns:
        Outcome: what it did

    """
    reason = inexpressible(case)
    if reason:
        return Outcome("inexpressible", message=reason)

    script = Script(case, call_limit(case))
    notes = []

    def outcome(result, message="", **more):
        """Make the outcome of this run, with the notes taken so far.

        Args:
            result (str): result of the run
            message (str, optional): what happened. Defaults to "".
            more (dict): other fields of Outcome

        Returns:
            Outcome: outcome

        """
        text = "; ".join(notes + [message]).strip("; ")
        return Outcome(result, [" ".join(script.log)], has_steps=False, message=text, **more)

    signal.signal(signal.SIGALRM, _too_long)
    signal.setitimer(signal.ITIMER_REAL, TIMEOUT)
    try:
        if case.get("missing"):
            machine = _load_file(case, script, notes)
        else:
            machine = _build(case["StateMachine"], script)
        for start in range(case.get("starts", 1)):
            if start:
                script.log.append(RESTART)
            printed = io.StringIO()
            with contextlib.redirect_stdout(printed):
                machine.start()
    except Timeout:
        return outcome("endless", "timeout")
    except Stop:
        return outcome("running" if case["expect"]["result"] == "running" else "endless")
    except (SMIntegrityError, SMJSONIntegrityError) as error:
        return outcome("refused", str(error))
    except Exception as error:
        return outcome("crash", "%s: %s" % (type(error).__name__, error))
    finally:
        signal.setitimer(signal.ITIMER_REAL, 0)

    if "ERROR" in printed.getvalue():
        return outcome("error", "prints ERROR and returns normally", reported=False)
    return outcome("finished")


def _too_long(signum, frame):
    """Leave the engine when the timer rings.

    Args:
        signum (int): signal number
        frame (frame): where the engine was

    """
    raise Timeout()


def _build(data, script):
    """Build a machine through the public API, which has no setter for the IDs.

    Args:
        data (dict): content of SM.StateMachine
        script (Script): functions of the run

    Returns:
        StateMachine: machine

    """
    machine = StateMachine("conformance")
    for s in data["State"].values():
        state = State()
        state._State__id = s["id"]
        state.setEncapsulation(s["encapsulation"])
        state.addAction(script.functions[s["action"]])
        machine.addState(state)
    for t in data["Transition"].values():
        transition = Transition()
        transition._Transition__id = t["id"]
        transition.setInOutID(
            inf if t["id_in"] == "inf" else t["id_in"],
            -inf if t["id_out"] == "inf" else t["id_out"],
        )
        transition.addEvaluation(script.functions[t["evaluation"]])
        machine.addTransition(transition)
    return machine


def _load_file(case, script, notes):
    """Load a machine with loadJSON, from files in a temporary folder.

    Args:
        case (dict): case, as read from its file
        script (Script): functions of the run
        notes (list): remarks on the run, completed

    Returns:
        StateMachine: machine

    """
    hook = types.ModuleType("conformance_hook")
    hook.functions = script.functions
    sys.modules["conformance_hook"] = hook
    path, modules = list(sys.path), set(sys.modules)

    with tempfile.TemporaryDirectory() as folder:
        code = os.path.join(folder, "conformance_functions.py")
        lines = ["import conformance_hook\n\n"]
        for name in script.functions:
            lines.append("def %s():\n\treturn conformance_hook.functions['%s']()\n\n" % (name, name))
        with open(code, "w") as file:
            file.write("".join(lines))

        machine_file = os.path.join(folder, "machine.json")
        data = dict(case["StateMachine"], Variable={})
        with open(machine_file, "w") as file:
            json.dump({"SM": {"path": code, "StateMachine": data}}, file)

        machine = StateMachine("conformance")
        try:
            machine.loadJSON(machine_file)
        finally:
            sys.path[:] = path
            for name in set(sys.modules) - modules:
                del sys.modules[name]
            with open(code) as file:
                if file.read() != "".join(lines):
                    notes.append("loadJSON wrote into the code file (B20)")
    return machine
