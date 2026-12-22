"""
File: codes.py
Created Date: Tuesday, December 22nd 2026, 9:24:57 pm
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

"""Compare the error codes of the C and of the Python version.

    python3 conformance/codes.py        every case that is refused, or that ends with an error
    python3 conformance/codes.py b14    only some cases

First the two lists of codes are compared: error.h and ErrorCode. Then each case is run on both versions, and their codes are
printed side by side. Exits with 1 when a number differs. The messages are not compared, as each version has its own words.
"""

import argparse
import importlib
import os
import re
import sys

sys.dont_write_bytecode = True

from run import HERE, loadCases

ERROR_HEADER = os.path.join(os.path.dirname(HERE), "project", "cs", "include", "corstate", "error.h")

# The codes that one version has alone, on purpose. C allocates memory, and wants a machine built by hand to be checked before it
# runs. Python imports a file of the user, and its functions can raise exceptions (B22). No case can give one of them.
ONLY_IN_C = {"NO_MEMORY", "NOT_CHECKED"}
ONLY_IN_PYTHON = {"MODULE_NOT_IMPORTED", "EXCEPTION"}


def readCodesOfC():
    """Read the codes of the C version.

    Returns:
        dict: number by name, without the prefix CS_ERR_

    """
    with open(ERROR_HEADER, encoding="utf-8") as file:
        return {name: int(number, 16) for name, number in re.findall(r"^#define CS_ERR_(\w+) (0x[0-9A-Fa-f]+)", file.read(), re.MULTILINE)}


def compareLists(codesOfC, codesOfPython):
    """Compare the two lists of codes.

    Args:
        codesOfC (dict): number by name
        codesOfPython (dict): number by name

    Returns:
        list: differences, one sentence for each

    """
    differences = []
    for name in sorted(set(codesOfC) | set(codesOfPython)):
        wanted = "C" if name in ONLY_IN_C else "Python" if name in ONLY_IN_PYTHON else "both"
        found = "both" if name in codesOfC and name in codesOfPython else "C" if name in codesOfC else "Python"
        if found != wanted:
            differences.append(f"{name} is in {found}, and should be in {wanted}")
        elif found == "both" and codesOfC[name] != codesOfPython[name]:
            differences.append(f"{name} is {codesOfC[name]:#x} in C and {codesOfPython[name]:#x} in Python")
    shared = set(codesOfC.values()) & {codesOfPython[name] for name in ONLY_IN_PYTHON & set(codesOfPython)}
    return differences + [f"{number:#x} is a code of Python only, and C uses its number" for number in sorted(shared)]


def compareCases(cases, targets, names):
    """Run the cases on both versions, and print the codes of those that are refused or that end with an error.

    Args:
        cases (list): cases to run
        targets (list): targets of C and of Python
        names (dict): name by number

    Returns:
        tuple: number of cases printed, number of differences

    """
    count, differences = 0, 0
    for case in cases:
        outcomes = [target.run(case) for target in targets]
        if case["expect"]["result"] not in ("refused", "error") and not any(outcome.code for outcome in outcomes):
            continue
        texts = [f"{outcome.code:#x} {names.get(outcome.code, '?')}" if outcome.code is not None else outcome.result for outcome in outcomes]
        isDifferent = outcomes[0].code is None or outcomes[0].code != outcomes[1].code
        count += 1
        differences += isDifferent
        print(f"{'DIFFERENT' if isDifferent else 'same':<10}{case['name']:<46}{texts[0]:<28}{texts[1]}")
    return count, differences


def main():
    """Run what the command line asks for.

    Returns:
        int: 1 if a code differs, 0 otherwise

    """
    parser = argparse.ArgumentParser(description="Compare the error codes of the C and of the Python version.")
    parser.add_argument("cases", nargs="*", help="only the cases whose name starts like this")
    options = parser.parse_args()

    cases = loadCases(options.cases)
    if not cases:
        sys.exit("no such case")
    targets = [importlib.import_module("targets." + name) for name in ("cs", "python")]
    for target in targets:
        reason = target.prepare(options)
        if reason:
            sys.exit(f"{target.__name__}: {reason}")

    codesOfC = readCodesOfC()
    codesOfPython = {code.name: int(code) for code in importlib.import_module("CorState").ErrorCode}
    listDifferences = compareLists(codesOfC, codesOfPython)
    try:
        print(f"{'':<10}{'case':<46}{'C':<28}Python")
        count, differences = compareCases(cases, targets, {number: name for name, number in {**codesOfC, **codesOfPython}.items()})
    finally:
        for target in targets:
            target.close()

    for difference in listDifferences:
        print("DIFFERENT " + difference)
    print(f"only in C: {', '.join(sorted(ONLY_IN_C))}; only in Python: {', '.join(sorted(ONLY_IN_PYTHON))}")
    print(f"{len(codesOfC)} codes in C, {len(codesOfPython)} in Python, {len(listDifferences)} differences; {count} cases, {differences} differences")
    return 1 if differences or listDifferences else 0


if __name__ == "__main__":
    sys.exit(main())
