"""
File: test_generate.py
Created Date: Tuesday, December 22nd 2026, 9:07:47 pm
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

"""The command that creates the missing functions (B20)."""

import contextlib
import io
import os
import stat
import subprocess
import sys
import tempfile
import unittest

import corstate
from corstate import SMError, StateMachine, Status
from corstate.generate import main

from .support import FolderTest

ALWAYS = "def always():\n    return True\n"
MOVE = "def move():\n    pass\n"


class GenerateTest(FolderTest):
    """The command, called as a function."""

    def run_command(self, *arguments):
        """Run the command.

        Args:
            arguments (tuple): arguments of the command line

        Returns:
            tuple: exit code, standard output and error output

        """
        output, errors = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(output), contextlib.redirect_stderr(errors):
            try:
                code = main(list(arguments))
            except SystemExit as error:
                code = error.code
        return code, output.getvalue(), errors.getvalue()

    def check_untouched(self, code, *arguments):
        """Check that the command refuses, says why and writes nothing.

        Args:
            code (int): exit code that is expected
            arguments (tuple): arguments of the command line

        Returns:
            str: error output

        """
        before = {name: self.read(name) for name in os.listdir() if os.path.isfile(name)}
        found, _, errors = self.run_command(*arguments)
        self.assertEqual(found, code, errors)
        self.assertNotEqual(errors, "")
        self.assertEqual({name: self.read(name) for name in os.listdir() if os.path.isfile(name)}, before)
        return errors

    def test_new_file(self):
        """A file that does not exist is created, once. Its evaluations are false, so the machine is blocked and says where."""
        self.write_machine()
        self.assertEqual(self.run_command("robot.json"), (0, "created robot.py: move, always\n", ""))
        self.assertEqual(self.read("robot.py"), "def move():\n    pass\n\n\ndef always():\n    return False\n")
        self.assertEqual(self.run_command("robot.json"), (0, "nothing to create\n", ""))
        self.assertEqual(self.run_command("--check", "robot.json"), (0, "", ""))
        machine = StateMachine("robot")
        machine.load_json("robot.json")
        self.assertIs(machine.step(), Status.ERROR)

    def test_completed_file(self):
        """What the file holds does not change, whatever its newlines and its encoding, and what is missing is at its end."""
        self.write_machine()
        added = "\n\ndef move():\n    pass\n"
        contents = [
            (ALWAYS.encode(), added),
            (ALWAYS.rstrip().encode(), "\n" + added),
            (ALWAYS.encode() + b"\n", added[1:]),
            (ALWAYS.encode() + b"\n\n\n\n", added[2:]),
            (ALWAYS.replace("\n", "\r\n").encode(), added.replace("\n", "\r\n")),
            ("# -*- coding: latin-1 -*-\nname = 'é'\n".encode("latin-1") + ALWAYS.encode(), added),
            (b"\xef\xbb\xbf" + ALWAYS.encode(), added),
            (ALWAYS.replace("    ", "\t").encode(), added),
            (ALWAYS.encode() + b"x = '''\ndef move():\n'''\n# def move():\n", added),
            (ALWAYS.encode() + b"class Robot:\n    def move(self):\n        pass\n", added),
        ]
        for content, wanted in contents:
            with self.subTest(content=content):
                self.write("robot.py", content)
                self.assertEqual(self.run_command("robot.json"), (0, "completed robot.py: move\n", ""))
                with open("robot.py", "rb") as file:
                    self.assertEqual(file.read(), content + wanted.encode())
                self.assertEqual(self.run_command("robot.json"), (0, "nothing to create\n", ""))

    def test_before_main_block(self):
        """The functions come before the block that runs the file as a program, and before its comment."""
        self.write_machine()
        block = '# Run it\n# now\nif __name__ == "__main__":\n    move()\n'
        for before, blanks in ((ALWAYS + "\n\n", ""), (ALWAYS, "\n\n"), ("", "")):
            self.write("robot.py", before + block)
            self.assertEqual(self.run_command("robot.json")[0], 0)
            always = "" if before else "\n\ndef always():\n    return False\n"
            self.assertEqual(self.read("robot.py"), before + blanks + MOVE + always + "\n\n" + block)

    def test_file_that_cannot_be_completed(self):
        """When an addition would become part of something else, nothing is written."""
        self.write_machine()
        for content in ("x = 1\n\\\n", "def move(:\n", "x = '''\n", "\x00"):
            with self.subTest(content=content):
                self.write("robot.py", content)
                self.check_untouched(4, "robot.json")

    def test_variables(self):
        """A variable is created with the value of the file, unless its name or its value is not possible."""
        variables = {"speed": 1.5, "count": 0, "on": True, "label": "a'é\n", "none": None, "list": [1, {"a": [False]}], "always": 1, "class": 2, "my name": 3, "big": 10**30}
        self.write_machine(variables=variables)
        self.write("robot.py", "count = 7\n")
        code, output, errors = self.run_command("robot.json")
        self.assertEqual((code, output), (0, "completed robot.py: speed, on, label, none, list, big, move, always\n"))
        for name in ("always", '"class"', '"my name"'):
            self.assertIn(f"the variable {name} is left to you", errors)
        values = {}
        exec(self.read("robot.py"), values)
        for name in ("speed", "on", "label", "none", "list", "big"):
            self.assertEqual((type(values[name]), values[name]), (type(variables[name]), variables[name]))
        self.assertEqual(values["count"], 7)
        self.assertEqual(self.run_command("robot.json")[1], "nothing to create\n")

    def test_variables_of_each_kind(self):
        """The type of a variable comes from its value, and a number that Python cannot hold is left to the user."""
        values = {"true": "True", "false": "False", "0": "0", "-12": "-12", "1.5": "1.5", "-2.5e-3": "-0.0025", '"a\\"b"': "'a\"b'", '""': "''"}
        values.update({"null": "None", "[]": "[]", '[1, {"a": null}]': "[1, {'a': None}]", '{"a": [true, 1.5]}': "{'a': [True, 1.5]}", "3000000000": "3000000000"})
        values.update({"1.0": "1", "1e2": "100", "-0.0": "0", "-0": "0", "0.5": "0.5", "-5.0": "-5", "1e30": "1" + "0" * 30, '[1.0, {"a": 1e2}]': "[1, {'a': 100}]"})
        values.update({"1e400": None, "[1, -1e400]": None, "1" * 400: None, "1" * 5000: None})
        for value, expected in values.items():
            with self.subTest(value=value[:20]):
                self.write("robot.py", MOVE + ALWAYS)
                self.write("robot.json", self.read(self.write_machine(variables={"speed": "HERE"})).replace('"HERE"', value))
                self.assertEqual(self.run_command("--check", "robot.json"), (0, "speed\tvariable\n", ""))
                code, _, errors = self.run_command("robot.json")
                self.assertEqual((code, "speed is left to you" in errors), (0, expected is None))
                self.assertEqual(self.read("robot.py"), MOVE + ALWAYS + (f"\n\nspeed = {expected}\n" if expected else ""))
                self.assertIs(StateMachine("robot").load_json("robot.json"), None)
                self.restore_modules(set(sys.modules) - {"robot"}, list(sys.path))

    def test_variables_that_exist(self):
        """A variable that the file has in any way is neither listed nor changed, whatever its value in the machine."""
        self.write("other.py", "speed = 3\n")
        self.write_machine(variables={"speed": 1.5})
        for code in ("speed = 'fast'\n", "speed: int = 2\n", "speed = max(1, 2)\n", "def speed():\n    pass\n", "from other import speed\n", "import other as speed\n", "if True:\n    speed = 1\n"):
            with self.subTest(code=code):
                self.write("robot.py", code + MOVE + ALWAYS)
                self.assertEqual(self.run_command("--check", "robot.json"), (0, "", ""))
                self.assertEqual(self.run_command("robot.json"), (0, "nothing to create\n", ""))
                self.assertEqual(self.read("robot.py"), code + MOVE + ALWAYS)

    def test_check_lists_variables_apart(self):
        """Missing variables come after the functions, and the exit code does not depend on them."""
        self.write_machine(variables={"speed": 1.5, "label": "a", "big": 1, "always": 2, "class": 3})
        self.write("robot.py", "big = 7\nmove = 3\n")
        code, output, errors = self.run_command("--check", "robot.json")
        self.assertEqual((code, output), (1, "move\tnot callable\nalways\tmissing\nspeed\tvariable\nlabel\tvariable\n"))
        self.assertEqual(errors.count("is left to you"), 2)
        self.write("robot.py", MOVE + ALWAYS)
        self.assertEqual(self.run_command("--check", "robot.json")[:2], (0, "speed\tvariable\nlabel\tvariable\nbig\tvariable\n"))
        self.assertTrue(self.can_load())

    def test_sources_are_ignored(self):
        """The key `sources`, for C and C++, changes nothing, whatever its value."""
        text = self.read(self.write_machine())
        for value in ("null", "3", '"../a.c"', '["src/camera.cpp", 1]', '{"a": []}'):
            with self.subTest(value=value):
                self.write("robot.json", text.replace('"path"', f'"sources": {value}, "path"'))
                self.write("robot.py", ALWAYS)
                self.assertEqual(self.run_command("--check", "robot.json"), (1, "move\tmissing\n", ""))
                self.assertEqual(self.run_command("robot.json"), (0, "completed robot.py: move\n", ""))

    def test_check_agrees_with_loader(self):
        """--check lists a function exactly when load_json does not find it, and writes nothing."""
        self.write("other.py", MOVE + ALWAYS)
        answers = [
            (None, "move\tmissing\nalways\tmissing\n"),
            ("", "move\tmissing\nalways\tmissing\n"),
            (MOVE + ALWAYS, ""),
            (ALWAYS, "move\tmissing\n"),
            (ALWAYS + "move = 3\n", "move\tnot callable\n"),
            (ALWAYS + "move = -3\n", "move\tnot callable\n"),
            (ALWAYS + "move: object = [print]\n", "move\tnot callable\n"),
            (ALWAYS + "move: object\n", "move\tmissing\n"),
            (ALWAYS + MOVE + "move = None\n", "move\tnot callable\n"),
            (ALWAYS + "move = None\n" + MOVE, ""),
            (ALWAYS + MOVE + "del move\n", "move\tmissing\n"),
            (ALWAYS + "move = lambda: None\n", ""),
            (ALWAYS + "class move:\n    pass\n", ""),
            (ALWAYS + "class Robot:\n    def move(self):\n        pass\n", "move\tmissing\n"),
            (ALWAYS + "def start():\n    def move():\n        pass\n", "move\tmissing\n"),
            (ALWAYS + '"""\ndef move(): pass\n"""\n', "move\tmissing\n"),
            ("from other import move, always\n", ""),
            ("from other import move as always, always as move\n", ""),
            ("from other import *\n", ""),
            (ALWAYS + "import other\nmove = other.move\n", ""),
            (ALWAYS + "import sys\nif sys.path:\n    def move():\n        pass\n", ""),
            (ALWAYS + "try:\n    from other import move\nexcept ImportError:\n    move = None\n", ""),
            (ALWAYS + "def start():\n    global move\n    move = print\nstart()\n", ""),
            (ALWAYS + "async def move():\n    pass\n", ""),
        ]
        for code, expected in answers:
            with self.subTest(code=code):
                self.write_machine()
                if code is not None:
                    self.write("robot.py", code)
                files = sorted(os.listdir())
                found, output, _ = self.run_command("--check", "robot.json")
                self.assertEqual((output, found), (expected, 1 if expected else 0))
                self.assertEqual(sorted(os.listdir()), files)
                self.assertEqual(self.can_load(), not expected)

    def test_check_agrees_on_refusals(self):
        """A machine that load_json refuses is refused with the same message, and so is a file that is not Python."""
        self.write("robot.py", MOVE + ALWAYS)
        for changes in ({"id": 2}, {"id": -1}, {"action": "go-home"}, {"action": "always"}, {"encapsulation": True}, {"parent": None}):
            self.write_machine(changes=changes)
            errors = self.check_untouched(3, "--check", "robot.json")
            with self.assertRaises(SMError) as caught:
                StateMachine("robot").load_json("robot.json")
            self.assertEqual(errors, caught.exception.message + "\n")
        self.write_machine()
        self.write("robot.py", "def move(:\n")
        self.check_untouched(4, "--check", "robot.json")
        self.assertFalse(self.can_load())

    def can_load(self):
        """Load the machine of the folder, then forget its Python file.

        Returns:
            bool: whether it is accepted

        """
        try:
            StateMachine("robot").load_json("robot.json")
            return True
        except SMError:
            return False
        finally:
            sys.modules.pop("robot", None)

    def test_left_to_the_user(self):
        """A name that is not callable is told and left, while the others are created."""
        self.write_machine()
        self.write("robot.py", "move = 3\n")
        code, output, errors = self.run_command("robot.json")
        self.assertEqual((code, output), (1, "completed robot.py: always\n"))
        self.assertIn("move is not callable", errors)
        self.assertEqual(self.run_command("--check", "robot.json")[:2], (1, "move\tnot callable\n"))

    def test_uncertain(self):
        """What depends on another module is not created over it, and is told as a warning."""
        self.write_machine()
        self.write("robot.py", "from other import *\n")
        for arguments in (("robot.json",), ("--check", "robot.json")):
            code, _, errors = self.run_command(*arguments)
            self.assertEqual((code, errors.count("warning: ")), (0, 2))
        self.assertEqual(self.read("robot.py"), "from other import *\n")

    def test_imported_names(self):
        """A name imported from a module is there, without a warning. A name that depends on more than that gives one."""
        self.write("other.py", MOVE + ALWAYS)
        self.write_machine()
        answers = [
            ("from other import move, always\n", 0),
            ("from other import move as always, always as move\n", 0),
            ("from other import move, always\nfrom other import *\n", 0),
            ("from other import move\nimport other\nalways = other.always\n", 1),
            ("from other import always\nif True:\n    from other import move\n", 1),
        ]
        for code, count in answers:
            with self.subTest(code=code):
                self.write("robot.py", code)
                found, output, errors = self.run_command("--check", "robot.json")
                self.assertEqual((found, output, errors.count("warning: ")), (0, "", count))
                self.assertEqual(self.run_command("robot.json")[1], "nothing to create\n")
                self.assertTrue(self.can_load())

    def test_command_line(self):
        """A wrong command line is exit code 2, and an option is never guessed."""
        self.write_machine()
        for arguments in ((), ("--chec", "robot.json"), ("robot.json", "other.json"), ("--convert", "robot.json")):
            self.check_untouched(2, *arguments)
        self.assertEqual(self.run_command("--version"), (0, f"CorState {corstate.__version__}\n", ""))
        self.assertIn("Exit codes:", self.run_command("--help")[1])

    def test_machine_refused(self):
        """A machine that cannot be read, or that names something else than a function or a .py, is exit code 3."""
        self.check_untouched(3, "other.json")
        for path in ("robot.txt", "robot", ["robot.h", "robot.c"], None):
            self.write_machine(path=path)
            self.check_untouched(3, "robot.json")
        for name in ("if", "None"):
            self.write_machine(changes={"action": name})
            self.assertIn(name, self.check_untouched(3, "robot.json"))

    def test_outside(self):
        """A path that leaves the current folder, also through a link, needs the option."""
        with tempfile.TemporaryDirectory() as outside:
            os.symlink(outside, "link")
            for path in (os.path.join(outside, "robot.py"), "link/robot.py", os.path.join("..", os.path.basename(outside), "robot.py"), self.folder + "2/robot.py"):
                self.write_machine(path=path)
                for option in ([], ["--check"]):
                    with self.subTest(path=path, option=option):
                        self.assertIn("--allow-outside", self.check_untouched(3, *option, "robot.json"))
            self.assertEqual(os.listdir(outside), [])
            self.write_machine(path="link/robot.py")
            self.assertEqual(self.run_command("--allow-outside", "robot.json")[0], 0)
            self.assertEqual(os.listdir(outside), ["robot.py"])
        self.write_machine(path=os.path.join(self.folder, "robot.py"))
        self.assertEqual(self.run_command("robot.json")[0], 0)

    def test_links_and_permissions(self):
        """A link stays a link, the permissions stay, and a link that leads nowhere is refused."""
        self.write_machine()
        self.write("real.py", ALWAYS)
        os.chmod("real.py", 0o750)
        os.symlink("real.py", "robot.py")
        self.assertEqual(self.run_command("robot.json")[0], 0)
        self.assertTrue(os.path.islink("robot.py"))
        self.assertIn(MOVE, self.read("real.py"))
        self.assertEqual(stat.S_IMODE(os.stat("real.py").st_mode), 0o750)
        os.remove("real.py")
        self.check_untouched(4, "robot.json")

    @unittest.skipIf(hasattr(os, "geteuid") and os.geteuid() == 0, "root can write everywhere")
    def test_cannot_write(self):
        """When the folder refuses, the file does not change. A folder that does not exist is not created."""
        os.mkdir("closed")
        self.write("closed/robot.py", ALWAYS)
        os.chmod("closed", 0o500)
        self.addCleanup(os.chmod, "closed", 0o700)
        self.write_machine(path="closed/robot.py")
        self.check_untouched(4, "robot.json")
        self.assertEqual((os.listdir("closed"), self.read("closed/robot.py")), (["robot.py"], ALWAYS))
        self.write_machine(path="nowhere/robot.py")
        self.check_untouched(4, "robot.json")

    def test_as_program(self):
        """The command runs with python3 -m, and the Python file is not run by it."""
        self.write_machine()
        self.write("robot.py", ALWAYS + "raise SystemExit(9)\n")
        environment = dict(os.environ, PYTHONPATH=os.path.dirname(os.path.dirname(os.path.abspath(corstate.__file__))), PYTHONDONTWRITEBYTECODE="1")
        command = [sys.executable, "-m", "corstate.generate", "--check", "robot.json"]
        result = subprocess.run(command, capture_output=True, text=True, env=environment)
        self.assertEqual((result.returncode, result.stdout, result.stderr), (1, "move\tmissing\n", ""))


if __name__ == "__main__":
    unittest.main()
