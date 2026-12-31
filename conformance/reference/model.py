"""
File: model.py
Created Date: Tuesday, December 22nd 2026, 2:24:26 pm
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

"""docs/BEHAVIOR.md, made executable.

This is test tooling: a plain transcription of the document, used to check the
expectations of the cases. It is not the runtime and does not use the CorState
package. Rule names (D1, B8...) refer to docs/BEHAVIOR.md.
"""

import json
import re

INF = "inf"
MAX_ID = 2147483646
MAX_LEVEL = 64


class LoadError(Exception):
    """The machine is refused when loading."""


def read(content):
    """Read a file, and refuse what no file may contain (File format).

    Args:
        content (bytes): content of the file

    Returns:
        dict: content of SM.StateMachine

    Raises:
        LoadError: when the file is not strict JSON

    """
    try:
        text = content.decode("utf-8")
    except UnicodeDecodeError:
        raise LoadError("the file is not JSON: it is not valid UTF-8") from None
    if "\0" in text:
        raise LoadError("the file is not JSON: it contains a NUL character")

    return StrictJSON(text).read()["SM"]["StateMachine"]


class StrictJSON:
    """The grammar of RFC 8259, written here so that nothing depends on what the json module tolerates."""

    SPACE = re.compile(r"[ \t\r\n]*")
    NUMBER = re.compile(r"-?(0|[1-9][0-9]*)(\.[0-9]+)?([eE][+-]?[0-9]+)?")
    PLAIN = re.compile(r'[^"\\\x00-\x1f]+')
    UNICODE = re.compile(r"\\u([0-9a-fA-F]{4})")
    ESCAPED = {'"': '"', "\\": "\\", "/": "/", "b": "\b", "f": "\f", "n": "\n", "r": "\r", "t": "\t"}
    WORDS = {"true": True, "false": False, "null": None}

    def __init__(self, text):
        """Class constructor.

        Args:
            text (str): content of the file

        """
        self.text = text
        self.place = 0

    def read(self):
        """Read the whole text.

        Returns:
            object: its value

        Raises:
            LoadError: when something follows the value

        """
        value = self._read_value(1)
        if self._next() != "":
            raise self._error("something follows the machine")
        return value

    def _error(self, message):
        """Make an error at the current place.

        Args:
            message (str): what is wrong

        Returns:
            LoadError: error, with the line and the column

        """
        before = self.text[: self.place]
        line, column = before.count("\n") + 1, len(before) - before.rfind("\n")
        return LoadError("the file is not JSON: line %d, column %d: %s" % (line, column, message))

    def _next(self):
        """Pass over white space.

        Returns:
            str: character that follows, not passed over, or nothing at the end

        """
        self.place = self.SPACE.match(self.text, self.place).end()
        return self.text[self.place : self.place + 1]

    def _read_value(self, level):
        """Read any value.

        Args:
            level (int): how deep an object or a list is if it starts here, 1 for the whole file

        Returns:
            object: value

        Raises:
            LoadError: when it is not a value, or is too deep

        """
        first = self._next()
        if first and first in "{[":
            if level > MAX_LEVEL:
                raise self._error("more than %d levels of objects and lists" % MAX_LEVEL)
            return self._read_object(level) if first == "{" else self._read_list(level)
        if first == '"':
            return self._read_text()
        for word, value in self.WORDS.items():
            if self.text.startswith(word, self.place):
                self.place += len(word)
                return value
        return self._read_number()

    def _read_items(self, closing, read_item):
        """Read what an object or a list contains.

        Args:
            closing (str): what ends it
            read_item (Callable): reads one item

        Returns:
            list: items

        Raises:
            LoadError: when an item is not followed by a comma or by the end

        """
        self.place += 1
        items = []
        if self._next() != closing:
            items.append(read_item())
            while self._next() == ",":
                self.place += 1
                items.append(read_item())
        if self._next() != closing:
            raise self._error("%s or a comma is expected" % closing)
        self.place += 1
        return items

    def _read_list(self, level):
        """Read a list.

        Args:
            level (int): how deep it is

        Returns:
            list: value

        """
        return self._read_items("]", lambda: self._read_value(level + 1))

    def _read_object(self, level):
        """Read an object, whose keys must all be different.

        Args:
            level (int): how deep it is

        Returns:
            dict: value

        Raises:
            LoadError: when a key appears twice

        """
        pairs = self._read_items("}", lambda: self._read_pair(level))
        keys = [key for key, _ in pairs]
        for key in keys:
            if keys.count(key) > 1:
                raise LoadError("the key %s appears twice in the same object" % key)
        return dict(pairs)

    def _read_pair(self, level):
        """Read a key and its value.

        Args:
            level (int): how deep the object is

        Returns:
            tuple: key and value

        Raises:
            LoadError: when there is no key, or no colon after it

        """
        if self._next() != '"':
            raise self._error("a key is expected")
        key = self._read_text()
        if self._next() != ":":
            raise self._error("a colon is expected")
        self.place += 1
        return key, self._read_value(level + 1)

    def _read_text(self):
        """Read a text between quotes.

        Returns:
            str: value

        Raises:
            LoadError: when a character must be escaped, or when the text has no end

        """
        self.place += 1
        value = ""
        while not self.text.startswith('"', self.place):
            plain = self.PLAIN.match(self.text, self.place)
            if plain:
                value += plain[0]
                self.place = plain.end()
            elif self.text.startswith("\\", self.place):
                value += self._read_escaped()
            else:
                raise self._error("a control character, or the end of the file, inside a text")
        self.place += 1
        return value

    def _read_escaped(self):
        """Read an escaped character, which takes two parts \\uXXXX above U+FFFF.

        Returns:
            str: character

        Raises:
            LoadError: when it is not an escape of JSON, or is one that no file may contain

        """
        character = self.ESCAPED.get(self.text[self.place + 1 : self.place + 2])
        if character:
            self.place += 2
            return character

        first = self.UNICODE.match(self.text, self.place)
        if not first:
            raise self._error("a wrong escaped character")
        code, end = int(first[1], 16), first.end()
        if code == 0:
            raise self._error("a NUL character")
        if 0xD800 <= code <= 0xDFFF:
            second = self.UNICODE.match(self.text, end)
            low = int(second[1], 16) if second else 0
            if code > 0xDBFF or not 0xDC00 <= low <= 0xDFFF:
                raise self._error("half of a surrogate pair")
            code, end = 0x10000 + (code - 0xD800) * 0x400 + low - 0xDC00, second.end()
        self.place = end
        return chr(code)

    def _read_number(self):
        """Read a number. An integer too long to be an ID is read as any other number.

        Returns:
            Union[int, float]: value

        Raises:
            LoadError: when it is not written as in JSON

        """
        number = self.NUMBER.match(self.text, self.place)
        after = self.text[number.end() : number.end() + 1] if number else ""
        if not number or (after and after in "0123456789+-.eE"):
            raise self._error("neither a value nor a number of JSON")
        self.place = number.end()
        is_integer = number[2] is None and number[3] is None and len(number[0]) < 20
        return int(number[0]) if is_integer else float(number[0])


class Machine:
    """One machine: its definition, checked when it is made, and its run."""

    def __init__(self, data, functions, strict=False):
        """Class constructor. Refuses the machine if it breaks a rule.

        Args:
            data (dict): content of SM.StateMachine
            functions (dict): functions by name, for the actions and the evaluations
            strict (bool, optional): D3, exactly one final transition. Defaults to False.

        """
        self.states = [self._read_values(s, "encapsulation") for s in data["State"].values()]
        self.transitions = [self._read_values(t, "interrupt") for t in data["Transition"].values()]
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
        self.trace = None
        self.stop_requested = False
        self._check_parents()
        self._check_exits()

        self.restart()

    # --------------------------------------------------------- values (File format)

    def _read_values(self, item, flag):
        """Read a state or a transition: the optional flag left out, and the IDs written 1.0.

        Args:
            item (dict): state or transition
            flag (str): its key that is true or false, and false when it is left out

        Returns:
            dict: the same, where every whole number is an int

        """
        values = dict({flag: False}, **item)
        for key, value in values.items():
            if type(value) is float and value.is_integer():
                values[key] = int(value)
        return values

    def _check_values(self):
        """Check the values of the optional keys, and the names of the functions.

        Raises:
            LoadError: when one is not accepted

        """
        for items, key in ((self.states, "encapsulation"), (self.transitions, "interrupt")):
            for item in items:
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
        """Check the IDs and the states that the transitions use (B14).

        Raises:
            LoadError: when an ID is wrong or shared, or when a state does not exist

        """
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

        Raises:
            LoadError: when their number is wrong

        """
        initial = [t for t in self.transitions if t["id_in"] == INF]
        if len(initial) != 1:
            raise LoadError("%d initial transitions instead of one" % len(initial))

        final = [t for t in self.transitions if t["id_out"] == INF]
        if strict and len(final) != 1:
            raise LoadError("strict: %d final transitions instead of one" % len(final))

    def _check_interrupts(self):
        """Check that each interrupt leaves an encapsulating state (B14).

        Raises:
            LoadError: when one does not

        """
        encapsulating = [s["id"] for s in self.states if s["encapsulation"]]
        for t in self.transitions:
            if t.get("interrupt") and t["id_in"] not in encapsulating:
                raise LoadError("transition %s is an interrupt but does not leave an encapsulating state" % t["id"])

    def _check_functions(self):
        """Check that every action and evaluation exists (B13).

        Raises:
            LoadError: when some do not, with all their names

        """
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

        Raises:
            LoadError: when a state is already in another level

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
        """Check that the parents agree with the encapsulation and form no loop (B14).

        Raises:
            LoadError: when they do not agree, or form a loop

        """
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
        """Check that -X needs an encapsulating X, and is reached from X, from inside it or from its entry.

        Raises:
            LoadError: when one is not possible

        """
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

    def stop(self):
        """Request the end of the machine. It is not forgotten before a step takes it (B16)."""
        self.stop_requested = True

    def step(self):
        """Run one step. Once the machine has ended, nothing more happens.

        Returns:
            str: "running", "finished" or "error"

        """
        if self.result == "running":
            self.events = [{"start": True}] if not self.active else []
            self.result = self._step()
            if self.trace:
                self.trace.steps.append(self.events)
        return self.result

    def _end(self):
        """End the machine, by a final transition or by a stop, which is then used up (B12, B16).

        Returns:
            str: "finished"

        """
        self.stop_requested = False
        self.active = []
        self.events.append({"end": True})
        return "finished"

    def _step(self):
        """Take the first possible transition, or report that there is none (D1). A stop comes before the next call (B16).

        Returns:
            str: "running", "finished" or "error"

        """
        for t in self._candidates():
            if self.stop_requested:
                break
            is_possible = self.functions[t["evaluation"]]()
            if is_possible and not self.stop_requested:
                self.events.append({"transition": t["id"]})
                return self._take(t["id_out"])
        if self.stop_requested:
            return self._end()

        if self.active:
            self.blocked = self.active[-1]
            self.message = "state %d (%s) is blocked: none of its transitions is possible" % (self.blocked, self.names[self.blocked])
        else:
            self.message = "the machine cannot start: its initial transition is not possible"
        self.events.append({"error": self.blocked, "code": "BLOCKED", "message": self.message})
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
        return [t for t in self.transitions if t["id_in"] == origin and bool(t.get("interrupt")) == interrupt]

    def _take(self, target):
        """Take a transition.

        Args:
            target (Union[int, str]): id_out of the transition

        Returns:
            str: "running" or "finished"

        """
        if target == INF:
            return self._end()

        if target < 0:
            self.active = self.active[: self.active.index(-target) + 1]
            self.situation = "done"
            self.events.append({"inner": -target})
            return "running"

        containers = self._containers(target)
        entered = [state for state in containers if state not in self.active] + [target]
        self.active = containers + [target]
        self.situation = "just entered" if self.by_id[target]["encapsulation"] else None
        for state in entered:
            self.events.append({"enter": state})
            self.functions[self.by_id[state]["action"]]()
            if self.stop_requested:
                return self._end()
        return "running"


class Trace:
    """The trace of a run (T3 to T6 and T11). It keeps every step, and applies the rules only when it writes the file.

    steps holds the events of each step.
    """

    def __init__(self, machine, size, is_grouped):
        """Class constructor.

        Args:
            machine (Machine): machine that is recorded
            size (int): number of events that can be kept
            is_grouped (bool): whether equal steps in a row share a line (T5, T11)

        """
        self.machine = machine
        self.size = size
        self.is_grouped = is_grouped
        self.steps = []

    def write(self):
        """Write the file. The date and the times are invented: step n begins at the microsecond n.

        Each entry holds the events of a step, then the times of all the equal steps in a row.

        Returns:
            bytes: content of the file

        """
        entries = []
        for time, events in enumerate(self.steps):
            if self.is_grouped and entries and entries[-1][0] == events:
                entries[-1][1].append(time)
            else:
                entries.append((events, [time]))

        lost_count = 0
        while sum(len(events) for events, _ in entries) > self.size:
            lost_count += len(entries.pop(0)[1])

        lines = [self._describe_machine(lost_count)] + [self._describe_entry(events, times) for events, times in entries]
        return "".join(json.dumps(line, ensure_ascii=False) + "\n" for line in lines).encode("utf-8")

    def _describe_machine(self, lost_count):
        """Give the first line.

        Args:
            lost_count (int): number of steps that were dropped (T4)

        Returns:
            dict: keys and values, in the order of the file

        """
        line = {"corstate_trace": 1, "date": "2026-12-23T10:12:03Z", "lost": lost_count}
        if not self.is_grouped:
            line["grouped"] = False

        line["states"] = []
        for state in sorted(self.machine.parent):
            parent = self.machine.parent[state]
            line["states"].append({"id": state} if parent is None else {"id": state, "parent": parent})

        line["transitions"] = []
        for t in self.machine.transitions:
            line["transitions"].append({"id": t["id"], "id_in": t["id_in"], "id_out": t["id_out"]})
            if t["interrupt"]:
                line["transitions"][-1]["interrupt"] = True
        return line

    def _describe_entry(self, events, times):
        """Give the line of a step, or of equal steps in a row.

        Args:
            events (list): events of the step
            times (list): times of the steps

        Returns:
            dict: keys and values, in the order of the file

        """
        line = {"t": times[0], "events": events}
        if len(times) > 1:
            gaps = [after - before for before, after in zip(times, times[1:])]
            line.update(count=len(times), last=times[-1], shortest=min(gaps), longest=max(gaps))
        return line
