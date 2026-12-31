#!/usr/bin/env python3
"""
File: check_conventions.py
Created Date: Tuesday, December 22nd 2026, 3:39:54 pm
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

"""Check the conventions of docs/ARCHITECTURE.md on every source file.

    python3 scripts/check_conventions.py

Prints one line per problem, `file:line: message`, and exits with 1 if there is any. Needs git, clang-format, clang-tidy and ruff:
one that is not installed is a problem too, as the check is not complete. Writes nothing in the repository. Third-party code (a folder
named `vendor`) is not checked.

It cannot detect:
- a comment that is wrong but well formed, or a Last Modified date that was not updated;
- functions written by a macro other than CS_ACTION and CS_EVALUATION, or a comment inside the definition of a macro;
- functions that return a pointer to a function without a typedef, or definitions in the old K&R style;
- functions inside a class, a namespace or a template, and lambdas: C++ files are read as C with extern "C" and asm labels;
- names in code that only another platform or another #if branch compiles;
- the case of a name that is also in a machine file of the tests or of the examples, as it can be the one of a function of the user;
- some names in the files that include unity.h, which the repository does not hold: an empty header takes its place, and
  what clang cannot understand without it is not checked;
- CMake, TOML and shell files beyond their header;
- in Python, a type or a sentence of a docstring that is wrong, an exception that comes from another function and is not in Raises,
  a public attribute that should be private, a module that imports one of a layer above it, or a text of several lines that is used
  as a comment.
"""

import ast
import concurrent.futures
import io
import os
import re
import subprocess
import sys
import tempfile
import tokenize

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
C_FILES = (".c", ".h", ".cpp", ".hpp")
HEADERS = (".h", ".hpp")
HASH_FILES = (".cmake", ".cmake.in", ".sh", ".toml", "CMakeLists.txt")
MISSING_HEADERS = ("unity.h",)
RUFF_SETTINGS = "python/pyproject.toml"

PYTHON_NAME = re.compile(r"_?[a-z][a-z0-9]*(_[a-z0-9]+)*|_|__[a-z]+__")
PYTHON_CONSTANT = re.compile(r"[A-Z][A-Z0-9_]*")
PYTHON_CLASS = re.compile(r"_?[A-Z][A-Za-z0-9]*")

# The names that unittest imposes.
UNITTEST_NAMES = {"setUp", "tearDown"}

CLANG_FLAGS = [
    "-D_POSIX_C_SOURCE=200809L",
    '-DCS_TEST_DATA_DIR=""',
    '-DCS_TEST_OUTPUT_DIR=""',
    '-DCS_TOOL_PATH=""',
    '-DCS_TEST_MACHINE=""',
    "-DCS_VERSION_MAJOR=0",
    "-DCS_VERSION_MINOR=0",
    "-DCS_VERSION_PATCH=0",
    "-Iproject/cs/include",
    "-Iproject/cs/src",
    "-Iproject/tests",
    "-Iproject/tools/cs_generate",
    "-ferror-limit=0",
]

# The psioniq header, without the comment signs. Lines starting with ^ are regular expressions.
HEADER = r"""^File: {name}
^Created Date: [A-Z][a-z]+day, [A-Z][a-z]+ \d+(st|nd|rd|th) \d{{4}}, \d+:\d\d:\d\d [ap]m
Author: Zentetsu

----

^Last Modified: [A-Z][a-z]{{2}} [A-Z][a-z]{{2}} \d\d \d{{4}}
Modified By: Zentetsu

----

Project: CorState
^Copyright \(c\) \d{{4}} Zentetsu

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
----------	---	---------------------------------------------------------"""

# The macros of corstate.h that declare or define a function, with what the function returns.
FUNCTION_MACROS = {"CS_ACTION": "void", "CS_EVALUATION": "int"}

# A name that clang-tidy refuses, and the prefix of the symbols that cs_load_json_file looks for.
REFUSED_NAME = re.compile(r"invalid case style for [a-z ]+ '(?:cs_(?:action|evaluation)_)?(\w+)'")

C_TOKEN = re.compile(
    r"""(?P<comment>/\*.*?\*/|//[^\n]*)
    |(?P<string>"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*')
    |(?P<word>[A-Za-z_]\w*)
    |(?P<newline>\\?\n)
    |(?P<sign>\.\.\.|[^\s])""",
    re.VERBOSE | re.DOTALL,
)


# ----------------------------------------------------------------------- header


def check_header(path, text):
    """Check that a file starts with the psioniq header.

    Args:
        path (str): path of the file
        text (str): content of the file

    Returns:
        list: problems, as (line, message)

    """
    lines = text.split("\n")
    first = 1 if lines[0].startswith("#!") else 0
    expected = HEADER.format(name=re.escape(os.path.basename(path))).split("\n")
    if path.endswith(C_FILES):
        opening, prefix, closing = "/*", " *", " */"
    elif path.endswith(".py"):
        opening, prefix, closing = '"""', "", '"""  # noqa'
        expected.insert(expected.index("HISTORY:"), "")
    else:
        opening, prefix, closing = None, "#", None

    number = first
    if opening is not None:
        if lines[number] != opening:
            return [(number + 1, "no psioniq header")]
        number += 1
    for wanted in expected:
        line = lines[number] if number < len(lines) else ""
        is_pattern = wanted.startswith("^")
        wanted = wanted[1:] if is_pattern else wanted
        separator = " " if prefix and wanted else ""
        start = prefix + separator
        matches = re.fullmatch(wanted, line[len(start) :]) if is_pattern else line == start + wanted
        if not line.startswith(start) or not matches:
            return [(number + 1, "psioniq header: expected `%s`" % (start + wanted))]
        number += 1
    if closing is None:
        return []
    entry = re.compile(re.escape(prefix + " " if prefix else "") + r"\d{4}-\d\d-\d\d\t\S+\t.+")
    while number < len(lines) and entry.fullmatch(lines[number]):
        number += 1
    if number >= len(lines) or lines[number] != closing:
        return [(number + 1, "psioniq header: expected a HISTORY entry or `%s`" % closing)]
    return []


# ---------------------------------------------------------------------------- C


class Declaration:
    """A function found at the top level of a C file."""

    def __init__(self, tokens, name_index, comment, is_definition):
        """Class constructor.

        Args:
            tokens (list): tokens of the declaration, up to its last parenthesis
            name_index (int): index of the name of the function
            comment (tuple): comment just above, as (text, line), or None
            is_definition (bool): whether a body follows

        """
        self.name, self.line = tokens[name_index]
        self.comment = comment
        self.is_definition = is_definition
        before = [text for text, _ in tokens[:name_index]]
        self.is_static = "static" in before
        ignored = ("static", "inline", "extern", "_Noreturn", '"C"')
        self.returns_void = [t for t in before if t not in ignored and not re.fullmatch(r"[A-Z][A-Z0-9_]+", t)] == ["void"]
        self.parameters = parameter_names(tokens[name_index + 2 : closing_index(tokens, name_index + 1)])


def closing_index(tokens, index):
    """Find the end of a group.

    Args:
        tokens (list): tokens, as (text, line)
        index (int): index of the opening sign

    Returns:
        int: index of the closing sign, or the number of tokens if there is none

    """
    pairs = {"(": ")", "{": "}", "[": "]"}
    opening, closing, depth = tokens[index][0], pairs[tokens[index][0]], 0
    for i in range(index, len(tokens)):
        depth += (tokens[i][0] == opening) - (tokens[i][0] == closing)
        if depth == 0:
            return i
    return len(tokens)


def parameter_names(tokens):
    """List the names of the parameters of a function.

    Args:
        tokens (list): tokens between its parentheses

    Returns:
        list: names, `?` for a parameter without a name; `...` is left out

    """
    groups, depth = [[]], 0
    for text, _ in tokens:
        depth += (text in "([") - (text in ")]")
        if text == "," and depth == 0:
            groups.append([])
        else:
            groups[-1].append(text)

    names = []
    for group in groups:
        if group in ([], ["void"], ["..."]):
            continue
        name = None
        for i in range(len(group) - 2):
            if group[i] == "(" and group[i + 1] == "*":
                name = next((t for t in group[i + 2 :] if re.match(r"[A-Za-z_]", t)), None)
                break
        else:
            end = group.index("[") if "[" in group else len(group)
            words = [t for t in group[:end] if re.match(r"[A-Za-z_]", t)]
            types = ("int", "char", "void", "float", "double", "long", "short", "bool", "unsigned", "signed", "const")
            name = words[-1] if len(words) > 1 and words[-1] not in types else None
        names.append(name or "?")
    return names


def read_c(text):
    """Cut a C file into tokens, without its preprocessor lines.

    Args:
        text (str): content of the file

    Returns:
        tuple: tokens as (text, line), and comments as (index of the next token, text, line)

    """
    tokens, comments = [], []
    line, in_directive, line_is_empty = 1, False, True
    for match in C_TOKEN.finditer(text):
        kind, value = match.lastgroup, match.group()
        if kind == "newline":
            if not value.startswith("\\"):
                in_directive, line_is_empty = False, True
        elif kind == "comment":
            comments.append((len(tokens), value, line))
        else:
            if value == "#" and line_is_empty:
                in_directive = True
            line_is_empty = False
            if not in_directive:
                tokens.append((value, line))
        line += value.count("\n")
    return tokens, comments


def expand_macros(tokens):
    """Write the functions of CS_ACTION and CS_EVALUATION as any function, with as many tokens.

    Args:
        tokens (list): tokens of the file, as (text, line)

    Returns:
        list: tokens, where `CS_ACTION ( name )` is `void name ( )`

    """
    expanded = list(tokens)
    for i in range(len(tokens) - 3):
        texts = [text for text, _ in tokens[i : i + 4]]
        if texts[0] in FUNCTION_MACROS and texts[1] == "(" and texts[3] == ")":
            name, line = tokens[i + 2]
            expanded[i : i + 4] = [(FUNCTION_MACROS[texts[0]], line), (name, line), ("(", line), (")", line)]
    return expanded


def find_name(tokens):
    """Find the name of the function that a top level declaration declares.

    Args:
        tokens (list): tokens of the declaration

    Returns:
        int: index of the name, or None if it does not declare a function

    """
    if not tokens or tokens[0][0] == "typedef":
        return None
    for i, (text, _) in enumerate(tokens):
        if text == "=":
            return None
        if text == "(":
            is_name = i > 1 and re.match(r"[A-Za-z_]", tokens[i - 1][0]) and tokens[i - 1][0] != "__attribute__"
            is_pointer = i + 1 < len(tokens) and tokens[i + 1][0] == "*"
            return i - 1 if is_name and not is_pointer else None
    return None


def parse_c(text):
    """Find the functions of a C file, and the comments inside their bodies.

    Args:
        text (str): content of the file

    Returns:
        tuple: list of Declaration, and list of problems as (line, message)

    """
    tokens, comments = read_c(text)
    tokens = expand_macros(tokens)
    above = {index: (value, line) for index, value, line in comments}
    functions, problems = [], []
    i, start, current = 0, 0, []
    while i < len(tokens):
        value = tokens[i][0]
        if value == "{" and [t for t, _ in current] == ["extern", '"C"']:
            i += 1
            start, current = i, []
        elif value == "}" and not current:
            i += 1
            start = i
        elif value == "(" and len(current) == 1:
            i = closing_index(tokens, i) + 1
            start, current = i, []
        elif value == "(":
            end = closing_index(tokens, i)
            current += tokens[i : end + 1]
            i = end + 1
        elif value == ";":
            name = find_name(current)
            if name is not None:
                functions.append(Declaration(current, name, above.get(start), False))
            i += 1
            start, current = i, []
        elif value == "{":
            end = closing_index(tokens, i)
            if end == len(tokens):
                problems.append((tokens[i][1], "this brace is never closed: the file cannot be checked"))
            name = find_name(current)
            if name is not None:
                functions.append(Declaration(current, name, above.get(start), True))
                problems += [(line, "comment inside a function body") for index, _, line in comments if i < index <= end]
                start, current = end + 1, []
            i = end + 1
        else:
            current.append(tokens[i])
            i += 1
    return functions, problems


def check_doc(function):
    """Check the doc comment of a C function.

    Args:
        function (Declaration): the function

    Returns:
        list: problems, as (line, message)

    """
    if function.comment is None or not function.comment[0].startswith("/**"):
        return [(function.line, "%s has no doc comment" % function.name)]
    text, first = function.comment
    lines = text.split("\n")
    if len(lines) < 3 or lines[0] != "/**" or lines[-1] != " */" or any(not re.match(r" \* +\S", line) for line in lines[1:-1]):
        return [(first, "%s: the doc comment has not the expected shape" % function.name)]

    tags, description = [], []
    for line in lines[1:-1]:
        content = line[3:]
        if content.startswith("@"):
            tags.append(content)
        elif tags:
            tags[-1] += " " + content
        else:
            description.append(content)

    problems = []
    if not description or not description[-1].endswith("."):
        problems.append((first, "%s: the doc comment must start with a sentence" % function.name))
    wanted = ["@param %s" % name for name in function.parameters] + ([] if function.returns_void else ["@return"])
    found = [" ".join(tag.split()[:2]) if tag.startswith("@param") else tag.split()[0] for tag in tags]
    if found != wanted:
        problems.append((first, "%s: the doc comment has [%s] instead of [%s]" % (function.name, ", ".join(found), ", ".join(wanted))))
    for tag, name in zip(tags, found):
        if tag.strip() == name:
            problems.append((first, "%s: `%s` says nothing" % (function.name, name)))
    return problems


def check_c(texts):
    """Check the comments of all the C files. A function that a header declares is documented there.

    Args:
        texts (dict): content of each C file, by path

    Returns:
        list: problems, as (path, line, message)

    """
    parsed = {path: parse_c(text) for path, text in texts.items()}
    declared = {f.name for path, (functions, _) in parsed.items() if path.endswith(HEADERS) for f in functions}
    problems = []
    for path, (functions, found) in parsed.items():
        problems += [(path, line, message) for line, message in found]
        for function in functions:
            in_header = path.endswith(HEADERS)
            if not in_header and not function.is_definition:
                continue
            documented_elsewhere = not in_header and not function.is_static and function.name in declared
            has_doc = function.comment is not None and function.comment[0].startswith("/**")
            if has_doc or not documented_elsewhere:
                problems += [(path, line, message) for line, message in check_doc(function)]
    return problems


# ----------------------------------------------------------------------- Python


def own_nodes(function):
    """List the nodes of a function, without those of the functions inside it.

    Args:
        function (ast.FunctionDef): the function

    Returns:
        list: nodes

    """
    nodes, waiting = [], list(function.body)
    while waiting:
        node = waiting.pop()
        nodes.append(node)
        if not isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef, ast.ClassDef, ast.Lambda)):
            waiting += ast.iter_child_nodes(node)
    return nodes


def check_summary(node):
    """Check that a function or a class has a docstring, that starts with a sentence.

    Args:
        node (Union[ast.FunctionDef, ast.ClassDef]): function or class

    Returns:
        list: problems, as (line, message)

    """
    docstring = ast.get_docstring(node)
    if not docstring:
        return [(node.lineno, "%s has no docstring" % node.name)]
    if not docstring.split("\n\n")[0].endswith((".", ":")):
        return [(node.lineno, "%s: the docstring must start with a sentence" % node.name)]
    return []


def check_python_names(tree, allowed):
    """Check the names that a Python file chooses: snake_case, CamelCase for a class, and UPPER_CASE for a constant.

    A name given in a module or in a class can be in either of the two forms: a constant, or a variable and a field.

    Args:
        tree (ast.Module): content of the file
        allowed (set): names that belong to a machine, whose case is free

    Returns:
        list: problems, as (line, message)

    """
    outside = [node for scope in ast.walk(tree) if isinstance(scope, (ast.Module, ast.ClassDef)) for node in own_nodes(scope)]
    problems = []
    for node in ast.walk(tree):
        names, pattern = [], PYTHON_NAME
        if isinstance(node, ast.ClassDef):
            names, pattern = [node.name], PYTHON_CLASS
        elif isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef)):
            names = [node.name]
        elif isinstance(node, ast.arg):
            names = [node.arg]
        elif isinstance(node, ast.ExceptHandler) and node.name:
            names = [node.name]
        elif isinstance(node, ast.Name) and isinstance(node.ctx, ast.Store):
            is_constant = PYTHON_CONSTANT.fullmatch(node.id) and any(node is other for other in outside)
            names = [] if is_constant else [node.id]
        elif isinstance(node, ast.Attribute) and isinstance(node.ctx, ast.Store) and isinstance(node.value, ast.Name) and node.value.id == "self":
            names = [node.attr]
        problems += [(node.lineno, "%s: invalid case style for a name" % name) for name in names if not pattern.fullmatch(name) and name not in allowed | UNITTEST_NAMES]
    return problems


def check_raises(tree):
    """Check that a function that raises an exception itself has a section Raises.

    Args:
        tree (ast.Module): content of the file

    Returns:
        list: problems, as (line, message)

    """
    problems = []
    for function in ast.walk(tree):
        if not isinstance(function, (ast.FunctionDef, ast.AsyncFunctionDef)):
            continue
        raises = any(isinstance(node, ast.Raise) and node.exc is not None for node in own_nodes(function))
        if raises and not re.search(r"^Raises:\n    \S", ast.get_docstring(function) or "", re.MULTILINE):
            problems.append((function.lineno, "%s: Raises is missing" % function.name))
    return problems


def check_python(text):
    """Check the docstrings of a Python file, and the comments of its functions.

    Args:
        text (str): content of the file

    Returns:
        list: problems, as (line, message)

    """
    problems, inside = [], set()
    tree = ast.parse(text)
    problems += [problem for node in ast.walk(tree) if isinstance(node, ast.ClassDef) for problem in check_summary(node)]
    functions = [node for node in ast.walk(tree) if isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef))]
    for function in functions:
        inside.update(range(function.lineno, function.end_lineno + 1))
        problems += check_summary(function)
        docstring = ast.get_docstring(function)
        if not docstring:
            continue

        arguments = function.args
        names = [a.arg for a in arguments.posonlyargs + arguments.args]
        names += [arguments.vararg.arg] if arguments.vararg else []
        names += [a.arg for a in arguments.kwonlyargs]
        names += [arguments.kwarg.arg] if arguments.kwarg else []
        names = [name for name in names if name not in ("self", "cls")]
        section = re.search(r"^Args:\n((?:    .*\n?)+)", docstring, re.MULTILINE)
        documented = re.findall(r"^    (\w+) \(.+?\): \S", section[1], re.MULTILINE) if section else []
        if documented != names:
            message = "%s: Args has [%s] instead of [%s]" % (function.name, ", ".join(documented), ", ".join(names))
            problems.append((function.lineno, message))

        nodes = own_nodes(function)
        gives = any(isinstance(node, (ast.Yield, ast.YieldFrom)) for node in nodes)
        gives = gives or any(isinstance(node, ast.Return) and node.value is not None for node in nodes)
        if gives != bool(re.search(r"^(Returns|Yields):\n    \S", docstring, re.MULTILINE)):
            message = "%s: Returns is %s" % (function.name, "missing" if gives else "not needed")
            problems.append((function.lineno, message))

    for token in tokenize.generate_tokens(io.StringIO(text).readline):
        if token.type == tokenize.COMMENT and token.start[0] in inside:
            problems.append((token.start[0], "comment inside a function body"))
    return problems


# ----------------------------------------------------------------- clang tools


def run_format(paths):
    """Check that clang-format changes nothing.

    Args:
        paths (list): paths of the C files

    Returns:
        list: problems, as (path, line, message)

    """
    command = ["clang-format", "--dry-run", "-Werror", "--ferror-limit=0"] + paths
    result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    found = re.findall(r"^(.+?):(\d+):\d+: error: ", result.stderr, re.MULTILINE)
    if result.returncode and not found:
        return [("clang-format", 0, result.stderr.strip())]
    return [(path, int(line), "clang-format would change this") for path, line in found]


def machine_names(texts):
    """List the names that belong to a machine: a function or a variable of the user is written as the machine file names it.

    Args:
        texts (dict): content of each C file, by path

    Returns:
        set: names given to CS_ACTION and CS_EVALUATION, and those of the machine files of the tests and of the examples

    """
    names = {name for text in texts.values() for name in re.findall(r"\bCS_(?:ACTION|EVALUATION)\((\w+)\)", text)}
    command = ["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard", "project/*.json", "examples/*.json"]
    listed = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, check=True).stdout
    for path in listed.split("\0"):
        if path and os.path.exists(os.path.join(ROOT, path)):
            with open(os.path.join(ROOT, path), encoding="utf-8") as file:
                names.update(re.findall(r'"([A-Za-z_]\w*)"', file.read()))
    return names


def run_tidy(path, text, stand_ins, allowed):
    """Look for the names that clang-tidy refuses in a file and in the headers it includes.

    Args:
        path (str): path of the C file
        text (str): content of the file
        stand_ins (str): folder of the empty headers that take the place of the missing ones
        allowed (set): names that belong to a machine, whose case is free

    Returns:
        list: problems, as (path, line, message)

    """
    language = ["-xc++", "-std=c++17"] if path.endswith((".cpp", ".hpp")) else ["-xc", "-std=c11"]
    command = ["clang-tidy", "--quiet", path, "--"] + language + CLANG_FLAGS + ["-I" + stand_ins]
    result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    is_partial = any(re.search(r'#include ["<]%s[">]' % re.escape(name), text) for name in MISSING_HEADERS)

    problems = []
    for where, line, message, check in re.findall(r"^(.+?):(\d+):\d+: \w+: (.*) \[([\w.,-]+)\]$", result.stdout, re.MULTILINE):
        where = os.path.relpath(os.path.join(ROOT, where), ROOT)
        if "readability-identifier-naming" in check:
            refused = REFUSED_NAME.fullmatch(message)
            if not is_vendored(where) and not (refused and refused.group(1) in allowed):
                problems.append((where, int(line), message))
        elif not is_partial:
            problems.append((where, int(line), "clang-tidy cannot read the file: " + message))
    if result.returncode and not problems and not is_partial:
        problems.append((path, 0, "clang-tidy failed: " + result.stderr.strip()))
    return problems


# ------------------------------------------------------------------------ ruff


def run_ruff(paths):
    """Check that ruff would change nothing, and finds nothing, with the settings of the Python package.

    Args:
        paths (list): paths of the Python files

    Returns:
        list: problems, as (path, line, message)

    """
    settings = ["--no-cache", "--config", RUFF_SETTINGS]
    problems = []
    for command, pattern in ((["format", "--diff"], r"^--- (.+?)()$()"), (["check", "--output-format", "concise"], r"^(.+?):(\d+):\d+: (.+)$")):
        result = subprocess.run(["ruff"] + command + settings + paths, cwd=ROOT, capture_output=True, text=True)
        found = re.findall(pattern, result.stdout, re.MULTILINE)
        problems += [(path, int(line or 0), "ruff: " + (message or "ruff format would change this file")) for path, line, message in found]
        if result.returncode and not found:
            problems.append(("ruff", 0, "failed: " + result.stderr.strip()))
    return problems


# ------------------------------------------------------------------------ main


def is_vendored(path):
    """Tell whether a file is third-party code.

    Args:
        path (str): path from the root of the repository

    Returns:
        bool: True if a folder of the path is named vendor

    """
    return "vendor" in path.split(os.sep)


def source_files():
    """Read the source files of the repository, tracked or not, except the ignored ones.

    Returns:
        dict: content of each file, by path from the root of the repository

    """
    command = ["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard"]
    listed = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, check=True).stdout
    texts = {}
    for path in sorted(set(listed.split("\0"))):
        is_source = path.endswith(C_FILES + HASH_FILES + (".py",))
        if is_source and not is_vendored(path) and os.path.exists(os.path.join(ROOT, path)):
            with open(os.path.join(ROOT, path), encoding="utf-8") as file:
                texts[path] = file.read()
    return texts


def main():
    """Check everything and print the problems.

    Returns:
        int: 1 if there is a problem, 0 otherwise

    """
    texts = source_files()
    c_texts = {path: text for path, text in texts.items() if path.endswith(C_FILES)}
    problems = [(path, line, message) for path, text in texts.items() for line, message in check_header(path, text)]
    problems += check_c(c_texts)
    allowed = machine_names(c_texts)
    for path, text in texts.items():
        if path.endswith(".py"):
            tree = ast.parse(text)
            problems += [(path, line, message) for line, message in check_python(text) + check_python_names(tree, allowed) + check_raises(tree)]

    try:
        problems += run_format(list(c_texts))
        with tempfile.TemporaryDirectory() as folder, concurrent.futures.ThreadPoolExecutor() as pool:
            for name in MISSING_HEADERS:
                open(os.path.join(folder, name), "w").close()
            for found in pool.map(lambda item: run_tidy(item[0], item[1], folder, allowed), c_texts.items()):
                problems += found
    except FileNotFoundError as error:
        problems.append((error.filename, 0, "not installed: the check is not complete"))
    try:
        problems += run_ruff([path for path in texts if path.endswith(".py")])
    except FileNotFoundError as error:
        problems.append((error.filename, 0, "not installed: the check of Python is not complete (pip install ruff)"))

    for path, line, message in sorted(set(problems)):
        print("%s:%d: %s" % (path, line, message))
    print("%d files checked, %d problems" % (len(texts), len(set(problems))))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
