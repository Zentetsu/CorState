"""
File: lookup.py
Created Date: Tuesday, December 22nd 2026, 9:04:11 pm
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

"""From the name of a function in a file to the function itself, in the Python file of the user (B13).

The Python file is imported once for the whole program, as `import` does: two machines that name it, and a program that imports
it, use the same functions and the same variables. A relative path starts from the current folder.
"""

import importlib
import importlib.util
import os
import re
import sys
import threading
from types import ModuleType
from typing import Callable, Dict, List, Optional

from .corstate_error import ErrorCode, SMExtensionName, SMFileError, SMMissingFunctionError, SMModuleError

FUNCTION_NAME = re.compile("[A-Za-z_][A-Za-z0-9_]*")
IMPORT_LOCK = threading.RLock()


def is_function_name(value: object) -> bool:
    """Check whether a value is a plain function name (File format).

    Args:
        value (object): value

    Returns:
        bool: whether it is a text of ASCII letters, digits and _, that does not start with a digit

    """
    return isinstance(value, str) and FUNCTION_NAME.fullmatch(value) is not None


def check_path(path: object) -> None:
    """Check that the `path` of a machine is a Python file, that may not exist yet.

    Args:
        path (object): value of `path`

    Raises:
        SMExtensionName: when it is not a text that ends with .py

    """
    if not isinstance(path, str) or os.path.splitext(path)[1] != ".py" or "\0" in path:
        raise SMExtensionName(ErrorCode.INVALID_FORMAT, f"the `path` of the machine must be a Python file, whose name ends with .py, and not {path!r}")


def find_functions(path: str, names: List[str]) -> Dict[str, Callable]:
    """Find functions in the Python file of the user, which is imported if it was not yet.

    A name is found when it is one of the file itself, defined or imported there, and can be called. On a refusal, a file that was
    imported for this call is forgotten: a new call reads it again.

    Args:
        path (str): path to the Python file, from the current folder
        names (List[str]): names of the functions

    Returns:
        Dict[str, Callable]: functions by name

    Raises:
        SMExtensionName: when the path is not a Python file
        SMFileError: when the file cannot be read
        SMModuleError: when the file raises an exception while it is imported
        SMMissingFunctionError: when names are missing or cannot be called, with all of them

    """
    check_path(path)

    with IMPORT_LOCK:
        modules_before = set(sys.modules)
        folders_before = list(sys.path)
        module_name = find_imported(path)
        try:
            module = import_file(path) if module_name is None else importlib.import_module(module_name)
            functions = {name: vars(module).get(name) for name in names}
            missing = [name for name, function in functions.items() if not callable(function)]
            if missing:
                raise SMMissingFunctionError(ErrorCode.MISSING_FUNCTION, f"functions not found in {path}: {', '.join(missing)}")
        except BaseException:
            if module_name is None:
                forget_file(path, modules_before, folders_before)
            raise

    return functions


def find_imported(path: str) -> Optional[str]:
    """Find the module that the program already made of a file. It can be the main program itself.

    Args:
        path (str): path to the Python file

    Returns:
        Optional[str]: name of the module in sys.modules, or None

    """
    wanted = os.path.realpath(path)
    base_names = (os.path.basename(path), os.path.basename(wanted))

    for name, module in list(sys.modules.items()):
        file = vars(module).get("__file__") if isinstance(module, ModuleType) else None
        if isinstance(file, str) and os.path.basename(file) in base_names and os.path.realpath(file) == wanted:
            return name

    return None


def import_file(path: str) -> ModuleType:
    """Import a Python file. Its folder is added at the end of sys.path, so that it can import its neighbours.

    The compiled form is not kept beside the file, as loading writes nothing (B20).

    Args:
        path (str): path to the Python file

    Returns:
        ModuleType: module, also in sys.modules

    Raises:
        SMFileError: when the file cannot be read
        SMModuleError: when the file is not valid, or raises an exception

    """
    file = os.path.abspath(path)
    try:
        with open(file, "rb") as source:
            content = source.read()
    except OSError as error:
        raise SMFileError(ErrorCode.FILE_NOT_READ, f"{path}, the `path` of the machine, cannot be read: {error}") from error

    if os.path.dirname(file) not in sys.path:
        sys.path.append(os.path.dirname(file))

    name = choose_module_name(file)
    module = importlib.util.module_from_spec(importlib.util.spec_from_file_location(name, file))
    sys.modules[name] = module
    try:
        exec(compile(content, file, "exec", dont_inherit=True), vars(module))
    except Exception as error:
        raise SMModuleError(ErrorCode.MODULE_NOT_IMPORTED, f"{path} cannot be imported: {type(error).__name__}: {error}") from error

    return module


def choose_module_name(file: str) -> str:
    """Choose the name under which a file is imported.

    Args:
        file (str): absolute path to the Python file, whose folder is in sys.path

    Returns:
        str: `robot` for robot.py if `import robot` would give this file, so that it is the same module for the program. Otherwise
            the path itself: the name belongs to another module, which must not be hidden.

    """
    name = os.path.splitext(os.path.basename(file))[0]
    if "." in name or name in sys.modules:
        return file

    importlib.invalidate_caches()
    spec = importlib.util.find_spec(name)
    is_same = spec is not None and spec.origin is not None and os.path.realpath(spec.origin) == os.path.realpath(file)
    return name if is_same else file


def forget_file(path: str, modules_before: set, folders_before: List[str]) -> None:
    """Undo the import of a file after a refusal.

    Args:
        path (str): path to the Python file
        modules_before (set): names of the modules before the import
        folders_before (List[str]): content of sys.path before the import

    """
    folder = os.path.dirname(os.path.abspath(path))
    if folder not in folders_before and folder in sys.path:
        sys.path.remove(folder)

    name = find_imported(path)
    if name is not None and name not in modules_before:
        del sys.modules[name]
