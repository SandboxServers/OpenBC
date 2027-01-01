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

    def test_two_torpedoes_more_or_less_differ(self):
        theirs = [run(row(1, "200"), row(11, "198"))] * 3
        wrong = tube_counts.compare(theirs, [run(row(1, "200"), row(11, "196"))] * 3)
        self.assertEqual([(w[1], w[3]) for w in wrong], [(1, "left")])
        self.assertEqual(tube_counts.compare(theirs, [run(row(1, "200"), row(11, "197"))] * 3), [])

    def test_one_run_of_ours_is_enough_to_differ(self):
        same = run(row(1, "200"))
        self.assertTrue(tube_counts.compare([same] * 3, [same, same, run(row(1, "197"))]))

    def test_how_many_tubes_are_loaded_not_which(self):
        theirs = [run(row(1, "200", "1,1,0,0"))] * 3
        self.assertEqual(tube_counts.compare(theirs, [run(row(1, "200", "0,0,1,1"))]), [])
        self.assertTrue(tube_counts.compare([run(row(1, "200", "0,0,0,0"))],
                                            [run(row(1, "200", "1,1,1,0"))]))

    def test_a_ship_only_one_side_knows(self):
        self.assertTrue(tube_counts.compare([run(row(1, "200"))], [run()]))


if __name__ == "__main__":
    unittest.main()
