#!/usr/bin/env python3
"""An original whose records have a gap is left out of the world check, and of nothing
else: the four limits on that."""
import os
import sys
import unittest
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import world_check                                              # noqa: E402

GAP = "no telling how long ships lived in step 8 of {}"
THERE = "Alpha's ship is not in the record of server in step 6 of {}"
NOTHING = "Alpha's ship is not in the record of server in step 6, nor any ship of {}"


def against(reasons, originals=8):
    """(why ours does not count, runs left out) with these reasons, by folder name."""
    names = [f"o{i}" for i in range(originals)]
    with mock.patch.object(world_check, "views_of", lambda f: f), \
            mock.patch.object(world_check, "longest",
                              lambda v: ({}, {q: 0 for q in ("place", "speed", "hull",
                                                             "shields", "systems",
                                                             "missing")} | {"place": 1})), \
            mock.patch.object(world_check, "unseen",
                              lambda f, *a: [r.format(f) for r in reasons.get(f, [])]):
        left = []
        out = world_check.against_originals(names, "ours", [{"Alpha"}], left=left)
    return out, [folder for folder, _ in left]


class Gaps(unittest.TestCase):
    def test_only_a_missing_record_leaves_a_run_out(self):
        self.assertEqual(against({"o1": [GAP]}), ([], ["o1"]))
        self.assertEqual(against({"o1": [NOTHING]}), ([], ["o1"]))
        # The record is there and the ship is not: a reading, also beside a gap.
        for reasons in ([THERE], [GAP, THERE]):
            out, left = against({"o1": reasons})
            self.assertTrue(out)
            self.assertEqual(left, [])

    def test_five_stay_and_one_in_four_at_most_goes(self):
        self.assertEqual(against({"o0": [GAP], "o1": [GAP]})[1], ["o0", "o1"])
        for reasons, n in (({"o0": [GAP], "o1": [GAP], "o2": [GAP]}, 8),   # over a quarter
                           ({"o0": [GAP]}, 5)):                            # four left
            out, left = against(reasons, n)
            self.assertTrue(out)
            self.assertEqual(left, [])
        self.assertEqual(against({"o0": [GAP]}, 6)[1], ["o0"])

    def test_ours_is_never_left_out(self):
        out, left = against({"ours": [GAP]})
        self.assertEqual((out, left), ([GAP.format("ours")], []))


if __name__ == "__main__":
    ran = unittest.main(exit=False).result
    print(f"{ran.testsRun - len(ran.failures) - len(ran.errors)}/{ran.testsRun} passed")
    raise SystemExit(not ran.wasSuccessful())
