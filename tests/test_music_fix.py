#!/usr/bin/env python3
"""openbc-play --music-fix: tools/steady_clock/scripts/site.py.

The game runs it with Python 1.5; here it runs against a stand-in for the
condition it changes.
"""
import builtins
import os
import runpy
import sys
import types
import unittest

SITE = os.path.join(os.path.dirname(os.path.abspath(__file__)), os.pardir,
                    "tools", "steady_clock", "scripts", "site.py")
NAME = "Conditions.ConditionInRange"


class Status:
    def __init__(self):
        self.said = []

    def SetStatus(self, value):
        self.said.append(value)


def condition_class():
    class ConditionInRange:
        def __init__(self):
            self.pCodeCondition = Status()
            self.registered = 1
            self.spheres = 0

        def GroupChanged(self, event):
            self.registered += 1

        def SetupProximitySphere(self):
            self.spheres += 1

    return ConditionInRange


class MusicFix(unittest.TestCase):
    def setUp(self):
        self.real = builtins.__import__
        sys.modules["__builtin__"] = builtins
        self.module = types.ModuleType(NAME)
        self.module.ConditionInRange = condition_class()
        parent = types.ModuleType("Conditions")
        parent.ConditionInRange = self.module
        sys.modules["Conditions"] = parent
        sys.modules[NAME] = self.module
        runpy.run_path(SITE)

    def tearDown(self):
        builtins.__import__ = self.real
        for name in ("__builtin__", "Conditions", NAME):
            sys.modules.pop(name, None)

    def test_unchanged_until_the_condition_is_imported(self):
        one = self.module.ConditionInRange()
        one.GroupChanged(None)
        self.assertEqual(one.registered, 2)

    def test_a_changed_group_registers_nothing_again(self):
        one = self.module.ConditionInRange()
        __import__(NAME)
        __import__(NAME)
        for _ in range(3):
            one.GroupChanged(None)
        self.assertEqual(one.registered, 1)
        self.assertEqual(one.spheres, 3)
        self.assertEqual(one.pCodeCondition.said, [0, 0, 0])
        self.assertEqual((one.iNumInside, one.lsInsideObjects), (0, []))
        self.assertEqual(self.module.ConditionInRange.openbc_looked_again, 3)

    def test_a_condition_of_another_kind_is_left_alone(self):
        class Other:
            def GroupChanged(self, event):
                return "theirs"

        self.module.ConditionInRange = Other
        __import__(NAME)
        self.assertEqual(Other().GroupChanged(None), "theirs")


if __name__ == "__main__":
    unittest.main()
