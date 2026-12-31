import json
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import places_compare                                       # noqa: E402


def run(folder, place="Albirea3", at=(0.0, 0.0, 0.0), age=0.1):
    """A run of one step: Beta sees Alpha at `at` in `place`, `age` seconds before it ends."""
    os.makedirs(folder)
    with open(os.path.join(folder, "steps.json"), "w", encoding="utf-8") as f:
        json.dump([{"what": "warpbutton", "began": 100.0, "ended": 110.0}], f)
    with open(os.path.join(folder, "beta.log"), "w", encoding="latin-1") as f:
        f.write("\t".join(["1", f"{110.0 - age:.3f}", "in", place, "Alpha",
                           *[str(v) for v in at], "*"]) + "\n")
    return folder


class PlacesCompare(unittest.TestCase):
    def compare(self, **ours):
        with tempfile.TemporaryDirectory() as top:
            stock = [places_compare.read(run(os.path.join(top, f"s{i}"), at=(i * 40.0, 0, 0)))
                     for i in range(3)]
            mine = [places_compare.read(run(os.path.join(top, "o"), **ours))]
        return places_compare.compare(stock, mine, ["warpbutton"])

    def test_an_arrival_within_the_random_spread_is_alike(self):
        self.assertEqual(self.compare(at=(-200.0, 50, 0)), [])

    def test_far_out_and_wrong_place_differ(self):
        self.assertIn("26000", self.compare(at=(0.0, 26000, 0))[0])
        self.assertIn("in Albirea1, the original Albirea3", self.compare(place="Albirea1")[0])

    def test_originals_thrown_in_different_directions(self):
        with tempfile.TemporaryDirectory() as top:
            stock = [places_compare.read(run(os.path.join(top, f"s{i}"), at=at)) for i, at in
                     enumerate([(17000.0, 0, 0), (0, 17000.0, 0), (-17000.0, 0, 0)])]
            mine = [places_compare.read(run(os.path.join(top, "o")))]
        self.assertIn("0 from the middle", places_compare.compare(stock, mine, ["warpbutton"])[0])

    def test_an_old_line_says_nothing(self):
        with tempfile.TemporaryDirectory() as top:
            with self.assertRaises(ValueError):
                places_compare.read(run(os.path.join(top, "r"), age=5.0))


if __name__ == "__main__":
    done = unittest.main(exit=False).result
    good = done.testsRun - len(done.failures) - len(done.errors)
    print(f"{good}/{done.testsRun} passed")
    raise SystemExit(good != done.testsRun)
