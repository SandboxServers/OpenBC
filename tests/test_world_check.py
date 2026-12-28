"""tools/world_check.py: finds what one player saw wrong, and nothing in a clean run."""
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import world_check                                         # noqa: E402

FIXTURE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "fixtures", "world",
                       "u1-respawn-thrown")
ALPHA, BETA = 0x3FFFFFFF, 0x4003FFFF
T0, SECONDS = 1000.0, 40


def state(number, t):
    """Where the made-up ships really are: Alpha rests, Beta flies at 6 units a second."""
    at = (0.0, 0.0, 0.0) if number == ALPHA else (6.0 * (t - T0), 15.0, 0.0)
    return {"at": at, "go": (0.0 if number == ALPHA else 6.0, 0.0, 0.0),
            "face": (0.0, 1.0, 0.0), "hull": 100.0 - (t - T0 if number == BETA else 0),
            "shields": [90.0] * 6, "systems": [100.0] * 4, "dead": "0"}


def row(n, t, number, s):
    name, player = ("Alpha", 2) if number == ALPHA else ("Beta", 3)
    hull = "*" if s["hull"] is None or s["hull"] >= 100 else f"{s['hull']:.2f}"
    ship = [n, f"{t:.3f}", "ship", name, str(number), str(player),
            *(f"{x:.3f}" for x in s["at"]), *(f"{x:.3f}" for x in s["go"]), hull,
            ",".join(f"{x:.2f}" for x in s["shields"]), s["dead"],
            " ".join(f"{x:.3f}" for x in s["face"])]
    parts = [n, f"{t:.3f}", "parts", str(number), "1",
             "|".join(f"{x:.2f}" for x in s["systems"]) + "|"]
    return "\t".join(map(str, ship)) + "\n" + "\t".join(map(str, parts)) + "\n"


def run(folder, change=None, views=("alpha", "beta", "server")):
    """A run of two games and the host. change(view, number, t, state) may alter what a
    game writes, or give None to have it say nothing of that ship."""
    delay = {"alpha": {ALPHA: 0.0, BETA: 0.8}, "beta": {ALPHA: 0.8, BETA: 0.0},
             "server": {ALPHA: 0.4, BETA: 0.4}}
    for i, view in enumerate(views):
        with open(os.path.join(folder, view + ".log"), "w", encoding="latin-1") as f:
            for n in range(SECONDS):
                t = T0 + n + 0.2 * i
                for number in (ALPHA, BETA):
                    s = state(number, t - delay[view][number])
                    if change:
                        s = change(view, number, t - T0, s)
                    if s is not None:
                        f.write(row(n, t, number, s))


def checked(change=None, **kw):
    with tempfile.TemporaryDirectory() as folder:
        run(folder, change, **kw)
        episodes, looked, _ = world_check.check(world_check.views_of(folder))
    return [(e.quantity, e.seer, e.ship) for e in episodes], looked, episodes


def spoil(seer, ship, start, end, **what):
    def change(view, number, t, s):
        if view == seer and number == ship and start <= t < end:
            return None if "gone" in what else {**s, **what}
        return s
    return change


class WorldCheck(unittest.TestCase):
    def test_clean_run_is_clean_and_everything_is_looked_at(self):
        found, looked, _ = checked()
        self.assertEqual(found, [])
        self.assertEqual(world_check.blind(looked), [])

    def test_each_kind_of_disagreement_is_found(self):
        wrong = {"place": {"at": (500.0, 15.0, 0.0)}, "speed": {"go": (700.0, 0.0, 0.0)},
                 "facing": {"face": (1.0, 0.0, 0.0)}, "hull": {"hull": 40.0},
                 "shields": {"shields": [90.0] * 5 + [10.0]},
                 "systems": {"systems": [100.0] * 3 + [20.0]}, "missing": {"gone": True}}
        for quantity, what in wrong.items():
            with self.subTest(quantity):
                found, _, episodes = checked(spoil("alpha", BETA, 10, 20, **what))
                self.assertEqual(found, [(quantity, "alpha", BETA)])
                self.assertAlmostEqual(episodes[0].end - episodes[0].start, 9.0, delta=1.5)

    def test_a_short_jump_far_away_is_told_of(self):
        found, _, _ = checked(spoil("alpha", BETA, 10, 11, at=(900.0, 15.0, 0.0)))
        self.assertEqual(found, [("place", "alpha", BETA)])

    def test_leftover_ship(self):
        def change(view, number, t, s):
            # Beta's ship ends at 20 s; only Alpha goes on listing it as alive.
            if number == BETA and t >= 20 and view != "alpha":
                return None
            return s
        found, _, _ = checked(change)
        self.assertIn(("leftover", "alpha", BETA), found)

    def test_two_ships_of_one_player(self):
        with tempfile.TemporaryDirectory() as folder:
            run(folder)
            with open(os.path.join(folder, "alpha.log"), "a", encoding="latin-1") as f:
                for n in range(10, 30):
                    f.write(row(n, T0 + n, BETA + 30, state(BETA, T0 + n - 0.8)))
            episodes = world_check.check(world_check.views_of(folder))[0]
        self.assertIn(("twice", "alpha"), [(e.quantity, e.seer) for e in episodes])

    def test_one_number_for_two_ships(self):
        with tempfile.TemporaryDirectory() as folder:
            run(folder)
            with open(os.path.join(folder, "server.log"), "a", encoding="latin-1") as f:
                for n in range(10, 30):
                    line = row(n, T0 + n + 0.4, ALPHA, state(ALPHA, T0 + n))
                    f.write(line.replace("\tAlpha\t", "\tStarbase\t"))
            episodes = world_check.check(world_check.views_of(folder))[0]
        self.assertIn("clash", [e.quantity for e in episodes])

    def test_a_number_used_again_later_is_no_clash(self):
        with tempfile.TemporaryDirectory() as folder:
            run(folder)
            with open(os.path.join(folder, "server.log"), "a", encoding="latin-1") as f:
                for start, name in ((100, "Gamma"), (200, "Alpha")):
                    for n in range(start, start + 20):
                        line = row(n, T0 + n, ALPHA, state(ALPHA, T0 + n))
                        f.write(line.replace("\tAlpha\t", f"\t{name}\t"))
            episodes = world_check.check(world_check.views_of(folder))[0]
        self.assertNotIn("clash", [e.quantity for e in episodes])

    def test_a_renamed_wreck_is_the_same_ship(self):
        with tempfile.TemporaryDirectory() as folder:
            run(folder)
            path = os.path.join(folder, "alpha.log")
            with open(path, encoding="latin-1") as f:
                lines = f.readlines()
            with open(path, "w", encoding="latin-1") as f:
                f.writelines(x.replace("\tBeta\t", "\tBeta - D1\t") if i > 100 else x
                             for i, x in enumerate(lines))
            self.assertEqual(world_check.check(world_check.views_of(folder))[0], [])

    def test_what_is_lacking_on_all_sides_is_said(self):
        def no_facing(view, number, t, s):
            return {**s, "face": ()}
        self.assertIn("facing", world_check.blind(checked(no_facing)[1]))
        looked = checked(views=("alpha", "beta"))[1]        # no host
        for quantity in ("hull", "shields", "systems"):
            self.assertIn(quantity, world_check.blind(looked))
        looked = checked(lambda *a: None)[1]                # nothing was written
        self.assertIn("place", world_check.blind(looked))

    def test_the_recording_with_the_thrown_ship(self):
        """30 s of a match on our server: Alpha's game threw Beta's new ship off."""
        episodes = world_check.check(world_check.views_of(FIXTURE))[0]
        self.assertEqual({(e.quantity, e.seer, e.ship) for e in episodes},
                         {("place", "alpha", 0x400400A1), ("speed", "alpha", 0x400400A1)})
        place = [e for e in episodes if e.quantity == "place"][0]
        self.assertGreater(place.worst, 1000)
        self.assertTrue(place.until_the_end)


if __name__ == "__main__":
    result = unittest.TextTestRunner(verbosity=1).run(
        unittest.defaultTestLoader.loadTestsFromModule(sys.modules[__name__]))
    wrong = len(result.failures) + len(result.errors)
    print(f"{result.testsRun - wrong}/{result.testsRun} passed")
    sys.exit(bool(wrong))
