#!/usr/bin/env python3
"""
File: run.py
Created Date: Tuesday, December 22nd 2026, 2:16:04 pm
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

"""Run the conformance cases of CorState. See README.md.

    python3 conformance/run.py reference          the model of docs/BEHAVIOR.md
    python3 conformance/run.py cs                 the C library of this repository
    python3 conformance/run.py python             today's Python package
    python3 conformance/run.py c                  today's C version
    python3 conformance/run.py baseline           python and c, rule by rule
    python3 conformance/run.py python -v b9 d2    only some cases, with the traces
"""

import sys

sys.dont_write_bytecode = True  # keep the repository clean

import argparse
import importlib
import json
import os
import random

HERE = os.path.dirname(os.path.abspath(__file__))
TARGETS = ["reference", "cs", "python", "c"]
SHUFFLES = 30

# Verdicts, from the best to the worst. Only the first two are not failures.
PASS = "pass"
INEXPRESSIBLE = "not expressible"
REPORT = "bad error report"  # the right calls and an error, but not reported as D1 asks
CALLS = "wrong calls"  # the right actions and result, but other evaluation calls (B5)
LUCK = "luck"  # one of the above, but different or crash with an equivalent file order
DIFFERENT = "different"  # other actions, or another result
CRASH = "crash"
VERDICTS = [PASS, INEXPRESSIBLE, REPORT, CALLS, LUCK, DIFFERENT, CRASH]


# ------------------------------------------------------------------- one case


def judge(case, outcome):
    """Compare what a target did with what the case expects.

    Args:
        case (dict): case, as read from its file
        outcome (Outcome): what the target did

    Returns:
        str: verdict

    """
    expect = case["expect"]
    if outcome.result == "inexpressible":
        return INEXPRESSIBLE
    if outcome.result == "crash":
        return CRASH
    if outcome.result != expect["result"]:
        return DIFFERENT
    if expect["result"] == "refused":
        named = all(text in outcome.message for text in expect.get("mentions", []))
        return PASS if named else DIFFERENT

    expected = " ".join(expect["trace"]).split()
    got = " ".join(outcome.trace).split()
    if actions(got) != actions(expected):
        return DIFFERENT
    if got != expected or (outcome.has_steps and outcome.trace != expect["trace"]):
        return CALLS
    if expect["result"] == "error":
        named = all(text in outcome.message for text in expect.get("mentions", []))
        if not outcome.reported or outcome.blocked != expect["blocked"] or not named:
            return REPORT
    return PASS


def actions(tokens):
    """Keep only the actions of a trace.

    Args:
        tokens (list): calls, as written in a trace

    Returns:
        list: actions

    """
    return [token for token in tokens if "=" not in token]


def shuffled(case):
    """Yield the same machine in other file orders that must not change anything.

    File order only matters between transitions tried together: same id_in, same
    kind. Everything else can be interleaved freely. A target that passes in one
    order only passes by luck.

    Args:
        case (dict): case, as read from its file

    Yields:
        dict: the case with another file order

    """
    transitions = case["StateMachine"]["Transition"]
    groups = {}
    for name, t in transitions.items():
        groups.setdefault((t["id_in"], bool(t.get("interrupt"))), []).append(name)

    orders = [[name for group in reversed(list(groups.values())) for name in group]]
    generator = random.Random(case["name"])
    for _ in range(SHUFFLES):
        slots = [group for group, names in groups.items() for _ in names]
        generator.shuffle(slots)
        queues = {group: iter(names) for group, names in groups.items()}
        orders.append([next(queues[group]) for group in slots])

    for order in {tuple(order): None for order in orders}:
        machine = dict(case["StateMachine"], Transition={n: transitions[n] for n in order})
        yield dict(case, StateMachine=machine)


def check(target, case):
    """Run a case on a target, then in other file orders if it passes.

    Args:
        target (module): target, from the folder targets
        case (dict): case, as read from its file

    Returns:
        tuple: verdict, outcome, and the case that was run (the original, or the file order that shows the luck)

    """
    outcome = target.run(case)
    verdict, worst = judge(case, outcome), (outcome, case)
    if verdict in (PASS, REPORT, CALLS):
        for other in shuffled(case):
            other_outcome = target.run(other)
            other_verdict = judge(other, other_outcome)
            if other_verdict in (DIFFERENT, CRASH):
                return LUCK, other_outcome, other
            if VERDICTS.index(other_verdict) > VERDICTS.index(verdict):
                verdict, worst = other_verdict, (other_outcome, other)
    return (verdict,) + worst


# ------------------------------------------------------------------- printing


def explain(case, verdict, outcome):
    """Say in a few words why a case does not pass.

    Wrong actions matter more than extra calls, so they are shown first.

    Args:
        case (dict): case, as read from its file
        verdict (str): verdict of the case
        outcome (Outcome): what the target did

    Returns:
        str: explanation

    """
    expect = case["expect"]
    if verdict == INEXPRESSIBLE:
        return outcome.message
    if verdict == REPORT:
        return outcome.message or "the error names %s, not %s" % (outcome.blocked, expect["blocked"])

    text = outcome.result
    if outcome.message:
        text += " (%s)" % outcome.message
    if expect["result"] == "refused":
        if outcome.result == "refused":
            return text + ", but the message must mention " + ", ".join(expect["mentions"])
        return "not refused: " + text

    expected = " ".join(expect["trace"]).split()
    got = " ".join(outcome.trace).split()
    kind = "call"
    if actions(got) != actions(expected):
        expected, got, kind = actions(expected), actions(got), "action"
    for i, token in enumerate(expected + ["the end"]):
        actual = got[i] if i < len(got) else "the end"
        if actual != token or token == "the end":
            if actual == token:
                return "right actions, then %s instead of %s" % (text, expect["result"])
            return "%s %d is %s instead of %s, then %s" % (kind, i + 1, actual, token, text)


def show_traces(case, ran, outcome):
    """Print the expected trace and the trace of the target.

    Args:
        case (dict): case, as read from its file
        ran (dict): case that was run, maybe with another file order
        outcome (Outcome): what the target did

    """
    if ran is not case:
        print("      file order: " + " ".join(ran["StateMachine"]["Transition"]))
    print("      expected: %s" % case["expect"]["result"])
    for line in case["expect"].get("trace", []):
        print("        " + line)
    print("      got: %s" % outcome.result)
    for line in outcome.trace:
        print("        " + line)


def run_cases(name, cases, options):
    """Run cases on a target and print one line per case.

    Args:
        name (str): name of the target
        cases (list): cases to run
        options (argparse.Namespace): options of the command line

    Returns:
        dict: verdict and explanation by case name, or None if the target is skipped

    """
    target = importlib.import_module("targets." + name)
    reason = target.prepare(options)
    if reason:
        print("target %s skipped: %s" % (name, reason))
        return None

    results = {}
    try:
        for case in cases:
            verdict, outcome, ran = check(target, case)
            results[case["name"]] = (verdict, explain(case, verdict, outcome) if verdict != PASS else "")
            if not options.quiet:
                line = "%-16s %-40s %s" % (verdict, case["name"], results[case["name"]][1])
                print(line.rstrip())
                if options.verbose and verdict not in (PASS, INEXPRESSIBLE):
                    show_traces(case, ran, outcome)
    finally:
        target.close()

    count = {v: sum(1 for r, _ in results.values() if r == v) for v in VERDICTS}
    print("%s: %d cases, " % (name, len(cases)) + ", ".join("%d %s" % (count[v], v) for v in VERDICTS if count[v]))
    return results


# ------------------------------------------------------------------- baseline


def size(case):
    """Measure a case, to find the shortest one.

    Args:
        case (dict): case, as read from its file

    Returns:
        int: number of transitions and expected calls

    """
    calls = " ".join(case["expect"].get("trace", [])).split()
    return len(case["StateMachine"]["Transition"]) + len(calls)


def baseline(names, cases, options):
    """Print the verdicts of several targets, rule by rule, each with its shortest failure.

    A bad error report is the business of D1: elsewhere, it is shown last.

    Args:
        names (list): names of the targets
        cases (list): cases to run
        options (argparse.Namespace): options of the command line

    """
    options.quiet = True
    results = {name: run_cases(name, cases, options) for name in names}
    rules = sorted({rule for case in cases for rule in case["checks"]}, key=rule_order)

    for name in names:
        if results[name] is None:
            continue
        print("\n%s\n%-12s %5s  %s" % (name, "rule", "cases", "verdicts"))
        for rule in rules:
            own = sorted((case for case in cases if rule in case["checks"]), key=size)
            verdicts = [(results[name][case["name"]], case["name"]) for case in own]
            counts = ["%d %s" % (sum(v == w for (v, _), _ in verdicts), w) for w in VERDICTS]
            print("%-12s %5d  %s" % (rule, len(own), ", ".join(c for c in counts if c[:2] != "0 ")))

            failures = [f for f in verdicts if f[0][0] not in (PASS, INEXPRESSIBLE, REPORT)]
            failures += [f for f in verdicts if f[0][0] == REPORT]
            if rule == "D1":
                failures = [f for f in verdicts if f[0][0] not in (PASS, INEXPRESSIBLE)]
            if failures:
                (verdict, why), case_name = failures[0]
                print("%20s%s: %s, %s" % ("", case_name, verdict, why))


def rule_order(rule):
    """Give the place of a rule in the report: D1 to D3, B1 to B20, then the sections.

    Args:
        rule (str): rule or section of docs/BEHAVIOR.md

    Returns:
        tuple: sorting key

    """
    if rule[0] in "DB" and rule[1:].isdigit():
        return ("DB".index(rule[0]), int(rule[1:]))
    return (2, 0)


# ------------------------------------------------------------------- main


def load_cases(prefixes):
    """Read the cases.

    Args:
        prefixes (list): starts of the wanted names, or an empty list for all

    Returns:
        list: cases, sorted by name

    """
    cases = []
    folder = os.path.join(HERE, "cases")
    for file_name in sorted(os.listdir(folder)):
        with open(os.path.join(folder, file_name)) as file:
            case = json.load(file)
        if case["name"] + ".json" != file_name:
            sys.exit("%s: the name in the case is %s" % (file_name, case["name"]))
        if not prefixes or any(case["name"].startswith(p) for p in prefixes):
            cases.append(case)
    return cases


def main():
    """Run what the command line asks for.

    Returns:
        int: 1 if a case fails, 0 otherwise

    """
    parser = argparse.ArgumentParser(description="Run the conformance cases of CorState.")
    parser.add_argument("target", choices=TARGETS + ["baseline"])
    parser.add_argument("cases", nargs="*", help="only the cases whose name starts like this")
    parser.add_argument("-v", "--verbose", action="store_true", help="show the traces of the failures")
    parser.add_argument(
        "--c-tree",
        default=os.environ.get("CORSTATE_C_TREE"),
        help="built copy of the C branch (or set CORSTATE_C_TREE)",
    )
    options = parser.parse_args()
    options.quiet = False

    cases = load_cases(options.cases)
    if not cases:
        sys.exit("no such case")
    if options.target == "baseline":
        baseline(["python", "c"], cases, options)
        return 0
    results = run_cases(options.target, cases, options)
    if results is None:
        return 0
    return 1 if any(v not in (PASS, INEXPRESSIBLE) for v, _ in results.values()) else 0


if __name__ == "__main__":
    sys.exit(main())
