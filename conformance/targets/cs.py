"""
File: cs.py
Created Date: Tuesday, December 22nd 2026, 3:41:28 pm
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

"""Target `cs`: the C library of this repository, through cs_harness.c.

The library is compiled from its sources in a temporary folder. Each case is
written as a CorState file and loaded with cs_load_json_file. Its actions and
evaluations are renamed cs_action<n> and cs_evaluation<n>, the functions of the
harness, because the loader looks them up by their symbols (B13). A name that the case declares
missing is kept, so that nothing answers to it, and so is one that is not the
name of a function. The names are put back in the message of an error.
"""

import glob
import json
import os
import re
import shutil
import subprocess
import tempfile

from .common import RESTART, Outcome, Script, file_content

HERE = os.path.dirname(os.path.abspath(__file__))
LIBRARY = os.path.join(os.path.dirname(os.path.dirname(HERE)), "project", "cs")
TIMEOUT = 5  # seconds

folder = None  # temporary folder of the harness and of the machines


def prepare(options):
    """Compile the library and the harness.

    Args:
        options (argparse.Namespace): options of the command line

    Returns:
        str: why the target cannot be used, or None

    """
    global folder
    compiler = shutil.which("cc") or shutil.which("gcc")
    if not compiler:
        return "no C compiler"

    folder = tempfile.TemporaryDirectory()
    sources = sorted(glob.glob(os.path.join(LIBRARY, "src", "**", "*.c"), recursive=True))
    command = [compiler, "-std=c11", "-D_POSIX_C_SOURCE=200809L", "-w", "-rdynamic", "-DENABLE_LOCALES"]
    command += ["-I" + os.path.join(LIBRARY, "include"), "-I" + os.path.join(LIBRARY, "src")]
    command += ["-o", os.path.join(folder.name, "harness"), os.path.join(HERE, "cs_harness.c")] + sources + ["-ldl", "-lpthread"]
    result = subprocess.run(command, capture_output=True, text=True)
    if result.returncode:
        return "the library does not compile:\n" + result.stderr
    return None


def close():
    """Remove the temporary folder."""
    if folder:
        folder.cleanup()


def run(case, trace=None):
    """Run a case on the library.

    Args:
        case (dict): case, as read from its file
        trace (tuple, optional): size and grouping of the trace to record. Defaults to None, no trace.

    Returns:
        Outcome: what it did

    """
    machine = case["StateMachine"]
    actions = list({s["action"]: None for s in machine["State"].values()})
    evaluations = list({t["evaluation"]: None for t in machine["Transition"].values()})
    path = os.path.join(folder.name, "machine.json")
    write_machine(path, case, actions, evaluations)

    lines = []
    for name in evaluations:
        answers = [int(answer) for answer in case.get("answers", {}).get(name, [True])]
        lines.append(" ".join(str(number) for number in [len(answers)] + answers))
    command = [os.path.join(folder.name, "harness"), path, str(int(case.get("strict", False)))]
    command += [str(case.get("starts", 1)), str(case.get("steps", 0)), find_stop(case, actions, evaluations)]
    trace_path = os.path.join(folder.name, "machine.trace.jsonl")
    if os.path.exists(trace_path):
        os.remove(trace_path)
    if trace:
        command += [trace_path, str(trace[0]), str(int(trace[1]))]
    try:
        process = subprocess.run(command, input="\n".join(lines), capture_output=True, text=True, timeout=TIMEOUT)
    except subprocess.TimeoutExpired:
        return Outcome("endless", message="timeout")
    if process.returncode:
        return Outcome("crash", message="exit code %d" % process.returncode)
    outcome = read_output(process.stdout, case, actions, evaluations)
    if os.path.exists(trace_path):
        with open(trace_path, "rb") as file:
            outcome.saved = file.read()
    return outcome


def find_stop(case, actions, evaluations):
    """Say which function of the harness requests a stop.

    Args:
        case (dict): case, as read from its file
        actions (list): names of the actions, in the order of their numbers
        evaluations (list): names of the evaluations, in the order of their numbers

    Returns:
        str: A or E, then the number of the function; - for none

    """
    for letter, names in (("A", actions), ("E", evaluations)):
        if case.get("stopIn") in names:
            return "%s%d" % (letter, names.index(case["stopIn"]))
    return "-"


def write_machine(path, case, actions, evaluations):
    """Write the machine of a case as a CorState file.

    Args:
        path (str): path of the file
        case (dict): case, as read from its file
        actions (list): names of the actions, in the order of their numbers
        evaluations (list): names of the evaluations, in the order of their numbers

    """
    numbers = {}
    for names, prefix in [(evaluations, "cs_evaluation"), (actions, "cs_action")]:
        for name in names:
            if name not in case.get("missing", []) and re.fullmatch("[A-Za-z_][A-Za-z0-9_]*", name):
                numbers[name] = "%s%d" % (prefix, names.index(name))

    if "text" in case:
        content = file_content(case)
        for name, number in numbers.items():
            for key in ("action", "evaluation"):
                content = content.replace(b'"%s": "%s"' % (key.encode(), name.encode()), b'"%s": "%s"' % (key.encode(), number.encode()))
        with open(path, "wb") as file:
            file.write(content)
        return

    machine = {"Variable": {}, "State": {}, "Transition": {}}
    for part, key in [("State", "action"), ("Transition", "evaluation")]:
        for name, item in case["StateMachine"][part].items():
            machine[part][name] = dict(item, **{key: numbers.get(item[key], item[key])})
    with open(path, "w") as file:
        json.dump({"SM": {"path": ["machine.h", "machine.c"], "StateMachine": machine}}, file)


def read_output(output, case, actions, evaluations):
    """Turn the output of the harness into an outcome, with the names of the case.

    Args:
        output (str): standard output of the harness
        case (dict): case, as read from its file
        actions (list): names of the actions, in the order of their numbers
        evaluations (list): names of the evaluations, in the order of their numbers

    Returns:
        Outcome: what the library did

    """
    script = Script(case, 10**6)
    trace, result, blocked, code = [], "crash", None, None
    events, _, message = output.partition("message\n")
    for line in events.splitlines():
        word, _, number = line.partition(" ")
        if word == "E":
            script.evaluate(evaluations[int(number)])
        elif word == "A":
            script.act(actions[int(number)])
        elif word == "step":
            if script.log:
                trace.append(" ".join(script.log))
            script.log.clear()
        elif word == RESTART:
            trace.append(RESTART)
        elif word == "blocked":
            blocked = int(number) if int(number) >= 0 else None
        elif word == "code":
            code = int(number)
        else:
            result = word
    message = re.sub(r"(?<![A-Za-z0-9])cs_action(\d+)\b", lambda found: actions[int(found.group(1))], message)
    message = re.sub(r"(?<![A-Za-z0-9])cs_evaluation(\d+)\b", lambda found: evaluations[int(found.group(1))], message)
    return Outcome(result, trace, blocked=blocked, message=message, code=code)
