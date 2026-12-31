"""
File: traces.py
Created Date: Wednesday, December 23rd 2026, 5:10:00 pm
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

"""Compare the trace files of a target with those of the model ("The trace of a run", T1 to T12).

    python3 conformance/traces.py reference          the model, with the lines written by hand in scenarios/
    python3 conformance/traces.py cs                 the C library
    python3 conformance/traces.py python             the Python package
    python3 conformance/traces.py cs -v trace_stop   only some cases or scenarios, with the whole files

Each case that loads is run three times: in a large room, without grouping, and in a room so small that steps are lost. Each
scenario is run in the room that it asks for. The file must be the one of the model, byte for byte, once the date and the times are
replaced by a mark. Exits with 1 when a file differs.
"""

import argparse
import importlib
import re
import sys

sys.dont_write_bytecode = True

from reference.model import LoadError, StrictJSON
from run import TARGETS, load_cases

ROOMS = [(1000, True), (1000, False), (5, True)]
DATE = re.compile(rb'"date": "\d{4}-\d\d-\d\dT\d\d:\d\d:\d\dZ"')
TIME = re.compile(rb'(?<=[{ ]"t": )\d+|(?<="last": )\d+|(?<="shortest": )\d+|(?<="longest": )\d+')


def hide_times(content):
    """Put a mark in the place of the date and of the times.

    Args:
        content (bytes): content of a trace file

    Returns:
        bytes: the same, with marks

    """
    return TIME.sub(b"*", DATE.sub(b'"date": "*"', content, count=1))


def find_wrong_line(content, wanted):
    """Find the first line that differs.

    Args:
        content (bytes): content of a trace file, with marks
        wanted (bytes): content expected, with marks

    Returns:
        str: explanation, or None when nothing differs

    """
    if content == wanted:
        return None
    lines, wanted_lines = content.split(b"\n"), wanted.split(b"\n")
    number = 0
    while number < min(len(lines), len(wanted_lines)) and lines[number] == wanted_lines[number]:
        number += 1
    texts = [some[number].decode("utf-8", "replace") if number < len(some) else "the end" for some in (lines, wanted_lines)]
    return "line %d is %s\n      instead of %s" % (number + 1, texts[0], texts[1])


def find_wrong_times(content):
    """Check what the marks hide: strict JSON, and times that agree with each other.

    Args:
        content (bytes): content of a trace file

    Returns:
        str: explanation, or None when nothing is wrong

    """
    now = 0
    for number, text in enumerate(content.decode("utf-8").splitlines()[1:], 2):
        try:
            line = StrictJSON(text).read()
        except LoadError as error:
            return "line %d: %s" % (number, error)
        gaps = line.get("count", 1) - 1
        last = line.get("last", line["t"])
        is_ordered = now <= line["t"] <= last
        if not is_ordered or not line.get("shortest", 0) * gaps <= last - line["t"] <= line.get("longest", 0) * gaps:
            return "line %d: the times do not agree: %s" % (number, text)
        now = last
    return None


def check_expectations(case, content):
    """Compare the file of a scenario with the lines written by hand.

    Args:
        case (dict): scenario, as read from its file
        content (bytes): content of the trace file, with marks

    Returns:
        str: explanation, or None when nothing differs

    """
    expect = case["expect"]
    lines = content.decode("utf-8").splitlines()
    if "first" in expect and lines[0] != expect["first"]:
        return "the first line is %s\n      instead of %s" % (lines[0], expect["first"])
    if '"lost": %d,' % expect["lost"] not in lines[0]:
        return "%d steps should be lost: %s" % (expect["lost"], lines[0])
    return find_wrong_line("\n".join(lines[1:]).encode(), "\n".join(expect["steps"]).encode())


def check(target, reference, case, room):
    """Run a case on a target and on the model, and compare the files.

    Args:
        target (module): target, from the folder targets
        reference (module): target of the model
        case (dict): case or scenario, as read from its file
        room (tuple): size and grouping

    Returns:
        tuple: explanation, or None when the files are the same; and the two files

    """
    outcome = target.run(case, trace=room)
    wanted = reference.run(case, trace=room).saved
    if outcome.saved is None or not DATE.search(outcome.saved):
        return "no trace: %s %s" % (outcome.result, outcome.message), outcome.saved, wanted

    content = hide_times(outcome.saved)
    problem = find_wrong_line(content, hide_times(wanted)) or find_wrong_times(outcome.saved)
    if not problem and "trace" in case:
        problem = check_expectations(case, content)
    return problem, outcome.saved, wanted


def main():
    """Run what the command line asks for.

    Returns:
        int: 1 if a file differs, 0 otherwise

    """
    parser = argparse.ArgumentParser(description="Compare the trace files of a target with those of the model.")
    parser.add_argument("target", choices=TARGETS)
    parser.add_argument("cases", nargs="*", help="only the cases and the scenarios whose name starts like this")
    parser.add_argument("-v", "--verbose", action="store_true", help="show the files that differ")
    options = parser.parse_args()

    runs = [(case, room) for case in load_cases(options.cases) if case["expect"]["result"] != "refused" for room in ROOMS]
    runs += [(case, (case["trace"]["size"], case["trace"]["grouped"])) for case in load_cases(options.cases, "scenarios")]
    if not runs:
        sys.exit("no such case")

    reference = importlib.import_module("targets.reference")
    target = importlib.import_module("targets." + options.target)
    reason = target.prepare(options)
    if reason:
        print("target %s skipped: %s" % (options.target, reason))
        return 0

    failure_count = 0
    try:
        for case, room in runs:
            problem, content, wanted = check(target, reference, case, room)
            if problem:
                failure_count += 1
                print("%s, room for %d, %s: %s" % (case["name"], room[0], "grouped" if room[1] else "not grouped", problem))
            if problem and options.verbose:
                print("--- %s\n%s--- the model\n%s" % (options.target, (content or b"").decode("utf-8", "replace"), wanted.decode("utf-8")))
    finally:
        target.close()

    print("%s: %d traces of %d cases and scenarios, %d different" % (options.target, len(runs), len({case["name"] for case, _ in runs}), failure_count))
    return 1 if failure_count else 0


if __name__ == "__main__":
    sys.exit(main())
