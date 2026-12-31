"""
File: trace.py
Created Date: Wednesday, December 23rd 2026, 6:27:58 pm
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
the Free Software Foundation, version 3.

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

"""The trace of a run: what is recorded, and the file that the designer replays ("The trace of a run", T1 to T12).

One thread records and any other can save meanwhile, without a lock: a step never waits (T7). So an entry never changes once it is
in the room, it is only replaced, and each one knows how many steps came before it, from which the lost ones are counted. Whenever a
save looks at the room, it finds the state between two steps.
"""

import itertools
import json
import os
import time
from collections import deque
from typing import List, NamedTuple, Optional, Tuple, Union

from .corstate_error import ErrorCode, ErrorDetail, SMArgumentError, SMFileError
from .types import is_whole

FORMAT_VERSION = 1
NO_MACHINE = {"states": [], "transitions": []}


class Entry(NamedTuple):
    """One step, or several in a row that reported the same events (T5). Times are microseconds since the trace was turned on."""

    index: int
    events: Tuple[Tuple[str, object], ...]
    first: int
    last: int
    count: int = 1
    shortest: Optional[int] = None
    longest: Optional[int] = None

    def repeat(self, now: int) -> "Entry":
        """Count one more step.

        Args:
            now (int): time of the step

        Returns:
            Entry: entry to put in the place of this one

        """
        gap = now - self.last
        shortest = gap if self.shortest is None else min(gap, self.shortest)
        longest = gap if self.longest is None else max(gap, self.longest)
        return Entry(self.index, self.events, self.first, now, self.count + 1, shortest, longest)

    def describe(self) -> dict:
        """Give the line of the file.

        Returns:
            dict: keys and values, in the order of the file

        """
        line = {"t": self.first, "events": [describe_event(name, value) for name, value in self.events]}
        if self.count > 1:
            line.update(count=self.count, last=self.last, shortest=self.shortest, longest=self.longest)
        return line


class Room:
    """The entries of one machine. It is never empty again after its first entry: when all of them go, another room takes its place."""

    def __init__(self, machine: Optional[dict], lost_count: int = 0) -> None:
        """Class constructor.

        Args:
            machine (dict): description of the machine, or None when it was not checked since it changed
            lost_count (int, optional): steps lost before the first entry. Defaults to 0.

        """
        self.machine = machine
        self.lost_count = lost_count
        self.entries = deque()
        self.event_count = 0

    def copy_entries(self) -> List[Entry]:
        """Copy the entries, while another thread may add some.

        Returns:
            List[Entry]: entries, as they were between two steps

        """
        while True:
            try:
                return list(self.entries)
            except RuntimeError:
                continue


class Trace:
    """What a machine records while it runs."""

    _file_numbers = itertools.count()

    def __init__(self, size: int, is_grouped: bool, machine: Optional[dict]) -> None:
        """Class constructor. The times start here (T8).

        Args:
            size (int): events that can be kept
            is_grouped (bool): whether equal steps in a row are counted in one entry (T5), or recorded each (T11)
            machine (dict): description of the machine, or None when it is not checked yet

        Raises:
            SMArgumentError: when a value is not accepted

        """
        if not is_whole(size) or size < 1:
            raise SMArgumentError(ErrorCode.INVALID_ARGUMENT, f"the size of a trace is a whole number of events, from 1, and not {size!r}")
        if not isinstance(is_grouped, bool):
            raise SMArgumentError(ErrorCode.INVALID_ARGUMENT, f"a trace is grouped or not, True or False, and not {is_grouped!r}")

        self._size = size
        self._is_grouped = is_grouped
        self._room = Room(machine)
        self._events = []
        self._step_time = 0
        self._date = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())
        self._origin = time.monotonic_ns()

    def empty(self) -> None:
        """Forget every step, as the machine changes (T9). The times go on from the same origin."""
        self._room = Room(None)

    def set_machine(self, machine: dict) -> None:
        """Set the machine that runs next. When it is not the one of the entries, they are forgotten (T9).

        Args:
            machine (dict): description of the machine

        """
        if machine != self._room.machine:
            self._room = Room(machine)

    def open_step(self, is_start: bool) -> None:
        """Begin a step.

        Args:
            is_start (bool): whether it is the first one of a run, which gets a mark (T6)

        """
        self._step_time = (time.monotonic_ns() - self._origin) // 1000
        self._events = [("start", True)] if is_start else []

    def add_event(self, name: str, value: object) -> None:
        """Add an event to the step that is running. No save sees it before the step is complete.

        Args:
            name (str): key of the event in the file
            value (object): its value: True, an ID, or the ErrorDetail of an error

        """
        self._events.append((name, value))

    def close_step(self) -> None:
        """Record the step that ends, and drop the oldest ones when there is no room left (T4)."""
        events, now = tuple(self._events), self._step_time
        if not events:
            return

        room = self._room
        last = room.entries[-1] if room.entries else None
        if self._is_grouped and last is not None and last.events == events:
            room.entries[-1] = last.repeat(now)
            return

        index = room.lost_count if last is None else last.index + last.count
        if len(events) > self._size:
            self._room = Room(room.machine, index + 1)
            return

        if last is not None and len(last.events) + len(events) > self._size:
            room = self._room = Room(room.machine, index)
        while room.event_count + len(events) > self._size:
            room.event_count -= len(room.entries.popleft().events)
        room.entries.append(Entry(index, events, now, now))
        room.event_count += len(events)

    def save(self, path: Union[str, os.PathLike]) -> None:
        """Write the steps that are complete in a file, which is replaced only once the new one is complete (T7).

        Args:
            path (Union[str, os.PathLike]): path of the file

        Raises:
            SMArgumentError: when the path is not one
            SMFileError: when the file cannot be written; the one that was there has not changed

        """
        try:
            name = os.fsdecode(path)
            if "\0" in name:
                raise ValueError
            target = os.path.realpath(name)
        except (TypeError, ValueError):
            raise SMArgumentError(ErrorCode.INVALID_ARGUMENT, f"a trace is saved in a file, and {path!r} is not a path") from None

        content = self._make_content()
        temporary = f"{target}.{os.getpid()}.{next(Trace._file_numbers)}.new"
        is_created = False
        try:
            with open(temporary, "xb") as file:
                is_created = True
                file.write(content)
            os.replace(temporary, target)
            is_created = False
        except (OSError, ValueError) as error:
            raise SMFileError(ErrorCode.FILE_NOT_WRITTEN, f"{path} cannot be written: {error}") from error
        finally:
            if is_created:
                os.remove(temporary)

    def _make_content(self) -> bytes:
        """Make the content of the file ("The trace file").

        Returns:
            bytes: one JSON object per line, in UTF-8

        """
        room = self._room
        entries = room.copy_entries()
        header = {"corstate_trace": FORMAT_VERSION, "date": self._date, "lost": entries[0].index if entries else room.lost_count}
        if not self._is_grouped:
            header["grouped"] = False
        header.update(NO_MACHINE if room.machine is None else room.machine)

        lines = [header] + [entry.describe() for entry in entries]
        return "".join(json.dumps(line, ensure_ascii=False) + "\n" for line in lines).encode("utf-8", "replace")


def describe_event(name: str, value: object) -> dict:
    """Give an event of the file.

    Args:
        name (str): key of the event
        value (object): its value, or the ErrorDetail of an error

    Returns:
        dict: keys and values, in the order of the file

    """
    if isinstance(value, ErrorDetail):
        return {name: value.state_id, "code": value.code.name, "message": value.message}
    return {name: value}
