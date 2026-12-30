"""The first divergence has to say what the grader says, and no more:
python tests/test_forensics.py"""
import collections
import json
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools",
                                "forensics"))
import divergence  # noqa: E402
import far_side  # noqa: E402
import flight  # noqa: E402
import runs  # noqa: E402
import sweep  # noqa: E402
import undecided
import view  # noqa: E402

PRINTED = """note: something
same    target Beta
unclear fire primary 1
          (unclear) the original's own runs differ: alpha sees Beta's hull: 1 or 2 | 1
DIFFERS fire primary 0
          beta sees Alpha's power: 100,100 | 100,50
          alpha: 'Beta shield 1 falls' did not happen on ours
same    leave Alpha
valid run:    yes
DIFFERENT: 4 steps, the first that differs is 'fire primary 0', 3 runs of the original (a | b)
"""


class Reading(unittest.TestCase):
    def test_the_graders_print(self):
        verdict, refused, steps, _ = divergence.read(PRINTED)
        self.assertEqual((verdict, refused), ("DIFFERENT", None))
        first = divergence.analyse(steps)
        self.assertEqual((first["step"], first["do"]), (2, "fire primary 0"))
        self.assertEqual(first["kind"], divergence.DECISION)
        self.assertEqual(first["unclear before"][0]["step"], 1)

    def test_a_refusal_keeps_its_reason(self):
        verdict, refused, steps, _ = divergence.read(
            "valid run:    no\nNO COMPARISON: not the same pilot: a | b (x | y)\n")
        self.assertEqual(verdict, "NO COMPARISON")
        self.assertIn("not the same pilot", refused)
        self.assertIsNone(divergence.analyse(steps))

    def test_nothing_that_differs_is_no_divergence(self):
        self.assertIsNone(divergence.analyse([{"do": "x", "wrong": [], "unclear": ["y"]}]))

    def kinds(self, *wrong, do="fire primary 1", after=None):
        steps = [{"do": do, "wrong": list(wrong), "unclear": []}]
        if after is not None:
            steps.append({"do": "next", "wrong": after, "unclear": []})
        looks = [["hurt", "gear"]] * len(steps)
        return [i["kind"] for i in divergence.analyse(steps, looks)["items"]]

    def test_kinds(self):
        path = "alpha sees Alpha's path 40 from the original's: [0, 1, 2]"
        self.assertEqual(self.kinds(path, do="beside Starbase 0 -230 0"), [divergence.START])
        self.assertEqual(self.kinds(path), [divergence.NUMBER])
        self.assertEqual(self.kinds("beta sees Alpha's path 40 from the original's: [0, 1, 2]"),
                         [divergence.PASSED])
        self.assertEqual(self.kinds("alpha sees Alpha's alert: 2 | 0"), [divergence.ACTION])
        self.assertEqual(self.kinds("beta sees Alpha's alert: 2 | 0"), [divergence.PASSED])
        self.assertEqual(self.kinds("beta sees kills: [2] | []"), [divergence.DECISION])
        self.assertEqual(self.kinds("beta sees messages: [] | [1]"), [divergence.PASSED])

    def test_right_again_at_the_next_step_is_the_order_of_events(self):
        line = "alpha sees Beta's hull: 90 | 95"
        self.assertEqual(self.kinds(line, after=[]), [divergence.ORDER])
        self.assertEqual(self.kinds(line, after=[line]), [divergence.NUMBER])

    def test_the_graders_words_before_a_reading(self):
        for prefix in divergence.PREFIXES:
            item = divergence.what(prefix + "alpha sees Beta's shield 1: original 90 | ours 80")
            self.assertEqual((item["screen"], item["ship"], item["quantity"]),
                             ("alpha", "Beta", "shield 1"), prefix)
        line = "alpha sees Beta's shield 1: original 90 | ours 80"
        self.assertNotEqual(self.kinds(line, after=["seen once on the original: " + line]),
                            [divergence.ORDER])

    def test_another_ships_reading_is_not_the_own_screen(self):
        self.assertEqual(self.kinds("beta sees Alpha's target: 1 | 2",
                                    "alpha sees Beta's target: 1 | 2"), [divergence.PASSED] * 2)

    def test_a_step_that_does_not_look_says_nothing(self):
        steps = [{"do": "a", "wrong": ["alpha sees Beta's hull: 90 | 95"], "unclear": []},
                 {"do": "b", "wrong": [], "unclear": []}]
        found = divergence.analyse(steps, [["hurt"], ["gear"]])
        self.assertEqual(found["kind"], divergence.NUMBER)

    def test_inside_the_originals_spread_is_said(self):
        steps = [{"do": "a", "wrong": ["alpha sees points of 2: 10 or 30 | 20"], "unclear": []}]
        self.assertIn("spread", divergence.analyse(steps)["cause"])

    def test_the_wanted_difference_is_not_one(self):
        steps = divergence.read("DIFFERS x\n          (apart, JOIN-22) alpha sees scores: a | b\n")[2]
        self.assertEqual(steps[0]["wrong"], [])

    def test_no_original_no_verdict(self):
        self.assertEqual(divergence.compare("x", [])["verdict"], "NO COMPARISON")


def run(server="stock", why=None, pilot="p", began=1.0):
    about = {"server": server, "scene": "s 1 a", "pilot": pilot, "helper": "h",
             "client_scripts": "c", "other": "client", "reference_build": "r",
             "client_build": "b"}
    return {"about": about, "why_not": why, "began": began, "stamp": [1, 1]}


class Originals(unittest.TestCase):
    def test_only_runs_the_grader_would_take(self):
        index = {"ours": run("ours"), "good": run(began=2.0), "older": run(),
                 "other pilot": run(pilot="q"), "invalid": run(why="no"), "ours2": run("ours")}
        for name, entry in index.items():
            entry["folder"] = name
        self.assertEqual(runs.originals_for(index["ours"], index), ["older", "good"])
        # runs that drew their own clock starts stand beside one another, not beside fixed ones
        drawn = {name: run(server, began=began) for name, server, began in
                 (("ours", "ours", 1.0), ("fixed", "stock", 2.0), ("drawn", "stock", 3.0))}
        for name, entry in drawn.items():
            entry["folder"] = name
            if name != "fixed":
                entry["about"]["game start ms"] = {"Host": [90000 + len(name)]}
        self.assertEqual(runs.originals_for(drawn["ours"], drawn), ["drawn"])

    def test_runs_elsewhere_are_found_and_named_without_the_disk(self):
        with tempfile.TemporaryDirectory() as root, tempfile.TemporaryDirectory() as other:
            for top in (os.path.join(root, "fights-a", "r1"), os.path.join(root, "soak", "r2"),
                        os.path.join(other, "abc1234", "r3")):
                os.makedirs(top)
                open(os.path.join(top, "run.json"), "w", encoding="utf-8").close()
            self.assertEqual([os.path.basename(f) for f in runs.find(root, [other])], ["r1", "r3"])
        for path in ("C:/x/build-win/fights-a/r1", "B:/openbc/renew/abc/r3"):
            self.assertNotIn(":", runs.short(path))
            self.assertEqual(view.short(path), runs.short(path))

    def test_an_unfinished_run_is_not_usable(self):
        self.assertIsNotNone(runs.usable("x", {}, []))


class Page(unittest.TestCase):
    def test_causes_in_plain_words(self):
        self.assertEqual(view.sentence("a number: hull as the other sees it"),
                         "A hull took other damage, as the other player sees it")
        self.assertEqual(view.sentence("a server decision: event deaths +N"),
                         "'deaths +N' did not happen on ours")

    def test_once_is_not_repeating(self):
        newest = {"a": {"showing": 1, "flown": 3, "originals": 3},
                  "b": {"showing": 3, "flown": 3, "originals": 3},
                  "c": {"showing": 2, "flown": 16, "originals": 25},
                  "d": {"showing": 2, "flown": 2, "originals": 3},
                  "e": {"showing": 3, "flown": 3, "originals": 1}}
        self.assertEqual(view.repeats("a number: hull", newest), ["b"])
        self.assertEqual(view.repeats("x (within the original's spread)", newest), [])

    def test_nobody_is_named_without_their_word(self):
        self.assertEqual(view.owner("a number: hull", ["x"], []), ("", ""))
        self.assertEqual(view.owner("a number: points of N", ["rammed"], ["rammed"])[0],
                         "combat")

    def test_seen_once_on_the_original_is_sorted(self):
        line = "seen once on the original: beta sees Alpha's shield 1: original 98 or 94 | ours 94"
        self.assertEqual(undecided.cause_of(line, "r"), ("seen once", "Alpha's shield N"))
        self.assertIn("seen once", undecided.CAUSES)

    def test_a_sweep_of_a_part_leaves_the_sums_alone(self):
        with tempfile.TemporaryDirectory() as root, tempfile.TemporaryDirectory() as out:
            kept, argv, quietly = os.path.join(out, "causes.json"), sys.argv, sweep.quietly
            with open(kept, "w", encoding="utf-8") as f:
                f.write("whole")
            sys.argv, sweep.quietly = ["sweep", root, out, "--only", "x"], lambda: None
            try:
                sweep.main()
            finally:
                sys.argv, sweep.quietly = argv, quietly
            with open(kept, encoding="utf-8") as f:
                self.assertEqual(f.read(), "whole")

    def test_a_player_called_name(self):
        with tempfile.TemporaryDirectory() as folder:
            with open(os.path.join(folder, "server.tsv"), "w", encoding="utf-8") as f:
                f.write("t\tside\tkind\tnumber\tname\tclass\thull\n"
                        "1\ts\tship\t1\tname\tGalaxy\t100\n")
            self.assertEqual(far_side.classes(folder), {"name": "Galaxy"})

    def test_why_a_run_is_undecided(self):
        line = ("the original's own runs differ: beta sees Alpha's shield 1: 98.9 or 94.9 "
                "| 94.9")
        self.assertEqual(undecided.cause_of(line, "r"), ("original varies", "Alpha's shield N"))
        line = "alpha: 'Alpha phasers=1' did not happen on the original"
        self.assertEqual(undecided.cause_of(line, "r"), ("nothing happens", "Alpha phasers=1"))
        found = {"originals": 3, "steps": [], "notes": ["a match takes 3 runs", "world:  yes"]}
        self.assertEqual(list(undecided.reasons("r", found)), [("few", "", "")])

    @unittest.skipUnless(hasattr(divergence.grader, "with_systems"), "the grader reads none")
    def test_the_sweep_still_lets_the_grader_read_systems(self):
        with tempfile.TemporaryDirectory() as folder:
            with open(os.path.join(folder, "alpha.tsv"), "w", encoding="utf-8") as f:
                f.write("header\n1000\tc\tship\t0x00000001\tBeta\t-\t0\t0\t0\t0\t100\t"
                        "100,100,100,100,100,100\t100|40\t-\n")
            steps = [{"ended": 3.0, "beta": None,
                      "alpha": {"ships": {"Beta": {"id": "1"}}}}]
            divergence.grader.with_systems(steps, folder)
            self.assertEqual(steps[0]["alpha"]["ships"]["Beta"]["systems"], [100.0, 40.0])

    def test_a_difference_to_be_confirmed_is_a_verdict(self):
        verdict, refused, steps, _ = divergence.read(
            "DIFFERS fire\n          alpha sees Beta's hull: original 90 | ours 80\n"
            "TO BE CONFIRMED: 1 steps (a | b)\n")
        self.assertEqual((verdict, refused, len(steps)), ("TO BE CONFIRMED", None, 1))

    def test_a_changed_recording_is_another_run(self):
        with tempfile.TemporaryDirectory() as folder:
            before = runs.stamp(folder)
            for name in ("alpha.log", "server.tsv"):
                with open(os.path.join(folder, name), "w", encoding="utf-8") as f:
                    f.write("x")
                after = runs.stamp(folder)
                self.assertNotEqual(before, after, name)
                before = after

    def test_the_graders_lists_are_part_of_the_judge(self):
        before = sweep.judge_mark()
        kept = runs.RULES
        with tempfile.TemporaryDirectory() as folder:
            other = os.path.join(folder, "limits.json")
            with open(other, "w", encoding="utf-8") as f:
                f.write("{}")
            self.assertIn(divergence.grader.KNOWN_DIFFERENCES, kept)
            self.assertIn(divergence.grader.LIMITS, kept)
            runs.RULES = (*kept[:-1], other)
            try:
                self.assertNotEqual(before, sweep.judge_mark())
            finally:
                runs.RULES = kept

    def test_a_stranger_gets_nothing_of_a_recording(self):
        said = view.flight_record({"run": "fights-x/r1"}, False)
        self.assertEqual(list(said), ["error"])

    def test_a_partial_sweep_is_no_sums(self):
        with tempfile.TemporaryDirectory() as folder:
            with open(os.path.join(folder, "causes.json"), "w", encoding="utf-8") as f:
                json.dump({"made": 1, "causes": {}}, f)
            old = os.environ.get("OPENBC_FORENSICS")
            os.environ["OPENBC_FORENSICS"] = folder
            try:
                self.assertIsNone(view.causes({}, True))
            finally:
                if old is None:
                    del os.environ["OPENBC_FORENSICS"]
                else:
                    os.environ["OPENBC_FORENSICS"] = old

    def test_a_stranger_gets_no_recorded_values(self):
        first = {"step": 0, "do": "x", "kind": "start", "cause": "start: path", "items": ["secret"]}
        with tempfile.TemporaryDirectory() as folder:
            with open(os.path.join(folder, "results.json"), "w", encoding="utf-8") as f:
                json.dump({"C:/a/build-win/fights-x/r1": {"found": {
                    "verdict": "DIFFERENT", "first": first, "notes": ["n"], "originals": 3}}}, f)
            old = os.environ.get("OPENBC_FORENSICS")
            os.environ["OPENBC_FORENSICS"] = folder
            try:
                asked = {"run": "fights-x/r1"}
                self.assertNotIn("secret", json.dumps(view.one(asked, False)))
                self.assertIn("secret", json.dumps(view.one(asked, True)))
                self.assertIsNone(view.one({"run": "fights-x/none"}, True))
                self.assertIsNone(view.causes({}, True))
            finally:
                if old is None:
                    del os.environ["OPENBC_FORENSICS"]
                else:
                    os.environ["OPENBC_FORENSICS"] = old


class Recorder(unittest.TestCase):
    def test_steps_begin_together_on_the_pictures_clock(self):
        reference = [{"began": 100.0, "ended": 110.0}, {"began": 110.0, "ended": 130.0}]
        slower = [{"began": 500.0, "ended": 512.0}, {"began": 512.0, "ended": 540.0}]
        to_picture, starts, length = flight.clock(slower, reference)
        self.assertEqual((starts, length), ([0.0, 10.0], 30.0))
        self.assertEqual([to_picture(t) for t in (498.0, 500.0, 512.0, 515.0)],
                         [-2.0, 0.0, 10.0, 13.0])

    def test_one_record_cannot_disagree_with_itself(self):
        self.assertIsNone(flight.disagreements({"alpha": None}, lambda t: t))

    def test_the_starbase_of_the_round_the_ship_was_put_in(self):
        steps = [{"what": "restart", "ended": 5.0},
                 {"what": "beside Starbase 0 250 0", "ended": 9.0}]
        self.assertEqual(flight.base_time(steps), 9.0)

    def test_a_new_ship_ends_the_wrecks_track(self):
        sample = collections.namedtuple("Sample", "t")
        ships = {(2, "Beta"): [sample(5), sample(6)],
                 (1, "Beta"): [sample(1), sample(5), sample(7)]}
        self.assertEqual([s.t for s in flight.by_name(ships)["Beta"]], [1, 5, 6])

    def test_who_is_put_beside_the_starbase(self):
        steps = [{"what": "beta beside Starbase 0 250 0"}, {"what": "do hold"}]
        self.assertEqual(flight.placed(steps), ["Beta"])


if __name__ == "__main__":
    done = unittest.main(exit=False).result
    bad = len(done.failures) + len(done.errors)
    print(f"{done.testsRun - bad}/{done.testsRun} passed")
    sys.exit(1 if bad else 0)
