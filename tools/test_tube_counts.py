#!/usr/bin/env python3
"""tube_counts.py reads what was last said by each step's end and takes counts exactly."""
import unittest

import tube_counts


def row(clock, left, ready="1,1"):
    return (clock, "Alpha", {"ammo": "0", "left": left, "ready": ready})


def run(*rows):
    return {("alpha", *k): v for k, v in tube_counts.at_steps(list(rows), [10.0, 20.0]).items()}


class Counts(unittest.TestCase):
    def test_the_last_line_by_the_end_of_each_step(self):
        got = run(row(1, "200"), row(9, "199"), row(11, "198"), row(21, "197"))
        self.assertEqual(got["alpha", 0, "Alpha", "left"], "199")
        self.assertEqual(got["alpha", 1, "Alpha", "left"], "198")

    def test_originals_that_agree_leave_no_width(self):
        theirs = [run(row(1, "200"), row(11, "198"))] * 3
        wrong = tube_counts.compare(theirs, [run(row(1, "200"), row(11, "197"))] * 3)
        self.assertEqual([(w[1], w[3]) for w in wrong], [(1, "left")])

    def test_originals_one_apart_allow_one_and_no_more(self):
        theirs = [run(row(1, "200")), run(row(1, "200")), run(row(1, "199"))]
        self.assertEqual(tube_counts.widths(theirs), {"left": 1, "ready": 0})
        self.assertEqual(tube_counts.compare(theirs, [run(row(1, "198"))]), [])
        self.assertTrue(tube_counts.compare(theirs, [run(row(1, "197"))]))

    def test_the_range_of_all_original_runs_counts(self):
        theirs = [run(row(1, n)) for n in ("198", "199", "200")]
        for ours, differs in (("197", False), ("201", False), ("196", True), ("202", True)):
            self.assertEqual(bool(tube_counts.compare(theirs, [run(row(1, ours))])), differs, ours)

    def test_one_run_of_ours_is_enough_to_differ(self):
        same = run(row(1, "200"))
        self.assertTrue(tube_counts.compare([same] * 3, [same, same, run(row(1, "199"))]))

    def test_how_many_tubes_are_loaded_not_which(self):
        theirs = [run(row(1, "200", "1,1,0,0"))] * 3
        self.assertEqual(tube_counts.compare(theirs, [run(row(1, "200", "0,0,1,1"))]), [])
        self.assertTrue(tube_counts.compare([run(row(1, "200", "0,0,0,0"))] * 2,
                                            [run(row(1, "200", "1,0,0,0"))]))

    def test_a_ship_only_one_side_knows(self):
        self.assertTrue(tube_counts.compare([run(row(1, "200"))], [run()]))


if __name__ == "__main__":
    unittest.main()
