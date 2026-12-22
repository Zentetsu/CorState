"""
File: today.py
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

"""What cannot be said to the current versions, written before docs/BEHAVIOR.md."""

from reference.model import LoadError, Machine

from .common import Script


def inexpressible(case):
    """Say why a case has no meaning for the current versions.

    `parent` and `strict` are simply not given: the current versions accept the
    same machine without `parent`, and always require exactly one final
    transition. Only a machine whose single mistake is in its `parent` keys has
    nothing left to test.

    Args:
        case (dict): case, as read from its file

    Returns:
        str: reason, or None if the case can be run

    """
    machine = case["StateMachine"]
    if "text" in case:
        return "no rule about the text of a file"
    if any("encapsulation" not in s for s in machine["State"].values()):
        return "`encapsulation` cannot be left out"
    if any("interrupt" in t for t in machine["Transition"].values()):
        return "no `interrupt` key"
    if "steps" in case and case["expect"]["result"] != "running":
        return "no step function"

    has_parents = any("parent" in s for s in machine["State"].values())
    if case["expect"]["result"] == "refused" and has_parents:
        states = {
            name: {key: value for key, value in state.items() if key != "parent"}
            for name, state in machine["State"].items()
        }
        without = {"State": states, "Transition": machine["Transition"]}
        try:
            Machine(without, Script(case, 0).functions, case.get("strict", False))
            return "no `parent` key"
        except LoadError:
            pass
    return None
