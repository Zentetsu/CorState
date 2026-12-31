"""
File: UserFile.py
Created Date: Tuesday, December 22nd 2026, 9:04:11 pm
Author: Zentetsu

----

Last Modified: Wed Dec 23 2026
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

"""The Python file of the user, read without running it, and completed without changing what it holds. Only the command uses it.

What a name stands for is decided from the statements of the file, in their order, as the import would execute them. When this
depends on something else, such as a condition or a call, the answer is UNCERTAIN and not a guess. A name imported from another
module is taken to be there: when it is not, the import says so. What is not seen at all: names
given through globals(), setattr() or exec().
"""

import ast
import os
import shutil
from enum import Enum
from typing import Iterator, List, Optional

from .CorStateError import ErrorCode, SMFileError, SMModuleError


class Binding(Enum):
    """What a name of the file is, once the file is imported."""

    MISSING = 0
    FUNCTION = 1
    NOT_CALLABLE = 2
    UNCERTAIN = 3
    IMPORTED = 4


class UserFile:
    """One Python file, that may not exist yet."""

    def __init__(self, path: str) -> None:
        """Class constructor. Reads the file.

        Args:
            path (str): path to the Python file

        Raises:
            SMFileError: when the file exists but cannot be read, or is a link that leads nowhere
            SMModuleError: when it is not valid Python

        """
        self.__path = path
        self.__isNew = not os.path.lexists(path)
        self.__content = b"" if self.__isNew else self.__read()
        self.__tree = self.__parse(self.__content)
        self.__bindings = {}
        self.__hasStarImport = False

        for statement in self.__tree.body:
            self.__noteStatement(statement)
        for node in ast.walk(self.__tree):
            if isinstance(node, ast.Global):
                self.__noteUncertain(node.names)

    def isNew(self) -> bool:
        """Check whether the file has still to be created.

        Returns:
            bool: whether it did not exist when it was read

        """
        return self.__isNew

    def getBinding(self, name: str) -> Binding:
        """Tell what a name is.

        Args:
            name (str): name

        Returns:
            Binding: UNCERTAIN also when `from ... import *` may bring this name

        """
        binding = self.__bindings.get(name, Binding.MISSING)
        return Binding.UNCERTAIN if self.__hasStarImport and binding not in (Binding.FUNCTION, Binding.IMPORTED) else binding

    def add(self, code: str) -> None:
        """Add statements to the file, and write it.

        They go to the end, or before `if __name__ == "__main__":` as what this block runs needs them. Every byte of the file stays.

        Args:
            code (str): statements in ASCII, with a newline at the end

        Raises:
            SMFileError: when the file cannot be completed or written; it is then unchanged

        """
        lines = self.__content.splitlines(keepends=True)
        newline = b"\r\n" if lines and lines[0].endswith(b"\r\n") else b"\n"
        index = self.__findMainBlock()
        place = len(lines) if index is None else self.__tree.body[index].lineno - 1
        while index is not None and place > 0 and lines[place - 1].startswith(b"#"):
            place -= 1

        before, after = b"".join(lines[:place]), b"".join(lines[place:])
        if before and not before.endswith((b"\n", b"\r")):
            before += newline
        blankCount = 0
        while blankCount < min(2, place) and not lines[place - 1 - blankCount].strip():
            blankCount += 1
        added = (newline * (2 - blankCount) if before else b"") + code.encode("ascii").replace(b"\n", newline)
        added += newline * 2 if after else b""

        content = before + added + after
        self.__checkAddition(content, code, index)
        self.__write(content)

    def __read(self) -> bytes:
        """Read the file.

        Returns:
            bytes: content

        Raises:
            SMFileError: when it cannot be read

        """
        try:
            with open(self.__path, "rb") as file:
                return file.read()
        except OSError as error:
            raise SMFileError(ErrorCode.FILE_NOT_READ, f"{self.__path} cannot be read: {error}") from error

    def __parse(self, content: bytes) -> ast.Module:
        """Parse Python code, without running it.

        Args:
            content (bytes): code

        Returns:
            ast.Module: statements

        Raises:
            SMModuleError: when it is not valid Python

        """
        try:
            return ast.parse(content)
        except (SyntaxError, ValueError, RecursionError) as error:
            raise SMModuleError(ErrorCode.MODULE_NOT_IMPORTED, f"{self.__path} is not valid Python: {error}") from error

    def __noteStatement(self, statement: ast.stmt) -> None:
        """Note what a statement of the file gives to the names, after those before it.

        Args:
            statement (ast.stmt): statement, not inside another one

        """
        if isinstance(statement, (ast.FunctionDef, ast.AsyncFunctionDef, ast.ClassDef)):
            self.__bindings[statement.name] = Binding.FUNCTION
        elif isinstance(statement, ast.ImportFrom) and statement.names[0].name != "*":
            for alias in statement.names:
                self.__bindings[alias.asname or alias.name] = Binding.IMPORTED
        elif isinstance(statement, ast.Assign) and all(isinstance(target, ast.Name) for target in statement.targets):
            for target in statement.targets:
                self.__bindings[target.id] = classifyValue(statement.value)
        elif isinstance(statement, ast.AnnAssign) and isinstance(statement.target, ast.Name):
            if statement.value is not None:
                self.__bindings[statement.target.id] = classifyValue(statement.value)
        elif isinstance(statement, ast.Delete) and all(isinstance(target, ast.Name) for target in statement.targets):
            for target in statement.targets:
                self.__bindings.pop(target.id, None)
        else:
            self.__noteUncertain(listNames(statement))

    def __noteUncertain(self, names: Iterator[str]) -> None:
        """Note that names may be given something, but that this is not sure.

        Args:
            names (Iterator[str]): names, or `*` for all those of another module

        """
        for name in names:
            if name == "*":
                self.__hasStarImport = True
            else:
                self.__bindings[name] = Binding.UNCERTAIN

    def __findMainBlock(self) -> Optional[int]:
        """Look for the first `if` about `__name__`, that runs the file as a program.

        Returns:
            Optional[int]: index of the statement, or None

        """
        for index, statement in enumerate(self.__tree.body):
            if isinstance(statement, ast.If) and any(isinstance(node, ast.Name) and node.id == "__name__" for node in ast.walk(statement.test)):
                return index
        return None

    def __checkAddition(self, content: bytes, code: str, index: Optional[int]) -> None:
        """Check that the new content is the statements of the file and those that were added, and nothing else.

        Args:
            content (bytes): new content
            code (str): statements that were added
            index (int): index of the statement before which they were added, or None for the end

        Raises:
            SMFileError: when it is not

        """
        wanted = [ast.dump(statement) for statement in self.__tree.body]
        index = len(wanted) if index is None else index
        wanted[index:index] = [ast.dump(statement) for statement in ast.parse(code).body]
        try:
            found = [ast.dump(statement) for statement in self.__parse(content).body]
        except SMModuleError:
            found = None
        if found != wanted:
            raise SMFileError(ErrorCode.FILE_NOT_READ, f"{self.__path} cannot be completed: nothing can be added to it safely")

    def __write(self, content: bytes) -> None:
        """Replace the file, at once: the new content is written beside it first. A link stays a link.

        Args:
            content (bytes): new content

        Raises:
            SMFileError: when it cannot be written; the file is then unchanged

        """
        path = os.path.realpath(self.__path)
        temporary = f"{path}.{os.getpid()}.new"
        try:
            with open(temporary, "xb") as file:
                file.write(content)
            if not self.__isNew:
                shutil.copymode(path, temporary)
            os.replace(temporary, path)
        except OSError as error:
            if os.path.exists(temporary):
                os.remove(temporary)
            raise SMFileError(ErrorCode.FILE_NOT_READ, f"{self.__path} cannot be written: {error}") from error


def classifyValue(value: ast.expr) -> Binding:
    """Tell whether the value given to a name can be called.

    Args:
        value (ast.expr): expression

    Returns:
        Binding: FUNCTION, NOT_CALLABLE, or UNCERTAIN when the code would have to be run

    """
    if isinstance(value, ast.Lambda):
        return Binding.FUNCTION
    if isinstance(value, ast.UnaryOp):
        value = value.operand
    isLiteral = isinstance(value, (ast.Constant, ast.JoinedStr, ast.List, ast.Tuple, ast.Dict, ast.Set, ast.ListComp, ast.DictComp, ast.SetComp, ast.GeneratorExp))
    return Binding.NOT_CALLABLE if isLiteral else Binding.UNCERTAIN


def listNames(statement: ast.stmt) -> List[str]:
    """List the names that a statement may give something to, or delete, without those that belong to its functions and classes.

    Args:
        statement (ast.stmt): statement

    Returns:
        List[str]: names, with `*` for `from ... import *`

    """
    names, waiting = [], [statement]
    while waiting:
        node = waiting.pop()
        if isinstance(node, ast.Name) and not isinstance(node.ctx, ast.Load):
            names.append(node.id)
        elif isinstance(node, ast.alias):
            names.append(node.asname or node.name.split(".")[0])
        elif isinstance(getattr(node, "name", None), str):
            names.append(node.name)
        if not isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef, ast.ClassDef, ast.Lambda)):
            waiting += ast.iter_child_nodes(node)
    return names
