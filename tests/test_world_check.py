"""tools/world_check.py: finds what one player saw wrong, and nothing in a clean run."""
import json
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
             "server": {ALPHA: 0.4, BETA: 0.4}, "gamma": {ALPHA: 0.8, BETA: 0.8}}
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

    def test_a_number_used_again_after_a_death_is_alive(self):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "server.tsv")
            with open(path, "w", encoding="utf-8") as f:
                f.write("header\n")
                for t, kind, name in ((1, "spawn", "Beta"), (2, "death", "Beta"),
                                      (3, "spawn", "Gamma"), (4, "ship", "Gamma")):
                    f.write("\t".join([str(t * 1000), "server", kind, "0x4003FFFF", name,
                                       "x", "0", "0", "0", "0", "100", "100", "-", "-"])
                            + "\n")
            view = world_check.View("server", None, True)
            world_check.read_track(path, view)
        self.assertEqual([x.dead for x in view.ships[BETA, "Beta"]], [False, True])
        self.assertEqual([x.dead for x in view.ships[BETA, "Gamma"]], [False, False])

    def clashed(self, extra):
        """Clashes when these views are added other ships under Beta's number."""
        with tempfile.TemporaryDirectory() as folder:
            run(folder)
            for view, name, first, last in extra:
                with open(os.path.join(folder, view + ".log"), "a", encoding="latin-1") as f:
                    for n in range(first, last):
                        line = row(n, T0 + n + 0.2, BETA, state(BETA, T0 + n))
                        f.write(line.replace("\tBeta\t", f"\t{name}\t"))
            episodes = world_check.check(world_check.views_of(folder))[0]
        return [e for e in episodes if e.quantity == "clash"]

    def test_one_game_may_be_late_with_a_number_that_changed_hands(self):
        # Beta's ship is listed to 39 s; another game has it as Gamma's from 38 s on.
        self.assertEqual(self.clashed([("gamma", "Gamma", 38, 60)]), [])
        # On one screen there is nothing to be late, and much longer is no lateness.
        self.assertTrue(self.clashed([("alpha", "Gamma", 38, 60)]))
        self.assertTrue(self.clashed([("gamma", "Gamma", 20, 60)]))

    def missed(self, cut=None, views=("alpha", "beta", "server"), there=None, bot=False,
               parts_only=False):
        steps = [{"began": T0 + a, "ended": T0 + a + 10,
                  "alpha": {"ships": {"Alpha": {"at": [0, 0, 0], "age": 0.5}}}}
                 for a in (0, 10, 20, 30)]
        with tempfile.TemporaryDirectory() as folder:
            run(folder, views=views)
            if cut:
                for view in cut:
                    path = os.path.join(folder, view + ".log")
                    with open(path, encoding="latin-1") as f:
                        lines = f.readlines()
                    with open(path, "w", encoding="latin-1") as f:
                        f.writelines(x for x in lines if float(x.split("\t")[1]) < T0 + 8
                                     or parts_only and "\tship\t" in x)
            with open(os.path.join(folder, "steps.json"), "w", encoding="utf-8") as f:
                f.write(json.dumps(steps))
            return world_check.unseen(folder, world_check.views_of(folder),
                                      there or [{"Alpha", "Beta"}] * 4, bot)

    def test_everybody_who_was_in_has_to_have_been_recorded(self):
        self.assertEqual(self.missed(), [])
        self.assertIn("beta", " ".join(self.missed(views=("alpha", "server"))))
        self.assertIn("gamma", " ".join(
            self.missed(there=[{"Alpha", "Beta", "Gamma"}] * 4)))
        # Who was never in is not asked for.
        self.assertEqual(self.missed(views=("alpha", "server"), there=[{"Alpha"}] * 4), [])

    def test_a_gap_does_not_hide_a_ship_missing_later(self):
        steps = [{"began": T0 + a, "ended": T0 + a + 10, "alpha": {"ships": {
                  "Alpha": {"at": [0, 0, 0], "age": 0.5},
                  "Beta": {"at": [0, 15, 0], "age": 0.5}}}} for a in (0, 10, 20, 30)]

        def change(view, number, t, s):
            if view != "beta":
                return s
            # nothing at all in the second step, then Alpha's ship alone is not there
            return None if 3 <= t < 27 or (number == ALPHA and t >= 3) else s
        with tempfile.TemporaryDirectory() as folder:
            run(folder, change)
            with open(os.path.join(folder, "steps.json"), "w", encoding="utf-8") as f:
                f.write(json.dumps(steps))
            why = world_check.unseen(folder, world_check.views_of(folder),
                                     [{"Alpha", "Beta"}] * 4)
        ships = [x for x in why if "ship is not in the record" in x]
        self.assertTrue(any(", nor any ship" in x for x in ships), why)
        self.assertTrue(any(", nor any ship" not in x for x in ships), why)
        self.assertFalse(all(map(world_check.gap, why)), why)

    def test_a_record_has_to_cover_the_time(self):
        for cut in (("beta",), ("server",), ("alpha", "beta", "server")):
            with self.subTest(cut=cut):
                self.assertTrue(self.missed(cut))
        self.assertTrue(self.missed(("server",), parts_only=True))
        # A player who left is not missed afterwards.
        self.assertEqual(self.missed(("beta",), there=[{"Alpha", "Beta"}] + [{"Alpha"}] * 3),
                         [])

    def test_the_step_in_which_the_last_ship_dies(self):
        def dies(view, number, t, s):
            return {**s, "dead": "1"} if t >= 28 else s

        def missed(cut):
            steps = [{"began": T0 + a, "ended": T0 + a + 10, "alpha": {"ships": {
                      "Alpha": {"at": [0, 0, 0], "age": 0.5,
                                "dead": "1" if a >= 20 else "0"}}}}
                     for a in (0, 10, 20, 30)]
            with tempfile.TemporaryDirectory() as folder:
                run(folder, dies)
                for view in cut:
                    path = os.path.join(folder, view + ".log")
                    with open(path, encoding="latin-1") as f:
                        lines = f.readlines()
                    with open(path, "w", encoding="latin-1") as f:
                        f.writelines(x for x in lines if float(x.split("\t")[1]) < T0 + 21)
                with open(os.path.join(folder, "steps.json"), "w", encoding="utf-8") as f:
                    f.write(json.dumps(steps))
                return world_check.unseen(folder, world_check.views_of(folder),
                                          [{"Alpha", "Beta"}] * 4)
        self.assertEqual(missed(()), [])
        self.assertTrue(missed(("beta",)))
        self.assertTrue(missed(("server",)))
        self.assertTrue(missed(("alpha", "beta", "server")))

    def test_a_round_that_ends_takes_the_ships_from_the_list(self):
        def missed(said):
            steps = [{"began": T0 + a, "ended": T0 + a + 10, "alpha": {"ships": {
                      "Alpha": {"at": [0, 0, 0] if a < 20 else None, "age": 0.5}}}}
                     for a in (0, 10, 20, 30)]
            with tempfile.TemporaryDirectory() as folder:
                run(folder, lambda view, number, t, s: None if t >= 25 else s)
                if said:
                    with open(os.path.join(folder, "alpha.log"), "a",
                              encoding="latin-1") as f:
                        f.write(f"99\t{T0 + 25.5:.3f}\tstate\tround over\n")
                with open(os.path.join(folder, "steps.json"), "w", encoding="utf-8") as f:
                    f.write(json.dumps(steps))
                return world_check.unseen(folder, world_check.views_of(folder),
                                          [{"Alpha", "Beta"}] * 4)
        self.assertEqual(missed(True), [])
        self.assertIn("no telling", " ".join(missed(False)))

    def test_a_round_that_ends_just_before_a_step_does(self):
        def missed(over, last=19.4):
            steps = [{"began": T0 + a, "ended": T0 + a + 10, "alpha": {"ships": {
                      "Alpha": {"at": [0, 0, 0] if a < 20 else None, "age": 0.5}}}}
                     for a in (0, 10, 20, 30)]
            with tempfile.TemporaryDirectory() as folder:
                run(folder, lambda view, number, t, s: None if t >= last else s)
                with open(os.path.join(folder, "alpha.log"), "a", encoding="latin-1") as f:
                    f.write(f"99\t{T0 + over:.3f}\tstate\tround over\n")
                with open(os.path.join(folder, "steps.json"), "w", encoding="utf-8") as f:
                    f.write(json.dumps(steps))
                return world_check.unseen(folder, world_check.views_of(folder),
                                          [{"Alpha", "Beta"}] * 4)
        self.assertEqual(missed(19.5), [])
        self.assertIn("no telling", " ".join(missed(5)))
        self.assertIn("no telling", " ".join(missed(18.2, 19.9)))   # a new ship since

    def test_a_record_has_to_be_whole(self):
        """Taken from both sides alike, two records agree perfectly."""
        def missed(change=None, kinds={"Alpha": {4}, "Beta": {4}}):
            steps = [{"began": T0 + a, "ended": T0 + a + 10, "alpha": {"ships": {
                      n: {"at": [0, 0, 0], "age": 0.5} for n in ("Alpha", "Beta")}}}
                     for a in (0, 10, 20, 30)]
            with tempfile.TemporaryDirectory() as folder:
                run(folder, change)
                with open(os.path.join(folder, "steps.json"), "w", encoding="utf-8") as f:
                    f.write(json.dumps(steps))
                return world_check.unseen(folder, world_check.views_of(folder),
                                          [{"Alpha", "Beta"}] * 4, kinds=kinds)
        self.assertEqual(missed(), [])
        for what in ({"shields": [90.0]}, {"systems": [100.0]}):
            with self.subTest(what=what):
                self.assertIn("not whole", " ".join(missed(
                    lambda view, number, t, s: {**s, **what})))
        # one ship gone from every record, the others speaking on
        self.assertIn("Beta", " ".join(missed(
            lambda view, number, t, s: None if number == BETA and t >= 10 else s)))
        self.assertIn("no telling", " ".join(missed(kinds={"Alpha": {4}, "Beta": set()})))

    def test_an_older_record_has_to_cover_what_the_others_do(self):
        def missed(cut):
            with tempfile.TemporaryDirectory() as folder:
                run(folder)
                for view in cut:
                    path = os.path.join(folder, view + ".log")
                    with open(path, encoding="latin-1") as f:
                        lines = f.readlines()
                    with open(path, "w", encoding="latin-1") as f:
                        f.writelines(x for x in lines if float(x.split("\t")[1]) < T0 + 8)
                steps = [{"alpha": {"ships": {"Alpha": {"at": [0, 0, 0]}}}}] * 4
                with open(os.path.join(folder, "steps.json"), "w", encoding="utf-8") as f:
                    f.write(json.dumps(steps))
                return world_check.unseen(folder, world_check.views_of(folder),
                                          [{"Alpha", "Beta"}] * 4)
        self.assertEqual(missed(()), [])
        self.assertTrue(missed(("beta",)))
        self.assertTrue(missed(("server",)))

    def test_a_host_has_nothing_to_list_while_all_are_dead(self):
        dead = [(t, False) for t in range(10, 30)]
        self.assertEqual(world_check.silences("server", [8.0, 32.0], dead), [])
        # not so while somebody lives, or when the games say nothing either, or a game
        self.assertTrue(world_check.silences("server", [8.0, 32.0], dead + [(20, True)]))
        self.assertTrue(world_check.silences("server", [8.0, 32.0], []))
        self.assertTrue(world_check.silences("alpha", [8.0, 32.0], dead))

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
