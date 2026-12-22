"""
File: common.py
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

"""What every target shares: the scripted functions and the outcome of a run."""

import json
from dataclasses import dataclass, field

RESTART = "(start-again)"


@dataclass
class Outcome:
    """What a target did with a case.

    result: finished, error, running or refused, as in a case; or
            endless (went past the call limit or the timeout), crash,
            inexpressible (this version has no way to describe the machine).
    trace:  one line per step, or all the calls in one line if has_steps is False.
    """

    result: str
    trace: list = field(default_factory=list)
    has_steps: bool = True
    blocked: int = None  # state named by the error, if any
    reported: bool = True  # False: the caller of the engine cannot see the error
    message: str = ""


class Stop(BaseException):
    """Leaves an engine that made too many calls. Not an Exception, so that the
    engine cannot swallow it."""


class Script:
    """The functions of one run: scripted evaluations, and a log of every call."""

    def __init__(self, case, limit):
        """Class constructor.

        Args:
            case (dict): case, as read from its file
            limit (int): number of calls allowed

        """
        self.answers = {name: list(values) for name, values in case.get("answers", {}).items()}
        self.limit = limit
        self.calls = 0
        self.log = []

        machine = case["StateMachine"]
        self.functions = {}
        for t in machine["Transition"].values():
            self.functions[t["evaluation"]] = lambda name=t["evaluation"]: self.evaluate(name)
        for s in machine["State"].values():
            self.functions[s["action"]] = lambda name=s["action"]: self.act(name)
        for name in case.get("missing", []):
            del self.functions[name]

    def _count(self):
        """Count a call, and stop the engine if it made too many."""
        if self.calls >= self.limit:
            raise Stop()
        self.calls += 1

    def evaluate(self, name):
        """Give the next answer of an evaluation, and log the call.

        Args:
            name (str): name of the evaluation

        Returns:
            Union[bool, int]: answer

        """
        self._count()
        values = self.answers.get(name, [True])
        value = values.pop(0) if len(values) > 1 else values[0]
        self.log.append("%s=%s" % (name, json.dumps(value)))
        return value

    def act(self, name):
        """Log the call of an action.

        Args:
            name (str): name of the action

        """
        self._count()
        self.log.append("[%s]" % name)


def file_content(case):
    """Give the content of the file of a case that has its own text.

    Args:
        case (dict): case with a `text`

    Returns:
        bytes: content, with the bytes that JSON could not hold in the case

    """
    content = "\n".join(case["text"]).encode("utf-8")
    for mark, value in case.get("bytes", {}).items():
        content = content.replace(mark.encode("utf-8"), bytes.fromhex(value))
    return content


def call_limit(case):
    """Compute how many calls an engine without a step function may make.

    A `running` machine is stopped right after the expected calls. Elsewhere the
    margin lets the report show what a wrong engine does next.

    Args:
        case (dict): case, as read from its file

    Returns:
        int: number of calls

    """
    tokens = " ".join(case["expect"].get("trace", [])).split()
    expected = len([t for t in tokens if t != RESTART])
    return expected if case["expect"]["result"] == "running" else expected + 30
