"""
File: support.py
Created Date: Tuesday, December 22nd 2026, 9:06:48 pm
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

"""What several tests share: a machine built by hand that logs its calls, and a temporary folder for the files."""

import json
import os
import sys
import tempfile
import unittest

from corstate import State, StateMachine, Transition


class Robot:
    """A machine whose actions and evaluations write in a log: `a1` for the action of state 1, `e0` for the evaluation of transition 0."""

    def __init__(self):
        """Class constructor, for an empty machine."""
        self.log = []
        self.machine = StateMachine("robot")

    def add_state(self, state_id, parent_id=None, encapsulation=False, action=None):
        """Add a state.

        Args:
            state_id (int): ID
            parent_id (int, optional): container. Defaults to None.
            encapsulation (bool, optional): whether it contains others. Defaults to False.
            action (Callable, optional): called after the log is written. Defaults to None.

        """
        state = State(state_id)
        state.set_name(f"s{state_id}")
        state.set_parent(parent_id)
        state.set_encapsulation(encapsulation)
        state.add_action(lambda: self.call(f"a{state_id}", action))
        self.machine.add_state(state)

    def add_transition(self, transition_id, origin, target, evaluation=None, interrupt=False):
        """Add a transition.

        Args:
            transition_id (int): ID
            origin (object): start
            target (object): finish
            evaluation (Callable, optional): gives the result, after the log is written. Defaults to None: always true.
            interrupt (bool, optional): whether it is an interrupt. Defaults to False.

        """
        transition = Transition(transition_id)
        transition.set_in_out_id(origin, target)
        transition.set_interrupt(interrupt)
        transition.add_evaluation(lambda: self.call(f"e{transition_id}", evaluation or (lambda: True)))
        self.machine.add_transition(transition)

    def call(self, name, function):
        """Write a call in the log, and do it.

        Args:
            name (str): name for the log
            function (Callable): function, or None

        Returns:
            object: result of the function, or None

        """
        self.log.append(name)
        return function() if function else None

    def take_log(self):
        """Give the log, and empty it.

        Returns:
            str: calls since the last time

        """
        text = " ".join(self.log)
        self.log.clear()
        return text


class FolderTest(unittest.TestCase):
    """A test that runs in its own temporary folder, and that leaves the imported modules as they were."""

    def setUp(self):
        """Enter a new folder."""
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.addCleanup(os.chdir, os.getcwd())
        self.addCleanup(self.restore_modules, set(sys.modules), list(sys.path))
        os.chdir(folder.name)
        self.folder = os.path.realpath(folder.name)

    def restore_modules(self, modules, path):
        """Forget what the test imported.

        Args:
            modules (set): names of the modules before the test
            path (list): content of sys.path before the test

        """
        sys.path[:] = path
        for name in set(sys.modules) - modules:
            if not name.startswith(("corstate", "encodings", "tests")):
                del sys.modules[name]

    def write(self, name, content):
        """Write a file in the folder.

        Args:
            name (str): name of the file
            content (Union[str, bytes]): content

        Returns:
            str: name of the file

        """
        with open(name, "wb") as file:
            file.write(content if isinstance(content, bytes) else content.encode())
        return name

    def read(self, name):
        """Read a file of the folder.

        Args:
            name (str): name of the file

        Returns:
            str: content, with its newlines

        """
        with open(name, "rb") as file:
            return file.read().decode()

    def write_machine(self, name="robot.json", path="robot.py", variables=None, changes=None):
        """Write a machine with one state, `move`, one evaluation, `always`.

        Args:
            name (str, optional): name of the file. Defaults to "robot.json".
            path (object, optional): Python file that it names. Defaults to "robot.py".
            variables (dict, optional): its variables. Defaults to None: no such key.
            changes (dict, optional): values of the state to replace. Defaults to None.

        Returns:
            str: name of the file

        """
        state = dict({"id": 1, "action": "move", "encapsulation": False}, **(changes or {}))
        transitions = {
            "in": {"id": 0, "id_in": "inf", "id_out": 1, "evaluation": "always"},
            "out": {"id": 1, "id_in": 1, "id_out": "inf", "evaluation": "always"},
        }
        machine = {"State": {"idle": state}, "Transition": transitions}
        if variables is not None:
            machine["Variable"] = variables
        return self.write(name, json.dumps({"SM": {"path": path, "StateMachine": machine}}))
