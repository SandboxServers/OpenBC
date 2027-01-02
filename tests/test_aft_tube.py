"""tools/aft_tube.py: the tube's lowest health, which runs count, and the test between two servers."""
import contextlib
import io
import json
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import aft_tube                                             # noqa: E402


def row(seconds, rear, tube, name="Alpha"):
    return "\t".join((str(int(seconds * 1000)), "ship", name, "100", f"100,{rear},100,100,100,100",
                      f"100|100|100|100|100|100,100,100,{tube}"))


def put(folder, name, rows, answer="done", hang=False):
    run = os.path.join(folder, name)
    os.mkdir(run)
    files = {"alpha.tsv": "\n".join(["wall_ms\tkind\tname\thull\tshields\tsubsystems", *rows]) + "\n",
             "run.json": json.dumps({"rc": 0}), "steps.json": json.dumps([{"answer": answer}])}
    if hang:
        files["hang.txt"] = "stopped"
    for file, text in files.items():
        with open(os.path.join(run, file), "w", encoding="utf-8") as f:
            f.write(text)
    return run


class AftTube(unittest.TestCase):
    def test_lowest_in_twenty_seconds_from_the_first_damage(self):
        with tempfile.TemporaryDirectory() as folder:
            run = put(folder, "a1-shieldburst-ours-client", [
                row(1, 100, 100), row(2, 90, 100), row(3, 80, 50, "Beta"), row(10, 60, 97.5),
                row(22, 50, 96), row(22.1, 40, 90)])
            self.assertEqual(aft_tube.reading(run), (96.0, 50.0))

    def test_runs_that_do_not_count(self):
        with tempfile.TemporaryDirectory() as folder:
            rows = [row(1, 90, 99)]
            self.assertTrue(aft_tube.counts(put(folder, "a1-x-ours-client", rows)))
            self.assertFalse(aft_tube.counts(put(folder, "a2-x-ours-client", rows, answer="no ship")))
            self.assertFalse(aft_tube.counts(put(folder, "a3-x-ours-client", rows, hang=True)))

    def test_mann_whitney(self):
        self.assertEqual(aft_tube.mann_whitney([1, 1], [1, 1]), 1.0)
        # five against five, none overlapping: U 0, spread 275 / 12, z 12 / 4.787
        self.assertAlmostEqual(aft_tube.mann_whitney([1, 2, 3, 4, 5], [6, 7, 8, 9, 10]), 0.01219, 4)

    def test_nothing_is_judged_before_the_set_is_complete(self):
        with tempfile.TemporaryDirectory() as folder:
            for server in ("stock", "ours"):
                put(folder, f"a1-shieldburst-{server}-client", [row(1, 90, 99)])
                put(folder, f"ab1-shieldburst-{server}-client", [row(1, 90, 99)])   # another tag
            said = io.StringIO()
            with contextlib.redirect_stdout(said):
                self.assertEqual(aft_tube.main([folder, "a", "--pairs", "2"]), 1)
                self.assertNotIn("p =", said.getvalue())
                self.assertEqual(aft_tube.main([folder, "a"]), 0)
            self.assertIn("p = 1.0000", said.getvalue())


if __name__ == "__main__":
    done = unittest.main(exit=False).result
    good = done.testsRun - len(done.failures) - len(done.errors)
    print(f"{good}/{done.testsRun} passed")
    raise SystemExit(good != done.testsRun)
