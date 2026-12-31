#!/usr/bin/env python3
"""roster_table.py reads no ship after its death."""
import unittest

import roster_table


def step(what, ident="1", hull="50", dead="0"):
    ship = {"id": ident, "hull": hull, "shields": "1,1,1,1,1,1", "dead": dead}
    return {"what": what, "alpha": {"ships": {"Beta": ship}}}


def run(*steps):
    return {"scene": "roster1", "steps": list(steps),
            "health": {w: [None] * len(steps) for w in ("Alpha", "Beta")},
            "died": {w: roster_table.died(steps, w) for w in ("Alpha", "Beta")}}


class Deaths(unittest.TestCase):
    def test_a_wreck_and_the_ship_that_comes_back_are_not_read(self):
        r = run(step("order Alpha attack Beta"), step("wait", dead="1"), step("wait", "2"))
        self.assertIn("Beta hull", roster_table.readings(r, 0))
        for i in (1, 2):
            self.assertNotIn("Beta hull", roster_table.readings(r, i))
            self.assertEqual(roster_table.readings(r, i)["Beta died"], 1.0)

    def test_a_ship_the_scene_asks_for_is_read(self):
        # it may show at the asking step or at the one after
        r = run(step("wait", dead="1"), step("ship Beta nebula"), step("wait", "2"),
                step("wait", "2"))
        self.assertEqual(r["died"]["Beta"], [True, False, False, False])

    def test_a_death_the_original_does_not_have_differs(self):
        lives = run(step("order Alpha attack Beta"), step("wait"))
        dies = run(step("order Alpha attack Beta"), step("wait", dead="1"))
        found = roster_table.differing([lives] * 3, [dies] * 3, range(2))
        self.assertEqual(sorted(found), [(1, "Beta died")])


if __name__ == "__main__":
    unittest.main()
