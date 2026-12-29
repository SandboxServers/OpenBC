import json
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import turn_hits                                            # noqa: E402


def put(folder, name, text):
    with open(os.path.join(folder, name), "w", encoding="utf-8") as f:
        f.write(text)


class TurnHits(unittest.TestCase):
    def test_clock_and_server_of_a_slowed_run(self):
        """The server comes from run.json whatever the folder is called, and the way to it
        over a slowed line is not counted as part of the clocks' difference."""
        with tempfile.TemporaryDirectory() as run:
            put(run, "run.json", json.dumps({"server": "ours", "link": [40, 90]}))
            put(run, "alpha.log", "0\t1000.0\tact\tfire primary 1\tx\n")
            put(run, "server.log",
                "[00:00:10.000] slot=1 dispatch opcode=0x07 (StartFiring)\n")
            self.assertEqual(turn_hits.about(run)["server"], "ours")
            self.assertAlmostEqual(turn_hits.our_zero(run, "Alpha"), 990.065, places=6)

    def test_no_pose_across_a_gap(self):
        rows = [(5.0, 0.0, 0.0, 0.0, 1.0), (10.4, 1.0, 0.0, 0.0, 1.0),
                (10.6, 3.0, 0.0, 0.0, 1.0), (50.0, 9.0, 0.0, 0.0, 1.0)]
        times = [r[0] for r in rows]
        self.assertEqual(turn_hits.pose_at(rows, times, 10.5)[0], 2.0)
        for t in (8.0, 30.0, 60.0, 1.0):
            self.assertIsNone(turn_hits.pose_at(rows, times, t), t)

    def test_verdict(self):
        stock = [4.1, 4.2, 4.1]
        self.assertEqual(turn_hits.verdict({"stock": stock, "ours": [4.2, 4.3, 4.2]})[0],
                         "MATCHED")
        self.assertEqual(turn_hits.verdict({"stock": stock, "ours": [4.4, 4.5, 4.4]})[0],
                         "DIFFERENT")
        self.assertEqual(turn_hits.verdict({"stock": stock, "ours": [4.1]})[0], "TOO FEW")

    def test_a_folder_counts_once(self):
        self.assertEqual(len(turn_hits.once(["x", "x/", "./x", "y"])), 2)


if __name__ == "__main__":
    done = unittest.main(exit=False).result
    good = done.testsRun - len(done.failures) - len(done.errors)
    print(f"{good}/{done.testsRun} passed")
    raise SystemExit(good != done.testsRun)
