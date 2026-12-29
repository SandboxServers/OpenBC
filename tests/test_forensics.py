"""The first divergence has to say what the grader says, and no more:
python tests/test_forensics.py"""
import json
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools",
                                "forensics"))
import divergence  # noqa: E402
import explain  # noqa: E402
import flight  # noqa: E402
import runs  # noqa: E402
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

    def test_a_decision_is_told_in_words_and_no_more_than_it_carries(self):
        text = explain.sentence("fire.decision", {"may": 0, "charge": 3.14, "least_charge": 4},
                                {"why": "charging", "weapon": "Disruptor"})
        self.assertEqual(text, "Disruptor may not fire: still charging, at 3.1 of the 4.0 it "
                               "needs.")
        self.assertEqual(explain.sentence("ship.lost", {}, {"class": "Galaxy"}),
                         "The Galaxy was lost: no reason told.")
        n = {"target_x": 1, "target_y": 0, "target_z": 0, "forward_x": 0, "forward_y": 1,
             "forward_z": 0}
        self.assertAlmostEqual(explain.off_the_way_it_faces(n), 90.0)

    def test_repeats_are_one_line_and_names_go_as_parameters(self):
        asked = []
        def row(event, time, n, s):
            return {"event": event, "time": time, "slot": 1, "n": n, "s": s}
        rows = [row("phaser.damage", t, {"damage": 5}, {"why": "a body is in the way"})
                for t in (1.0, 2.0)]
        rows += [row("repair.queue", 3.0, {"index": 4, "health": 50, "max_health": 100},
                     {"why": "added", "system": "Hull"}),
                 row("repair.queue", 4.0, {"index": 4, "health": 100}, {"why": "left the list"})]
        rows += [row("fire.decision", 5.0, {"may": 0}, {"why": "empty", "weapon": "Disruptor"})]
        found = explain.explain("a-run", lambda sql, **v: asked.append((sql, v)) or rows)
        kinds = {k["kind"]: k["lines"] for k in found["players"][0]["kinds"]}
        self.assertEqual([line["times"] for line in kinds["Shots"]], [2, 1])
        self.assertEqual(kinds["Repairs"][0]["text"],
                         "Hull: put on the repair list 1 time, left it 1, at 100 % at the end.")
        self.assertIn("they had run out of charge", found["lead"][0])
        self.assertIsNone(found["until"])
        self.assertIn("{run:String}", asked[0][0])
        self.assertEqual(asked[0][1], {"run": "a-run"})
        self.assertIsNone(explain.explain("x'; DROP", lambda *a, **k: self.fail()))
        self.assertEqual(list(view.why({"run": "a-run"}, False)), ["error"])

    def test_a_ship_that_goes_with_its_player_is_no_loss(self):
        def row(event, s):
            return {"event": event, "time": 9.0, "slot": 1, "n": {}, "s": s}
        for rows in ([row("ship.lost", {"why": "player left", "class": "Galaxy"})],
                     [row("ship.lost", {"class": "Galaxy"}), row("player.leave", {})]):
            found = explain.explain("a-run", lambda *a, **k: rows)
            self.assertEqual((found["lead"], found["players"][0]["summed"]), ([], ""))
            self.assertEqual(found["players"][0]["kinds"][0]["kind"], "Left the game")
        found = explain.explain("a-run", lambda *a, **k: [row("ship.lost", {"class": "Galaxy"})])
        self.assertEqual(found["players"][0]["summed"], "1 ship lost")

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

    def test_who_is_put_beside_the_starbase(self):
        steps = [{"what": "beta beside Starbase 0 250 0"}, {"what": "do hold"}]
        self.assertEqual(flight.placed(steps), ["Beta"])


if __name__ == "__main__":
    done = unittest.main(exit=False).result
    bad = len(done.failures) + len(done.errors)
    print(f"{done.testsRun - bad}/{done.testsRun} passed")
    sys.exit(1 if bad else 0)
