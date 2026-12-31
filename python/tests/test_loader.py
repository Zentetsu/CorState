"""
File: test_loader.py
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

"""Loading real files: strict JSON (1.5, 1.7), the functions in the Python file (B13), and nothing written or left behind (B20)."""

import json
import os
import sys
import threading

from corstate import ErrorCode, SMError, State, StateMachine, Status
from corstate.corstate_error import (
    SMExtensionName,
    SMFileError,
    SMIntegrityError,
    SMJSONIntegrityError,
    SMMissingFunctionError,
    SMModuleError,
    SMNotEmptyError,
)

from .support import FolderTest

CODE = "calls = []\n\n\ndef move():\n    calls.append('move')\n\n\ndef always():\n    return True\n"


class ContentTest(FolderTest):
    """How the text of a file is read."""

    def load(self, content):
        """Load a file that holds some bytes.

        Args:
            content (bytes): content

        Returns:
            StateMachine: machine

        """
        self.write("robot.py", CODE)
        self.write("robot.json", content)
        machine = StateMachine("robot")
        machine.load_json("robot.json")
        return machine

    def put_value(self, value):
        """Put some bytes in the variables of a right machine.

        Args:
            value (bytes): bytes, that should be a JSON value

        Returns:
            bytes: content of the file

        """
        with open(self.write_machine(variables={"value": "HERE"}), "rb") as file:
            return file.read().replace(b'"HERE"', value)

    def test_refused_values(self):
        """What is not strict JSON is refused with INVALID_JSON, and the word JSON in the message."""
        values = [b"NaN", b"Infinity", b"-Infinity", b"01", b"-01", b"+1", b".5", b"-.5", b"1.", b"1e", b"1.e3", b"0x10", b"-", b"1_000", "٣".encode()]
        values += [b"[1,]", b'{"a": 1,}', b"[1 2]", b"[", b"]", b"", b"tru", b"True", b"'a'", b"/* */ 1", b"1 // one", b"undefined"]
        values += [b'"\t"', b'"\n"', b'"\x1f"', b'"\\x41"', b'"\\u12"', b'"\\u 123"', b'"\\u+123"', b'"a', b'"\\"', b"{a: 1}", b"\xc2\xa01"]
        values += [b'"\\ud800"', b'"\\udc00"', b'"\\ud800\\ud800"', b'"\\ud800a"', b'"\\udc00\\ud800"', b'{"\\ud800": 1}', b'"\\\\\\ud800"']
        values += [b'"\xff"', b'"\xc0\xaf"', b'"\xed\xa0\x80"', b'"\x00"', b"\x00", b'"\\u0000"', b'{"\\u0000": 1}']
        for value in values:
            with self.subTest(value=value):
                with self.assertRaises(SMJSONIntegrityError) as caught:
                    self.load(self.put_value(value))
                self.assertEqual(caught.exception.code, ErrorCode.INVALID_JSON)
                self.assertRegex(caught.exception.message, r"^robot\.json is not strict JSON, line \d+, column \d+: ")

    def test_accepted_values(self):
        """What is strict JSON is accepted, whatever its size."""
        values = [b"0", b"-0", b"-0.0", b"1e5", b"1E+5", b"0.5e-3", b"1e400", b"-1e999", b"1e-999", b"1" * 5000, b"0." + b"1" * 5000, b"1e" + b"9" * 400]
        values += [b'"\\ud83d\\ude00"', b'"\\uD83D\\uDE00"', b'"\\\\u0000"', b'"\\\\ud800"', b'"\x7f"', b'"\\u001f\\b\\f\\/"', b'"NaN // [ ] +1 01"', '"é☃🤖\ufeff"'.encode(), b" \r\n\t1 "]
        for value in values:
            with self.subTest(value=value[:20]):
                self.assertIs(self.load(self.put_value(value)).start(), Status.FINISHED)

    def test_depth(self):
        """64 levels are accepted, with the object of the file as the first one, and 65 are not. Any depth is refused without harm."""
        for opening, closing in ((b"[", b"]"), (b'{"a":', b"}")):
            self.load(self.put_value(opening * 60 + b"1" + closing * 60))
            for depth in (61, 100000):
                with self.assertRaises(SMJSONIntegrityError) as caught:
                    self.load(self.put_value(opening * depth + b"1" + closing * depth))
                self.assertIn("64 levels", caught.exception.message)

    def test_around_the_machine(self):
        """White space is accepted around the object of the file, and nothing else."""
        content = self.put_value(b"1")
        self.load(b" \r\n\t" + content + b"\n \t\r")
        for before, after in ((b"\xef\xbb\xbf", b""), (b"", b"}"), (b"", b" null"), (b"", b"\x00"), (b"", b"\x0c"), (b"//\n", b""), (b"", b"\n# end")):
            with self.subTest(before=before, after=after), self.assertRaises(SMJSONIntegrityError) as caught:
                self.load(before + content + after)
            self.assertEqual(caught.exception.code, ErrorCode.INVALID_JSON)
        with self.assertRaises(SMJSONIntegrityError):
            self.load(content.decode().encode("utf-16"))

    def test_place_in_the_message(self):
        """The line and the column of the problem are counted in characters, from 1."""
        with self.assertRaises(SMJSONIntegrityError) as caught:
            self.load('{\n  "é☃": 1,\n  "🤖🤖": 01\n}'.encode())
        self.assertEqual(caught.exception.message, "robot.json is not strict JSON, line 3, column 9: a number that starts with a useless 0")
        with self.assertRaises(SMJSONIntegrityError) as caught:
            self.load('{\n "é": "'.encode() + b'\xff"}')
        self.assertEqual(caught.exception.message, "robot.json is not strict JSON, line 2, column 8: bytes that are not UTF-8")

    def test_key_twice(self):
        """A key given twice is refused anywhere, also when it is written differently, but not in two objects."""
        for value in (b'{"a": 1, "a": 1}', b'[[{"b": {"a": 1, "\\u0061": 2}}]]'):
            with self.assertRaises(SMJSONIntegrityError) as caught:
                self.load(self.put_value(value))
            self.assertEqual(caught.exception.code, ErrorCode.INVALID_FORMAT)
            self.assertIn('"a" twice', caught.exception.message)
        self.load(self.put_value(b'{"a": {"a": 1}, "A": 1, "b": {"a": 1}}'))

    def test_ignored_keys(self):
        """A key that the rules do not name is ignored in every object, whatever its value."""
        with open(self.write_machine(), "rb") as file:
            content = json.load(file)
        machine = content["SM"]["StateMachine"]
        places = [(content, ["sources", "CorState", "other"]), (content["SM"], ["Variable", "sources", "CorState", "display", "other"])]
        places += [(machine, ["Variable", "sources", "CorState", "display", "other"])]
        places += [(machine["State"]["idle"], ["display", "sources", "evaluation", "other"]), (machine["Transition"]["in"], ["display", "sources", "action", "other"])]
        for place, names in places:
            for name in names:
                for value in (None, True, -1, 1.5, "", "../a.c", [], [1, None], {}, {"id": "x"}):
                    with self.subTest(name=name, value=value):
                        place[name] = value
                        self.assertIs(self.load(json.dumps(content).encode()).start(), Status.FINISHED)
                        del place[name]

    def test_not_a_machine(self):
        """JSON that is not a machine is refused as such."""
        contents = [b"1", b"[]", b"{}", b"null", b'{"SM": 1}', b'{"SM": {}}', b'{"SM": {"StateMachine": {"State": {}}}}', b'{"SM": {"StateMachine": {"State": [], "Transition": {}}}}']
        for content in contents:
            with self.subTest(content=content), self.assertRaises(SMJSONIntegrityError) as caught:
                self.load(content)
            self.assertEqual(caught.exception.code, ErrorCode.INVALID_FORMAT)

    def test_values_of_a_state(self):
        """Each value of a state has its rule, and the refusal its code."""
        self.write("robot.py", CODE)
        wrong = {
            "id": [ErrorCode.INVALID_ID, "null", '"1"', "true", "-1", "1.5", "1e999", "1" * 5000, "2147483647"],
            "parent": [ErrorCode.INVALID_PARENT, "null", '"1"', "true", "-1", "1.5"],
            "encapsulation": [ErrorCode.INVALID_FORMAT, "null", "0", "1", '"true"'],
            "action": [ErrorCode.INVALID_FORMAT, "null", "1", '""', '"go-home"', '"2go"', '"arrêt"', '"a.b"', '"move\\n"', '["move"]'],
        }
        for key, (code, *values) in wrong.items():
            content = self.read(self.write_machine(changes={key: "HERE"}))
            for value in values:
                self.write("robot.json", content.replace('"HERE"', value))
                with self.subTest(key=key, value=value[:20]), self.assertRaises(SMError) as caught:
                    StateMachine("robot").load_json("robot.json")
                self.assertEqual(caught.exception.code, code)

    def test_value_of_a_number(self):
        """Only the value of an ID counts, as a double."""
        self.write("robot.py", CODE)
        for text, state_id in (("1.0", 1), ("10E-1", 1), ("0.1e1", 1), ("1e-999", 0), ("-0.0", 0)):
            content = self.read(self.write_machine()).replace('"idle": {"id": 1', f'"idle": {{"id": {text}').replace('"id_out": 1', f'"id_out": {text}').replace('"id_in": 1', f'"id_in": {text}')
            self.write("robot.json", content)
            machine = StateMachine("robot")
            machine.load_json("robot.json")
            self.assertEqual(list(machine.get_states()), [state_id])
            self.assertIs(type(machine.get_states()[state_id].get_id()), int)
            self.assertIs(machine.start(), Status.FINISHED)


class LoaderTest(FolderTest):
    """The file of a machine and the file of its functions."""

    def setUp(self):
        """Write a right machine and its functions."""
        super().setUp()
        self.write("robot.py", CODE)
        self.write_machine()

    def load(self, name="robot.json", strict=False):
        """Load a machine.

        Args:
            name (str, optional): name of the file. Defaults to "robot.json".
            strict (bool, optional): D3. Defaults to False.

        Returns:
            StateMachine: machine

        """
        machine = StateMachine("robot")
        machine.load_json(name, strict)
        return machine

    def check_refusal(self, error_class, code, name="robot.json"):
        """Check a refusal: the machine stays empty, and nothing is left in the interpreter.

        Args:
            error_class (type): class of the exception
            code (ErrorCode): code that is expected
            name (str, optional): name of the file. Defaults to "robot.json".

        Returns:
            SMError: exception

        """
        before = self.list_traces()
        machine = StateMachine("robot")
        with self.assertRaises(error_class) as caught:
            machine.load_json(name)
        self.assertEqual(caught.exception.code, code)
        self.assertEqual(machine.get_error(), caught.exception.get_detail())
        self.assertEqual((machine.get_states(), machine.get_transitions()), ({}, {}))
        self.assertEqual(self.list_traces(), before)
        return caught.exception

    def list_traces(self):
        """List what a load could leave behind.

        Returns:
            tuple: modules of the folder, folders of sys.path and files of the folder

        """
        modules = [name for name, module in sys.modules.items() if self.folder in str(getattr(module, "__file__", ""))]
        return modules, list(sys.path), sorted(os.listdir())

    def test_run(self):
        """The machine runs the functions of the file, and the program shares its variables."""
        machine = self.load()
        self.assertIs(machine.start(), Status.FINISHED)
        import robot

        self.assertEqual(robot.calls, ["move"])
        self.assertEqual(machine.get_states()[1].get_name(), "idle")

    def test_nothing_is_written(self):
        """Loading and running leave the folder as it was, without even a compiled file (B20)."""
        before = {name: self.read(name) for name in os.listdir()}
        self.load().start()
        self.assertEqual({name: self.read(name) for name in os.listdir()}, before)

    def test_missing_functions(self):
        """All the names are told; a second load reads the file again."""
        for code in ("", "move = 3\nalways = None\n", "print = print\n"):
            self.write("robot.py", code)
            error = self.check_refusal(SMMissingFunctionError, ErrorCode.MISSING_FUNCTION)
            self.assertIn("move, always", error.message)
        self.write("robot.py", CODE)
        self.assertIs(self.load().start(), Status.FINISHED)

    def test_names_of_the_language(self):
        """A builtin, or what every object has, is not a function of the file."""
        for name in ("print", "__repr__", "__class__", "__name__"):
            self.write_machine(changes={"action": name})
            self.assertIn(name, self.check_refusal(SMMissingFunctionError, ErrorCode.MISSING_FUNCTION).message)

    def test_anything_that_can_be_called(self):
        """A function that is imported, a lambda and a class are found."""
        self.write("other.py", "def move():\n    pass\n")
        self.write("robot.py", "from other import *\nalways = lambda: True\n")
        self.assertIs(self.load().start(), Status.FINISHED)

    def test_file_that_raises(self):
        """A file that cannot be imported is refused, with its own exception as the cause, and is not left half imported."""
        for code, cause in ((CODE + "1 / 0\n", ZeroDivisionError), ("def move(:\n", SyntaxError), ("import not_there_at_all\n", ImportError), ("\x00", (SyntaxError, ValueError))):
            self.write("robot.py", code)
            self.assertIsInstance(self.check_refusal(SMModuleError, ErrorCode.MODULE_NOT_IMPORTED).__cause__, cause)
        self.write("robot.py", CODE)
        self.load()

    def test_exit_while_importing(self):
        """A file that ends the program does so, and is not left half imported either."""
        self.write("robot.py", CODE + "raise SystemExit(4)\n")
        with self.assertRaises(SystemExit):
            self.load()
        self.assertNotIn("robot", sys.modules)

    def test_missing_files(self):
        """Neither file can be missing."""
        self.check_refusal(SMFileError, ErrorCode.FILE_NOT_READ, "other.json")
        self.check_refusal(SMFileError, ErrorCode.FILE_NOT_READ, ".")
        self.check_refusal(SMFileError, ErrorCode.FILE_NOT_READ, "a\0b")
        os.remove("robot.py")
        self.assertIsInstance(self.check_refusal(SMFileError, ErrorCode.FILE_NOT_READ), OSError)

    def test_wrong_path(self):
        """`path` is the name of one Python file."""
        for path in (None, 1, "", "robot", "robot.txt", ".py", ["robot.h", "robot.c"], ["robot.py"], "robot.PY"):
            self.write_machine(path=path)
            with self.subTest(path=path):
                self.check_refusal(SMExtensionName, ErrorCode.INVALID_FORMAT)

    def test_wrong_machine_runs_nothing(self):
        """The Python file is not imported when the machine itself is refused."""
        self.write("robot.py", "raise SystemExit\n")
        self.write_machine(changes={"id": 2})
        self.check_refusal(SMIntegrityError, ErrorCode.UNKNOWN_STATE)

    def test_not_empty(self):
        """A file is loaded into an empty machine only, which does not change otherwise."""
        machine = self.load()
        with self.assertRaises(SMNotEmptyError):
            machine.load_json("robot.json")
        self.assertIs(machine.start(), Status.FINISHED)
        machine = StateMachine("robot")
        machine.add_state(State(4))
        with self.assertRaises(SMNotEmptyError):
            machine.load_json("robot.json")
        self.assertEqual(list(machine.get_states()), [4])

    def test_load_after_refusal(self):
        """A machine whose file was refused can load another one, and forgets the error."""
        machine = StateMachine("robot")
        with self.assertRaises(SMFileError):
            machine.load_json("other.json")
        machine.load_json("robot.json")
        self.assertEqual(machine.get_error().code, ErrorCode.OK)

    def test_strict(self):
        """D3, with load_json."""
        self.load(strict=True)
        content = self.read("robot.json").replace('"id_out": "inf"', '"id_out": 1')
        self.write("robot.json", content)
        self.load()
        with self.assertRaises(SMIntegrityError) as caught:
            self.load(strict=True)
        self.assertEqual(caught.exception.code, ErrorCode.FINAL_TRANSITION)

    def test_state_from_file(self):
        """add_state and add_transition still take what a file holds for one state and for one transition."""
        machine = StateMachine("robot")
        content = json.loads(self.read("robot.json"))["SM"]["StateMachine"]
        for item in content["State"].values():
            machine.add_state(item, "robot.py")
        for item in content["Transition"].values():
            machine.add_transition(item, path="./robot.py")
        self.assertIs(machine.start(), Status.FINISHED)
        with self.assertRaises(SMMissingFunctionError):
            machine.add_state({"id": 3, "action": "fly"}, "robot.py")


class ModuleTest(FolderTest):
    """Which module a Python file becomes (B13, B19)."""

    def test_current_folder(self):
        """A relative path starts from the current folder, and not from the folder of the machine."""
        os.mkdir("machines")
        self.write("robot.py", CODE)
        self.write_machine("machines/robot.json", "./robot.py")
        StateMachine("robot").load_json("machines/robot.json")

    def test_shared_module(self):
        """Two machines and the program use one module: a new load does not reset the variables of the first one."""
        self.write("robot.py", CODE)
        self.write_machine()
        self.write_machine("second.json", os.path.join(self.folder, "robot.py"))
        first, second = StateMachine("first"), StateMachine("second")
        first.load_json("robot.json")
        first.start()
        second.load_json("second.json")
        second.start()
        self.assertEqual(sys.modules["robot"].calls, ["move", "move"])

    def test_refusal_keeps_module_of_others(self):
        """A machine that is refused does not take away the module that the program or another machine uses."""
        self.write("robot.py", CODE)
        StateMachine("first").load_json(self.write_machine())
        module = sys.modules["robot"]
        with self.assertRaises(SMMissingFunctionError):
            StateMachine("second").load_json(self.write_machine(changes={"action": "fly"}))
        self.assertIs(sys.modules["robot"], module)
        self.assertIn(self.folder, sys.path)

    def test_same_name_in_two_folders(self):
        """Two files with one name in two folders are two modules."""
        machines = []
        for folder in ("left", "right"):
            os.mkdir(folder)
            self.write(f"{folder}/robot.py", CODE + f"\n\ndef move():\n    calls.append('{folder}')\n")
            machines.append(StateMachine(folder))
            machines[-1].load_json(self.write_machine(f"{folder}.json", f"{folder}/robot.py"))
            machines[-1].start()
        calls = [module.calls for name, module in sys.modules.items() if "robot" in name and self.folder in str(getattr(module, "__file__", ""))]
        self.assertEqual(sorted(calls), [["left"], ["right"]])

    def test_name_of_the_library(self):
        """A file named as a module of Python is found, and does not hide this module."""
        for name in ("json.py", "tty.py", "robot.v2.py"):
            sys.modules.pop("tty", None)
            self.write(name, CODE)
            StateMachine("robot").load_json(self.write_machine(path=name))
        import tty

        self.assertTrue(hasattr(tty, "setraw"))
        self.assertTrue(hasattr(json, "loads"))

    def test_neighbours(self):
        """The file can import the files of its own folder, also later, in an action."""
        os.mkdir("lib")
        self.write("lib/wheels.py", "turns = []\n")
        self.write("lib/arms.py", "")
        self.write("lib/robot.py", "import wheels\n\n\ndef move():\n    import arms\n\n    wheels.turns.append(arms)\n\n\ndef always():\n    return True\n")
        machine = StateMachine("robot")
        machine.load_json(self.write_machine(path="lib/robot.py"))
        self.assertIs(machine.start(), Status.FINISHED)

    def test_load_in_threads(self):
        """Threads that load the same file together get the same functions, and the file is run once."""
        self.write("robot.py", "import time\n\ntime.sleep(0.05)\n" + CODE)
        self.write_machine()
        problems = []

        def load_and_run():
            """Load and run one machine."""
            machine = StateMachine("robot")
            try:
                machine.load_json("robot.json")
                machine.start()
            except SMError as error:
                problems.append(error)

        threads = [threading.Thread(target=load_and_run) for _ in range(8)]
        for thread in threads:
            thread.start()
        for thread in threads:
            thread.join()
        self.assertEqual(problems, [])
        self.assertEqual(sys.modules["robot"].calls, ["move"] * 8)
