# -*- coding: utf-8 -*-
"""Reloading the panel must forget every module of the panel.

One that stays in sys.modules is the version Maya loaded first. The panel of
30 December called a sender from before it: "send() got an unexpected keyword
argument 'worked_out'", until Maya was restarted.
"""

import ast
import glob
import os
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))


def forgotten():
    """The prefixes reload_panel.py takes out of sys.modules."""
    with open(os.path.join(HERE, "reload_panel.py"), encoding="utf-8") as source:
        tree = ast.parse(source.read())
    for node in ast.walk(tree):
        if isinstance(node, ast.Assign) and node.targets[0].id == "_PANEL_MODULES":
            return tuple(ast.literal_eval(node.value))
    raise AssertionError("reload_panel.py names no _PANEL_MODULES")


def imported_by_the_panel():
    """Every hexapod module a file of the panel imports, tests and tools left out."""
    names = set()
    for path in glob.glob(os.path.join(HERE, "hexapod_*.py")):
        names.add(os.path.splitext(os.path.basename(path))[0])
        with open(path, encoding="utf-8") as source:
            tree = ast.parse(source.read())
        for node in ast.walk(tree):
            if isinstance(node, ast.Import):
                names.update(alias.name for alias in node.names)
            elif isinstance(node, ast.ImportFrom) and node.module:
                names.add(node.module)
    return {name for name in names if name.startswith("hexapod_")}


class Reload(unittest.TestCase):
    def test_the_sender_is_among_what_the_panel_imports(self):
        self.assertIn("hexapod_pose_sender", imported_by_the_panel())

    def test_every_module_of_the_panel_is_forgotten(self):
        prefixes = forgotten()
        left = sorted(n for n in imported_by_the_panel() if not n.startswith(prefixes))
        self.assertEqual(left, [], "reload_panel.py would keep the old version of these")


if __name__ == "__main__":
    unittest.main()
