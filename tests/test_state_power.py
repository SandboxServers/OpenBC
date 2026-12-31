#!/usr/bin/env python3
"""tools/state_power.py: reading power settings out of state updates."""
import os
import struct
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import state_power                                          # noqa: E402

SYSTEMS = [("Hull", "base", 0), ("Shield Generator", "shield", 0), ("Sensor Array", "powered", 0),
           ("Warp Core", "power", 0), ("Impulse Engines", "powered", 2)]


def update(flags, fields):
    return bytes([0x1C]) + struct.pack("<if", 0x3FFFFFFF, 10.0) + bytes([flags]) + fields


class StatePower(unittest.TestCase):
    def test_a_window_is_read_with_its_shared_bits(self):
        # From the shield on: its bit opens the shared byte (three bits, two set).
        window = bytes([1, 0xFF, (3 << 5) | 0b011, 110]) + bytes([0xFF] * 6)
        window += bytes([0xFF, 0x9C])                      # sensors, -100
        window += bytes([0xFF, 200, 100])                  # warp core: two batteries
        window += bytes([0xFF, 0xFF, 0xFF])                # impulse, two engines, no setting
        self.assertEqual(state_power.health(update(0x20, window), SYSTEMS)[1],
                         [(1, 110), (2, -100), (4, None)])

    def test_what_stands_before_the_window_is_passed_over(self):
        fields = bytes(12) + bytes([(1 << 5)]) + bytes(3 + 3 + 2)
        fields += bytes([2, 0xFF, (1 << 5) | 1, 75])
        self.assertEqual(state_power.health(update(0x3D, fields), SYSTEMS)[1], [(2, 75)])

    def test_the_settings_a_game_sends(self):
        self.assertEqual(state_power.asked(update(0x80, bytes([4, 255, 2, 50])), SYSTEMS),
                         [(4, 255), (2, 50)])
        self.assertEqual(state_power.asked(update(0x20, b""), SYSTEMS), [])

    def test_every_ship_of_the_data_has_its_list(self):
        lists = state_power.ship_lists()
        self.assertGreater(len(lists), 10)
        self.assertTrue(all(any(kind == "shield" for _, kind, _ in systems)
                            for species, systems in lists.items() if species <= 8))

    def test_repeats_are_folded(self):
        self.assertEqual(state_power.fold([100, 100, 125, 125, 100]), (100, 125, 100))


if __name__ == "__main__":
    ran = unittest.main(exit=False).result
    bad = len(ran.failures) + len(ran.errors)
    print(f"{ran.testsRun - bad}/{ran.testsRun} passed")
    sys.exit(1 if bad else 0)
