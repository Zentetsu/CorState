"""
File: model.py
Created Date: Tuesday, December 22nd 2026, 2:24:26 pm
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

"""docs/BEHAVIOR.md, made executable.

This is test tooling: a plain transcription of the document, used to check the
expectations of the cases. It is not the runtime and does not use the CorState
package. Rule names (D1, B8...) refer to docs/BEHAVIOR.md.
"""

import json
import re

INF = "inf"
MAX_ID = 2147483646


class LoadError(Exception):
    """The machine is refused when loading."""


def read(content):
    """Read a file, and refuse what no file may contain (File format).

    Args:
        content (bytes): content of the file

    Returns:
        dict: content of SM.StateMachine

    """
    try:
        text = content.decode("utf-8")
    except UnicodeDecodeError:
        raise LoadError("the file is not valid UTF-8")

    without_escaped_backslashes = text.replace("\\\\", "")
    if "\0" in text or "\\u0000" in without_escaped_backslashes:
        raise LoadError("the file contains a NUL character")

    try:
        return json.loads(text, object_pairs_hook=_read_object)["SM"]["StateMachine"]
    except json.JSONDecodeError as error:
        raise LoadError("the file is not JSON: %s" % error)


def _read_object(pairs):
    """Make an object, whose keys must all be different.

    Args:
        pairs (list): keys and values, in file order

    Returns:
        dict: object

    """
    keys = [key for key, _ in pairs]
    for key in keys:
        if keys.count(key) > 1:
            raise LoadError("the key %s appears twice in the same object" % key)
    return dict(pairs)


class Machine:
    """One machine."""

    def __init__(self, data, functions, strict=False):
        """Class constructor. Refuses the machine if it breaks a rule.

        Args:
            data (dict): content of SM.StateMachine
            functions (dict): functions by name, for the actions and the evaluations
            strict (bool, optional): D3, exactly one final transition. Defaults to False.

        """
        self.states = [self._read_values(s) for s in data["State"].values()]
        self.transitions = [self._read_values(t) for t in data["Transition"].values()]
        self.functions = functions
        self.names = {s["id"]: name for name, s in zip(data["State"], self.states)}
        self.has_parent_keys = any("parent" in s for s in self.states)

        self._check_values()
        self._check_ids()
        self._check_ends(strict)
        self._check_interrupts()
        self._check_functions()
        self.by_id = {s["id"]: s for s in self.states}
        self.parent = self._find_parents()
        self._check_parents()
        self._check_exits()

        self.restart()

    # --------------------------------------------------------- values (File format)

    def _read_values(self, item):
        """Read a state or a transition: the optional keys left out, and the IDs written 1.0.

        Args:
            item (dict): state or transition

        Returns:
            dict: the same, where every whole number is an int

        """
        values = dict({"encapsulation": False, "interrupt": False}, **item)
        for key, value in values.items():
            if type(value) is float and value.is_integer():
                values[key] = int(value)
        return values

    def _check_values(self):
        """Check the values of the optional keys, and the names of the functions."""
        for item in self.states + self.transitions:
            for key in ("encapsulation", "interrupt"):
                if item[key] is not True and item[key] is not False:
                    raise LoadError("the %s of %s is neither true nor false" % (key, item["id"]))

        for s in self.states:
            if "parent" in s and not self._is_id(s["parent"]):
                raise LoadError("the parent of state %s is not an ID" % s["id"])

        actions = {s["action"] for s in self.states}
        evaluations = {t["evaluation"] for t in self.transitions}
        for name in actions | evaluations:
            if not re.fullmatch("[A-Za-z_][A-Za-z0-9_]*", name):
                raise LoadError("%s is not a function name" % name)
        if actions & evaluations:
            raise LoadError("used as an action and as an evaluation: " + ", ".join(actions & evaluations))

    def _is_id(self, value):
        """Check whether a value is an ID: a whole number from 0 to 2147483646.

        Args:
            value (object): value

        Returns:
            bool: whether it is an ID

        """
        return type(value) is int and 0 <= value <= MAX_ID

    # ---------------------------------------------------------- loading (B13, B14)

    def _check_ids(self):
        """Check the IDs and the states that the transitions use (B14)."""
        for item in self.states + self.transitions:
            if not self._is_id(item["id"]):
                raise LoadError("%s is not an ID: use whole numbers from 0 to %d" % (item["id"], MAX_ID))

        ids = [s["id"] for s in self.states]
        if len(set(ids)) != len(ids):
            raise LoadError("two states share an ID")

        transition_ids = [t["id"] for t in self.transitions]
        if len(set(transition_ids)) != len(transition_ids):
            raise LoadError("two transitions share an ID")

        for s in self.states:
            if s["id"] == 0 and s["encapsulation"]:
                raise LoadError("the encapsulating state %s has ID 0" % s["action"])

        for t in self.transitions:
            for end in (t["id_in"], t["id_out"]):
                if end != INF and (type(end) is not int or abs(end) not in ids):
                    raise LoadError("transition %s uses the unknown state %s" % (t["id"], end))

    def _check_ends(self, strict):
        """Check the initial and the final transitions (B14, D3).

        Args:
            strict (bool): whether there must be exactly one final transition

        """
        initial = [t for t in self.transitions if t["id_in"] == INF]
        if len(initial) != 1:
            raise LoadError("%d initial transitions instead of one" % len(initial))

        final = [t for t in self.transitions if t["id_out"] == INF]
        if strict and len(final) != 1:
            raise LoadError("strict: %d final transitions instead of one" % len(final))

    def _check_interrupts(self):
        """Check that each interrupt leaves an encapsulating state (B14)."""
        encapsulating = [s["id"] for s in self.states if s["encapsulation"]]
        for t in self.transitions:
            if t.get("interrupt") and t["id_in"] not in encapsulating:
                raise LoadError(
                    "transition %s is an interrupt but does not leave an encapsulating state" % t["id"]
                )

    def _check_functions(self):
        """Check that every action and evaluation exists (B13)."""
        names = [s["action"] for s in self.states] + [t["evaluation"] for t in self.transitions]
        missing = [name for name in names if name not in self.functions]
        if missing:
            raise LoadError("missing functions: " + ", ".join(missing))

    # --------------------------------------------------------- parents (File format)

    def _reading_error(self, text):
        """Make an error that may come from how a file without parent keys was read.

        Args:
            text (str): message of the error

        Returns:
            LoadError: error, which suggests the parent keys if the file has none

        """
        if not self.has_parent_keys:
            text += "; this file has no `parent` keys and may not be read as it was drawn: add them"
        return LoadError(text)

    def _find_parents(self):
        """Find the state that directly contains each state.

        Without any parent key, the transitions are followed from the start of each level.

        Returns:
            dict: ID of the container by state ID, None at the top level

        """
        if self.has_parent_keys:
            return {s["id"]: s.get("parent") for s in self.states}

        parent = {}
        for t in self.transitions:
            if t["id_in"] == INF:
                self._follow(t["id_out"], None, parent)
            elif t["id_in"] < 0:
                self._follow(t["id_out"], -t["id_in"], parent)
        return {s["id"]: parent.get(s["id"]) for s in self.states}

    def _follow(self, state, level, parent):
        """Put a state, and every state reached from it, in a level.

        Args:
            state (Union[int, str]): end of a transition
            level (int): ID of the container, None for the top level
            parent (dict): containers found so far, completed

        """
        if state == INF or state < 0:
            return
        if state in parent:
            if parent[state] != level:
                raise self._reading_error("state %s is reached at two levels" % state)
            return
        parent[state] = level
        for t in self.transitions:
            if t["id_in"] == state:
                self._follow(t["id_out"], level, parent)

    def _check_parents(self):
        """Check that the parents agree with the encapsulation and form no loop (B14)."""
        encapsulating = {s["id"] for s in self.states if s["encapsulation"]}
        if self.has_parent_keys:
            containers = {p for p in self.parent.values() if p is not None}
        else:
            containers = {-t["id_in"] for t in self.transitions if t["id_in"] != INF and t["id_in"] < 0}
        if containers - encapsulating:
            raise LoadError("states %s contain others but are not encapsulating" % sorted(containers - encapsulating))
        if encapsulating - containers:
            raise self._reading_error("states %s are encapsulating but empty" % sorted(encapsulating - containers))

        for state in self.parent:
            seen = [state]
            while self.parent[seen[-1]] is not None:
                if self.parent[seen[-1]] in seen:
                    raise self._reading_error("state %s contains itself" % state)
                seen.append(self.parent[seen[-1]])

    def _check_exits(self):
        """Check that -X needs an encapsulating X, and is reached from X, from inside it or from its entry."""
        for t in self.transitions:
            origin, target = t["id_in"], t["id_out"]
            for end in (origin, target):
                if end != INF and end < 0 and not self.by_id[-end]["encapsulation"]:
                    raise LoadError("transition %s uses %d but state %d is not encapsulating" % (t["id"], end, -end))
            if target != INF and target < 0:
                if origin == INF:
                    raise LoadError("the initial transition goes to %d" % target)
                if -target not in self._containers(abs(origin)) + [abs(origin)]:
                    raise self._reading_error("transition %s goes to %d from outside" % (t["id"], target))

    def _containers(self, state):
        """List the states that contain a state.

        Args:
            state (int): state ID

        Returns:
            list: state IDs, outermost first

        """
        containers = []
        while self.parent[state] is not None:
            state = self.parent[state]
            containers.insert(0, state)
        return containers

    # ------------------------------------------------- running (Exact order of a step)

    def restart(self):
        """Go back before the initial transition, whatever happened before (B15).

        active holds the active states, outermost first; the last one is S.
        situation is the one of S, if encapsulating: "just entered" or "done".
        result is the one of the last step. After an error, blocked is the ID of S, or
        None if nothing was active, and message is the text of the error.

        """
        self.active = []
        self.situation = None
        self.result = "running"
        self.blocked = None
        self.message = ""

    def step(self):
        """Run one step. Once the machine has ended, nothing more happens.

        Returns:
            str: "running", "finished" or "error"

        """
        if self.result == "running":
            self.result = self._step()
        return self.result

    def _step(self):
        """Take the first possible transition, or report that there is none (D1).

        Returns:
            str: "running", "finished" or "error"

        """
        for t in self._candidates():
            if self.functions[t["evaluation"]]():
                return self._take(t["id_out"])
        if self.active:
            self.blocked = self.active[-1]
            self.message = "state %d (%s) is blocked" % (self.blocked, self.names[self.blocked])
        else:
            self.message = "the initial transition is false"
        return "error"

    def _candidates(self):
        """List the transitions to try, in order.

        1. Nothing is active: the initial transition only.
        2. Otherwise the interrupts of every active encapsulating state, outermost first,
           except X -> -X once X is done; then the transitions of the innermost active
           state: its entries if it is just entered, or else those that start at it,
           because it is not encapsulating, or done.

        Returns:
            list: transitions

        """
        if not self.active:
            return self._starting_at(INF)

        candidates = []
        innermost = self.active[-1]
        for state in self.active:
            for t in self._starting_at(state, interrupt=True):
                already_done = state == innermost and self.situation == "done"
                if not (already_done and t["id_out"] == -state):
                    candidates.append(t)

        if self.situation == "just entered":
            candidates += self._starting_at(-innermost)
        else:
            candidates += self._starting_at(innermost)
        return candidates

    def _starting_at(self, origin, interrupt=False):
        """List the transitions that start at a place, in file order.

        Args:
            origin (Union[int, str]): id_in of the transitions
            interrupt (bool, optional): whether to list the interrupts or the others. Defaults to False.

        Returns:
            list: transitions

        """
        return [
            t
            for t in self.transitions
            if t["id_in"] == origin and bool(t.get("interrupt")) == interrupt
        ]

    def _take(self, target):
        """Take a transition.

        Args:
            target (Union[int, str]): id_out of the transition

        Returns:
            str: "running" or "finished"

        """
        if target == INF:
            self.active = []
            return "finished"

        if target < 0:
            self.active = self.active[: self.active.index(-target) + 1]
            self.situation = "done"
            return "running"

        containers = self._containers(target)
        entered = [state for state in containers if state not in self.active] + [target]
        self.active = containers + [target]
        self.situation = "just entered" if self.by_id[target]["encapsulation"] else None
        for state in entered:
            self.functions[self.by_id[state]["action"]]()
        return "running"
