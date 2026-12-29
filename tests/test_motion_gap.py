import os
import struct
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import motion_gap                                           # noqa: E402


class MotionGap(unittest.TestCase):
    def test_position(self):
        """A whole position, then an offset: 127 is one along X, the short float 0x4000 is 1.0."""
        whole = b"\x1c" + bytes(8) + b"\x01" + struct.pack("<fff", 1, 2, 3) + b"\x20"
        self.assertEqual(motion_gap.position(whole), ((1.0, 2.0, 3.0), None))
        offset = b"\x1c" + bytes(8) + b"\x02" + struct.pack("<bbbH", 127, 0, 0, 0x4000)
        self.assertEqual(motion_gap.position(offset), (None, (1.0, 0.0, 0.0)))

    def test_curve_and_jump(self):
        track = motion_gap.Track()
        for i in range(12):                     # 7 units/s, a row a second
            track.add(float(i), (7.0 * i, 0.0, 0.0), True)
        track.add(12.0, (400.0, 0.0, 0.0), True)
        self.assertAlmostEqual(track.where(8.5)[0], 59.5, places=6)
        self.assertIsNone(track.where(20.0))
        self.assertFalse(track.fresh(9.0))
        self.assertTrue(track.fresh(13.0))
        # the row before a jump takes no slope from the one after it
        self.assertAlmostEqual(track.where(10.3)[0], 72.1, places=6)

    def test_matched(self):
        """A cell counts alike on both servers; one the other server lacks does not."""
        about = {"a": ("stock", "s"), "b": ("ours", "s")}
        one = lambda doing, miss: (1, 5, doing, miss, 0.0, 2.0)
        used = [("a", 0, 0, [one("turning", 1.0)] * 20 + [one("straight", 9.0)] * 20),
                ("b", 0, 0, [one("turning", 2.0)] * 80)]
        cells = motion_gap.matched(used, about)
        self.assertEqual(sorted(cells), ["turning"])
        count, pooled = cells["turning"]
        self.assertEqual((count, sum(w for _, w in pooled["ours"])), (1, 20.0))
        self.assertEqual(motion_gap.weighted(pooled["ours"], 0.5), 2.0)

    def test_half_and_half(self):
        """Ten of each and thirteen of each, weighted to the same, have one median."""
        pairs = lambda n, w: [(0.0, w)] * n + [(100.0, w)] * n
        for n in (10, 13, 26, 49):
            self.assertEqual(motion_gap.weighted(pairs(n, 10 / n), 0.5), 0.0, n)

    def test_verdict(self):
        about = {r: (r[0] == "s" and "stock" or "ours", "s") for r in ("s1", "s2", "o1")}
        one = lambda miss: (1, 5, "turning", miss, 0.0, 2.0)
        used = [("s1", 0, 0, [one(1.0)] * 40), ("s2", 0, 0, [one(2.0)] * 40),
                ("o1", 0, 0, [one(1.5)] * 40)]
        limit = motion_gap.limits(used, about)["turning"]
        self.assertEqual(limit, (2.0, 2.0))
        self.assertEqual(motion_gap.verdict((1.5, 1.5), limit), "MATCHED")
        self.assertEqual(motion_gap.verdict((1.5, 2.1), limit), "DIFFERENT")

    def test_no_cell_lost_in_a_drawing(self):
        """Nearly all the weight is in one cell of one run. A drawing without that run
        would leave the small cell's 100 to stand for the whole."""
        about = {"sa": ("stock", "a"), "sb": ("stock", "b"),
                 "oa": ("ours", "a"), "ob": ("ours", "b")}
        one = lambda miss: (1, 5, "turning", miss, 0.0, 2.0)
        used = [("sa", 0, 0, [one(0.0)] * 980), ("sb", 0, 0, [one(100.0)] * 20),
                ("oa", 0, 0, [one(50.0)] * 980), ("ob", 0, 0, [one(100.0)] * 20)]
        limit = motion_gap.limits(used, about)["turning"]
        self.assertEqual(limit, (0.0, 0.0))
        self.assertEqual(motion_gap.verdict((50.0, 50.0), limit), "DIFFERENT")

    def test_a_folder_counts_once(self):
        self.assertEqual(len(motion_gap.once(["x", "x", "./x", "y"])), 2)


if __name__ == "__main__":
    done = unittest.main(exit=False).result
    good = done.testsRun - len(done.failures) - len(done.errors)
    print(f"{good}/{done.testsRun} passed")
    raise SystemExit(good != done.testsRun)
