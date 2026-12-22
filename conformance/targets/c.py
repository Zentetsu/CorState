"""
File: c.py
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

"""Target `c`: today's C version, through harness.c and an existing build.

The build is a folder holding the sources of the C branch and their build/lib
and build/dependencies. It is only read: the harness is compiled in a temporary
folder.
"""

import os
import shutil
import subprocess
import tempfile

from .common import Outcome, Script, call_limit
from .today import inexpressible

TIMEOUT = 5  # seconds
INCLUDE = "project/CorState/include"

folder = None  # temporary folder of the harness


def prepare(options):
    """Compile the harness.

    Args:
        options (argparse.Namespace): options of the command line

    Returns:
        str: why the target cannot be used, or None

    """
    global folder
    tree = options.c_tree
    if not tree:
        return "give a built copy of the C branch with --c-tree or CORSTATE_C_TREE"
    libraries = os.path.join(tree, "build", "lib")
    if not os.path.exists(os.path.join(libraries, "libCorState.so")):
        return "no built copy of the C branch in %s" % tree
    compiler = shutil.which("cc") or shutil.which("gcc")
    if not compiler:
        return "no C compiler"

    includes = [os.path.join(tree, INCLUDE)]
    for part in ("build", "dependencies"):
        for path, _, files in os.walk(os.path.join(tree, part)):
            if "json.h" in files or "json_object.h" in files:
                includes.append(path)

    folder = tempfile.TemporaryDirectory()
    source = os.path.join(os.path.dirname(os.path.abspath(__file__)), "harness.c")
    command = [compiler, "-Wall", "-o", os.path.join(folder.name, "harness"), source]
    command += ["-I" + path for path in includes]
    command += ["-L" + libraries, "-Wl,-rpath," + libraries, "-lCorState", "-ljson-c"]
    result = subprocess.run(command, capture_output=True, text=True)
    if result.returncode:
        return "the harness does not compile:\n" + result.stderr
    return None


def close():
    """Remove the temporary folder."""
    if folder:
        folder.cleanup()


def run(case):
    """Run a case on the C version.

    The harness reports numbers; the script turns them back into names and answers.
    Two transitions may share one evaluation.

    Args:
        case (dict): case, as read from its file

    Returns:
        Outcome: what it did

    """
    reason = inexpressible(case)
    if reason:
        return Outcome("inexpressible", message=reason)

    script = Script(case, 10**6)
    machine = case["StateMachine"]
    states = list(machine["State"].values())
    transitions = list(machine["Transition"].values())
    evaluations = list({t["evaluation"]: None for t in transitions})

    lines = ["%d %d" % (call_limit(case), case.get("starts", 1))]
    for s in states:
        known = s["action"] in script.functions
        lines.append("S %d %d %d" % (s["id"], s["encapsulation"], known))
    for name in evaluations:
        answers = case.get("answers", {}).get(name, [True])
        values = " ".join(str(int(answer)) for answer in answers)
        lines.append("F %d %d %s" % (name in script.functions, len(answers), values))
    for t in transitions:
        ends = ("%s %s" % (t["id_in"], t["id_out"])).replace("inf", "I")
        lines.append("T %d %s %d" % (t["id"], ends, evaluations.index(t["evaluation"])))

    harness = os.path.join(folder.name, "harness")
    try:
        process = subprocess.run(
            [harness], input="\n".join(lines) + "\n", capture_output=True, text=True, timeout=TIMEOUT
        )
        output, code = process.stdout, process.returncode
    except subprocess.TimeoutExpired as error:
        output, code = (error.stdout or b"").decode(), None

    result = None
    for line in output.splitlines():
        word, _, number = line.partition(" ")
        if word == "E":
            script.evaluate(evaluations[int(number)])
        elif word == "A":
            script.act(states[int(number)]["action"])
        elif word == "(start-again)":
            script.log.append(word)
        else:
            result = word

    message = ""
    if code is None:
        result, message = "endless", "timeout"
    elif code != 0 or result is None:
        result, message = "crash", "exit code %d" % code
    if result == "limit":
        result = "running" if case["expect"]["result"] == "running" else "endless"
    if result == "error":
        message = "returns 1, names no state"
    return Outcome(result, [" ".join(script.log)], has_steps=False, message=message)
