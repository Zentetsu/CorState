"""
File: test_layers.py
Created Date: Tuesday, December 22nd 2026, 9:14:14 pm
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

"""The layers of python/ARCHITECTURE.md: a module imports only those of the layers below its own."""

import ast
import os
import re
import unittest

import corstate

PACKAGE = os.path.dirname(os.path.abspath(corstate.__file__))
DOCUMENT = os.path.join(os.path.dirname(PACKAGE), "ARCHITECTURE.md")


class LayersTest(unittest.TestCase):
    """Compares the table of the document with the imports."""

    def test_imports(self):
        """Every module is in the table, and its imports go down."""
        with open(DOCUMENT, encoding="utf-8") as file:
            layers = {name: int(layer) for layer, name in re.findall(r"^\| (\d) \| `(\w+)\.py`", file.read(), re.MULTILINE)}
        modules = {name[:-3] for name in os.listdir(PACKAGE) if name.endswith(".py") and name != "__init__.py"}
        self.assertEqual(set(layers), modules)

        for name in modules:
            with open(os.path.join(PACKAGE, name + ".py"), encoding="utf-8") as file:
                tree = ast.parse(file.read())
            used = {node.module for node in ast.walk(tree) if isinstance(node, ast.ImportFrom) and node.level == 1 and node.module}
            for other in used:
                self.assertLess(layers[other], layers[name], f"{name} imports {other}")


if __name__ == "__main__":
    unittest.main()
