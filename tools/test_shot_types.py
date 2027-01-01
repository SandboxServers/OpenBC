#!/usr/bin/env python3
"""shot_types.py measures a torpedo's speed and turning, and says when they differ."""
import math
import unittest

import shot_types


def track(speed, turn, seconds=2.0, step=0.1):
    at, heading, out = (0.0, 0.0, 0.0), 0.0, []
    for i in range(int(seconds / step) + 1):
        out.append((i * step, at))
        heading += math.radians(turn * step)
        at = (at[0] + speed * step * math.cos(heading), at[1] + speed * step * math.sin(heading), 0.0)
    return out


def run(speed=30.0, turn=0.0, damage=500.0, kind="PhotonTorpedo"):
    return {("alpha", k): v for k, v in shot_types.measure([(kind, damage, track(speed, turn))]).items()}


class Flight(unittest.TestCase):
    def test_speed_turning_and_life(self):
        got = run(speed=35.0, turn=20.0)["alpha", "PhotonTorpedo"]
        self.assertAlmostEqual(got["speed"], 35.0, delta=0.05)
        self.assertAlmostEqual(got["turn"], 20.0, delta=0.5)
        self.assertAlmostEqual(got["life"], 2.0, places=6)

    def test_the_original_against_itself_agrees(self):
        self.assertEqual(shot_types.compare([run()] * 3, [run()] * 3), ([], []))

    def test_slower_turning_otherwise_or_weaker_differs(self):
        for ours, value in ((run(speed=27.0), "speed"), (run(turn=15.0), "turn"),
                            (run(damage=501.0), "damage")):
            wrong, _ = shot_types.compare([run()] * 3, [ours] * 3)
            self.assertIn(value, [w[2] for w in wrong])

    def test_a_projectile_one_side_never_had(self):
        _, lacking = shot_types.compare([run()], [run(kind="Disruptor")])
        self.assertEqual(len(lacking), 2)


if __name__ == "__main__":
    unittest.main()
