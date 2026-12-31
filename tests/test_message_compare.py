#!/usr/bin/env python3
"""tools/message_compare.py: reading messages and telling two runs apart."""
import collections
import os
import struct
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import message_compare as mc                                # noqa: E402

SHIP = 0x3FFFFFFF


def creation(name, seat, ship):
    body = bytes([3, seat, seat + 1]) + struct.pack("<iiB", 0x8008, ship, 5) + bytes(35)
    return body + bytes([len(name)]) + name.encode() + bytes([3]) + b"Set" + bytes([0xFF, 0x64])


def step(what, **codes):
    return what, {int(code[1:], 16): collections.Counter(said) for code, said in codes.items()}


def said(text, way="S>C", player="Beta", reliable=True):
    return mc.Said(way, player, reliable, text)


class Compare(unittest.TestCase):
    def setUp(self):
        self.who = mc.Who()
        self.who.learn(creation("Alpha", 0, SHIP))
        self.who.learn(creation("Beta", 1, SHIP + 0x40000))

    def test_numbers_are_put_as_whose_they_are(self):
        self.assertEqual(self.who.obj(SHIP), "Alpha's ship")
        self.assertEqual(self.who.obj(SHIP + 0x40000 + 14), "Beta's ship part 14")
        self.assertEqual(self.who.obj(SHIP + 0x40000 + 0x500), "an object of Beta")
        self.assertEqual(self.who.player(2), "Beta")

    def test_a_ships_creation_and_a_score_are_read(self):
        self.assertEqual(mc.fields(creation("Alpha", 0, SHIP), self.who),
                         "seat 0 class 0x8008 Alpha's ship species 5 name Alpha in Set "
                         "systems ff64")
        score = bytes([0x37]) + struct.pack("<iiii", 2, 1, 0, 1200)
        self.assertEqual(mc.fields(score, self.who), "Beta kills 1 deaths 0 score 1200")

    def test_a_switch_names_its_system_and_state(self):
        body = bytes([0x0A]) + struct.pack("<iIii", 0x104, 0x8000DD, 0, SHIP + 14) + b"\x01"
        self.assertEqual(mc.fields(body, self.who),
                         "class 0x104 event 0x8000dd from 0 to Alpha's ship part 14 01")

    def test_a_message_over_a_step_s_edge_is_no_difference(self):
        a = [step("one", c14=[said("x")]), step("two")]
        b = [step("one"), step("two", c14=[said("x")])]
        self.assertEqual(mc.compare(a, b)[0x14][1], 0)

    def test_one_that_never_came_or_came_unreliably_is(self):
        a = [step("one", c14=[said("x")])]
        self.assertEqual(mc.compare(a, [step("one")])[0x14][1], 1)
        b = [step("one", c14=[said("x", reliable=False)])]
        self.assertEqual(mc.compare(a, b)[0x14][1], 1)

    def test_more_of_the_same_is_only_a_count(self):
        a = [step("one", c14=[said("x")])]
        b = [step("one", c14=[said("x"), said("x")])]
        self.assertEqual(mc.compare(a, b)[0x14][1:3], [0, 1])

    def test_two_kinds_that_change_places_are_counted(self):
        def run(first, second):
            return [("one", {mc.ORDER: collections.Counter(
                {said(first): 1, said(second): 2})})]
        same = mc.turned_round(run("3", "6"), run("3", "6"))
        self.assertEqual(same[("Beta", 3, 6)], [1, 0])
        self.assertEqual(mc.turned_round(run("3", "6"), run("6", "3"))[("Beta", 3, 6)], [1, 1])

    def test_checks_are_named(self):
        self.assertEqual(mc.check_ids(0x03), "TX-0x03 RX-CREATE_PLAYER_OBJECT")
        self.assertEqual(mc.check_ids(0x36), "TX-0x36")


if __name__ == "__main__":
    ran = unittest.main(exit=False).result
    bad = len(ran.failures) + len(ran.errors)
    print(f"{ran.testsRun - bad}/{ran.testsRun} passed")
    sys.exit(1 if bad else 0)
