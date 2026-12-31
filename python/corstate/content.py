"""
File: content.py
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

"""The content of a machine file: strict JSON (RFC 8259), whatever the parser of Python tolerates (File format, 1.5 and 1.7).

The parser of Python does the reading. It accepts NaN, the infinities, half of a surrogate pair, a key written twice, a NUL that is
escaped and any depth, and it refuses very long whole numbers, although they are JSON. All of this is settled here.
"""

import json
import os
import re
from typing import Optional, Tuple, Union

from .corstate_error import ErrorCode, SMArgumentError, SMFileError, SMJSONIntegrityError

MAX_DEPTH = 64
MAX_DIGITS = 640
BYTE_ORDER_MARK = "\ufeff"
TOKEN = re.compile(r'(?P<text>"[^"\\]*(?:\\.[^"\\]*)*")|(?P<unfinished>")|(?P<bracket>[\[\]{}])|(?P<word>[^\s\[\]{}:,"]+)', re.DOTALL)
ESCAPE = re.compile(r"\\u[dD][89abAB][\da-fA-F]{2}\\u[dD][c-fC-F][\da-fA-F]{2}|(?P<nul>\\u0000)|(?P<half>\\u[dD][89a-fA-F][\da-fA-F]{2})|\\.", re.DOTALL)
NUMBER = re.compile(r"-?(?:0|[1-9][0-9]*)(?:\.[0-9]+)?(?:[eE][-+]?[0-9]+)?")


def read_content(path: Union[str, os.PathLike]) -> object:
    """Read a machine file as JSON, with the rules of "File format" about any key and any text. Nothing is written (B20).

    Args:
        path (Union[str, os.PathLike]): path to the JSON file

    Returns:
        object: content of the file

    Raises:
        SMArgumentError: when the path is not one
        SMFileError: when the file cannot be read
        SMJSONIntegrityError: when it is not strict JSON, or has a key twice in one object

    """
    try:
        name = os.fspath(path)
    except TypeError:
        raise SMArgumentError(ErrorCode.INVALID_ARGUMENT, "no file name") from None

    try:
        with open(name, "rb") as file:
            content = file.read()
    except (OSError, ValueError) as error:
        raise SMFileError(ErrorCode.FILE_NOT_READ, f"{name} cannot be read: {error}") from error

    return parse_content(content, name)


def parse_content(content: bytes, name: str) -> object:
    """Read bytes as strict JSON.

    Args:
        content (bytes): content of the file
        name (str): name of the file, for the messages

    Returns:
        object: value that the text describes

    Raises:
        SMJSONIntegrityError: when it is not strict JSON, or has a key twice in one object

    """
    try:
        text = content.decode("utf-8")
    except UnicodeDecodeError as error:
        valid = content[: error.start].decode("utf-8")
        raise make_error(name, valid, len(valid), "bytes that are not UTF-8") from None

    problem = find_problem(text)
    if problem is not None:
        raise make_error(name, text, *problem)

    repeated_keys = []

    def make_object(pairs: list) -> dict:
        """Make an object, and note the keys that it has twice.

        Args:
            pairs (list): keys and values, in file order

        Returns:
            dict: object

        """
        made = {}
        for key, value in pairs:
            if key in made:
                repeated_keys.append(key)
            made[key] = value
        return made

    try:
        value = json.loads(text, object_pairs_hook=make_object, parse_int=read_whole)
    except json.JSONDecodeError as error:
        raise make_error(name, text, error.pos, error.msg) from None

    if repeated_keys:
        raise SMJSONIntegrityError(ErrorCode.INVALID_FORMAT, f'{name} has the key "{repeated_keys[0]}" twice in the same object')

    return value


def make_error(name: str, text: str, position: int, problem: str) -> SMJSONIntegrityError:
    """Make the refusal of a text that is not strict JSON.

    Args:
        name (str): name of the file
        text (str): text of the file, at least up to the problem
        position (int): index of the problem in the text
        problem (str): what is wrong there

    Returns:
        SMJSONIntegrityError: error, with the line and the column, counted in characters from 1

    """
    line = text.count("\n", 0, position) + 1
    column = position - text.rfind("\n", 0, position)
    return SMJSONIntegrityError(ErrorCode.INVALID_JSON, f"{name} is not strict JSON, line {line}, column {column}: {problem}")


def find_problem(text: str) -> Optional[Tuple[int, str]]:
    """Find what the parser of Python would accept, or explain badly. The rest is left to it.

    Args:
        text (str): text of the file

    Returns:
        Optional[Tuple[int, str]]: index in the text and what is wrong there, or None

    """
    if text.startswith(BYTE_ORDER_MARK):
        return 0, "a byte order mark"

    if "\0" in text:
        return text.index("\0"), "a NUL character"

    depth = 0
    for token in TOKEN.finditer(text):
        problem = None
        if token["text"]:
            problem = find_problem_in_text(token)
        elif token["word"]:
            problem = find_problem_in_word(token)
        elif token["unfinished"]:
            problem = token.start(), "a text without its last quote"
        else:
            depth += 1 if token["bracket"] in "[{" else -1
            if depth > MAX_DEPTH:
                problem = token.start(), f"more than {MAX_DEPTH} levels of objects and lists"
        if problem is not None:
            return problem

    return None


def find_problem_in_text(token: re.Match) -> Optional[Tuple[int, str]]:
    """Look for a NUL character and for half of a surrogate pair among the escapes of a key or of a text.

    Args:
        token (re.Match): the key or the text, with its quotes

    Returns:
        Optional[Tuple[int, str]]: index in the file and what is wrong there, or None

    """
    for escape in ESCAPE.finditer(token.string, token.start(), token.end()):
        if escape["nul"]:
            return escape.start(), "a NUL character"
        if escape["half"]:
            return escape.start(), "half of a surrogate pair"
    return None


def find_problem_in_word(token: re.Match) -> Optional[Tuple[int, str]]:
    """Look for a number that is not written as JSON wants.

    Args:
        token (re.Match): what stands between spaces, signs and texts

    Returns:
        Optional[Tuple[int, str]]: index in the file and what is wrong there, or None

    """
    word = token["word"]
    if word in ("NaN", "Infinity", "-Infinity"):
        return token.start(), "NaN or Infinity, which are not numbers of JSON"
    if word[0] == "+":
        return token.start(), "a number that starts with +"
    if re.match("-?0[0-9]", word):
        return token.start(), "a number that starts with a useless 0"
    if word[0] in "-.0123456789" and not NUMBER.fullmatch(word):
        return token.start(), "a number that is not written as in JSON"
    return None


def read_whole(digits: str) -> Union[int, float]:
    """Read a whole number. Python refuses to convert the longest ones, although a number is never refused for its size alone.

    Args:
        digits (str): text of the number

    Returns:
        Union[int, float]: the number, or an infinity when it has more than MAX_DIGITS digits: far more than a float can hold

    """
    return int(digits) if len(digits) <= MAX_DIGITS else float(digits)
