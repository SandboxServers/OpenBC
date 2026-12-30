"""group_judge.py: the test on two groups of runs, on made-up values."""
import os
import random
import shutil
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "tools"))
import group_judge  # noqa: E402

TOLERANCE = {"hull": 2.0}
group_judge.EXACT = 2000    # quicker, and as good for limits this far from the values


def runs(n, **columns):
    """n runs; each column is (kind, function of the run's number)."""
    return [{name: (kind, value(i)) for name, (kind, value) in columns.items()}
            for i in range(n)]


def family(reference, judged):
    return group_judge.compare_groups(reference, judged, TOLERANCE)[0]


class GroupJudge(unittest.TestCase):
    def test_the_same_passes_though_runs_differ(self):
        columns = {"hull": ("hull", lambda i: (74.5, 96.0, 99.2)[i % 3]),
                   "alive": ("", lambda i: str(i % 2))}
        self.assertGreater(family(runs(21, **columns), runs(6, **columns)), 0.2)

    def test_within_the_tolerance_is_the_same(self):
        self.assertEqual(family(runs(21, hull=("hull", lambda i: 90.0)),
                                runs(6, hull=("hull", lambda i: 91.5))), 1.0)

    def test_beyond_it_is_not(self):
        self.assertLessEqual(family(runs(21, hull=("hull", lambda i: 90.0)),
                                    runs(6, hull=("hull", lambda i: 93.0))),
                             group_judge.ALPHA)

    def test_an_outcome_three_of_six_never_saw(self):
        self.assertLessEqual(family(runs(21, cloak=("", lambda i: "1010")),
                                    runs(6, cloak=("", lambda i: "1100" if i < 3 else "1010"))),
                             group_judge.ALPHA)

    def test_small_oddities_in_different_values_add_up(self):
        names = ("a", "b", "c", "d")
        reference = runs(21, **{x: ("", lambda i: "0") for x in names})
        judged = runs(6, **{x: ("", lambda i: "0") for x in names})
        for i, x in enumerate(names):   # no value is odd in more than one run
            judged[i][x] = ("", "1")
        self.assertLessEqual(family(reference, judged), group_judge.ALPHA)

    def test_one_stray_value_is_not_enough(self):
        judged = runs(6, cloak=("", lambda i: "1100" if i == 0 else "1010"))
        self.assertGreater(family(runs(21, cloak=("", lambda i: "1010")), judged),
                           group_judge.ALPHA)

    def test_an_afternoon_is_one_sitting(self):
        began = [{"began": t} for t in (0, 100, 1800, 3599, 3600, 7300)]
        self.assertEqual(group_judge.sittings(began), 3)

    def test_what_a_pass_could_have_missed(self):
        self.assertEqual(group_judge.shows(12, 30), 4)

    def test_one_recording_twice_is_refused(self):
        with tempfile.TemporaryDirectory() as top:
            a, b, copy = (os.path.join(top, x) for x in ("a", "b", "copy"))
            for folder, text in ((a, "1"), (b, "2")):
                os.mkdir(folder)
                with open(os.path.join(folder, "run.json"), "w", encoding="utf-8") as f:
                    f.write(text)
            shutil.copytree(a, copy)
            for reference, runs in (([a, a], [b]), ([a], [b, a]), ([a], [copy]),
                                    ([a], [os.path.join(top, ".", "a")])):
                verdict, lines = group_judge.judge(reference, runs)
                self.assertEqual(verdict, group_judge.NO_COMPARISON, lines)
                self.assertIn("twice", lines[0])
            self.assertIsNone(group_judge.twice([a, b]))

    def test_too_few_valid_runs_are_never_matched(self):
        """Two groups that fail alike were once told MATCHED."""
        about = {"scene": next(iter(group_judge.scenes.SCENES)), "began": 0}
        began = iter(range(0, 10 ** 9, 7200))
        with tempfile.TemporaryDirectory() as top:
            folders = [os.path.join(top, str(i)) for i in range(48)]
            for folder in folders:
                os.mkdir(folder)
            # which runs fail: all, all of the judged, all of the reference, all but a few
            for bad in (range(48), range(36, 48), range(36), [*range(33), *range(36, 45)]):
                failing = {folders[i] for i in bad}
                load = lambda f: ([f in failing], dict(about, began=next(began)))
                values = lambda steps, *a: {"the run is valid": ("", "no" if steps[0] else "yes")}
                with mock.patch.object(group_judge.grader, "load", load), \
                        mock.patch.object(group_judge.grader, "outside_limit", lambda a: None), \
                        mock.patch.object(group_judge.grader, "invalid",
                                          lambda steps, *a: "silent" if steps[0] else None), \
                        mock.patch.object(group_judge, "values_of", values), \
                        mock.patch.object(group_judge, "recording", lambda f: f):
                    verdict, lines = group_judge.judge(folders[:36], folders[36:])
                self.assertNotEqual(verdict, group_judge.MATCHED, (list(bad)[:3], lines))

    def test_what_counts_neither_way_does_not_fail_a_group(self):
        """Spoiled and too slow runs say nothing; runs set up otherwise do not compare."""
        name = next(iter(group_judge.scenes.SCENES))
        about = {"scene": group_judge.scenes.name_of(name, group_judge.scenes.SCENES[name][0]),
                 "began": 0, "pilot": "p"}
        began = iter(range(0, 10 ** 9, 7200))
        with tempfile.TemporaryDirectory() as top:
            folders = [os.path.join(top, str(i)) for i in range(50)]
            for folder in folders:
                os.mkdir(folder)
            for more, expect in (({"spoiled": "operator"}, group_judge.MATCHED),
                                 ({"kept up": False}, group_judge.MATCHED),
                                 ({"pilot": "q"}, group_judge.NO_COMPARISON)):
                def load(f):
                    hit = folders.index(f) == 40
                    return [hit], dict(about, began=next(began),
                                       server="ours" if folders.index(f) >= 36 else "stock",
                                       **({"server stopped": True, **more} if hit else {}))
                values = lambda steps, *a: {"the run is valid": ("", "yes")}
                with mock.patch.object(group_judge.grader, "load", load), \
                        mock.patch.object(group_judge.grader, "invalid",
                                          lambda steps, *a: "cut short" if steps[0] else None), \
                        mock.patch.object(group_judge, "values_of", values), \
                        mock.patch.object(group_judge, "recording", lambda f: f):
                    verdict, lines = group_judge.judge(folders[:36], folders[36:])
                self.assertEqual(verdict, expect, (more, lines))

    def test_runs_that_drew_their_own_starts_compare(self):
        name = next(iter(group_judge.scenes.SCENES))
        about = {"scene": group_judge.scenes.name_of(name, group_judge.scenes.SCENES[name][0]), "began": 0}
        began = iter(range(0, 10 ** 9, 7200))
        with tempfile.TemporaryDirectory() as top:
            folders = [os.path.join(top, str(i)) for i in range(48)]
            for folder in folders:
                os.mkdir(folder)
            load = lambda f: ([False], dict(about, began=next(began),
                                            server="ours" if folders.index(f) >= 36 else "stock",
                                            **{"game start ms": {"Host": [90000 + folders.index(f)]}}))
            with mock.patch.object(group_judge.grader, "load", load), \
                    mock.patch.object(group_judge.grader, "invalid", lambda steps, *a: None), \
                    mock.patch.object(group_judge, "values_of", lambda *a: {"the run is valid": ("", "yes")}), \
                    mock.patch.object(group_judge, "recording", lambda f: f):
                verdict, lines = group_judge.judge(folders[:36], folders[36:])
            self.assertEqual(verdict, group_judge.MATCHED, lines)

    def test_what_stops_is_counted_though_the_run_is_left_out(self):
        name = next(iter(group_judge.scenes.SCENES))
        about = {"scene": group_judge.scenes.name_of(name, group_judge.scenes.SCENES[name][0]),
                 "began": 0}
        began = iter(range(0, 10 ** 9, 7200))
        with tempfile.TemporaryDirectory() as top:
            folders = [os.path.join(top, str(i)) for i in range(48)]
            for folder in folders:
                os.mkdir(folder)
            for bad, key, expect in (
                    ((40,), "server stopped", group_judge.grader.DIFFERENT),
                    ((40, 41), "games crashed", group_judge.grader.DIFFERENT),
                    ((40,), "games crashed", group_judge.grader.TO_CONFIRM),
                    ((), "games crashed", group_judge.MATCHED)):
                def load(f):
                    mine = folders.index(f) >= 36
                    hit = folders.index(f) in bad
                    return [hit], dict(about, began=next(began), **{key: int(hit)},
                                       server="ours" if mine else "stock")
                values = lambda steps, *a: {"the run is valid": ("", "yes")}
                with mock.patch.object(group_judge.grader, "load", load), \
                        mock.patch.object(group_judge.grader, "outside_limit",
                                          lambda a: None), \
                        mock.patch.object(group_judge.grader, "invalid",
                                          lambda steps, *a: "cut short" if steps[0] else None), \
                        mock.patch.object(group_judge, "values_of", values), \
                        mock.patch.object(group_judge, "recording", lambda f: f):
                    verdict, lines = group_judge.judge(folders[:36], folders[36:])
                self.assertEqual(verdict, expect, (bad, key, lines))

    def test_a_difference_needs_originals_from_the_same_machine(self):
        name = next(iter(group_judge.scenes.SCENES))
        about = {"scene": group_judge.scenes.name_of(name, group_judge.scenes.SCENES[name][0])}
        with tempfile.TemporaryDirectory() as top:
            def judged(originals):
                """Ours flown on "there" read as the originals of that machine do, and
                those of "here" do not. originals: [(machine, how many)]."""
                flown = [("stock", m) for m, n in originals for _ in range(n)]
                flown += [("ours", "there")] * 12
                folders = [os.path.join(top, str(i)) for i in range(len(flown))]
                for folder in folders:
                    os.makedirs(folder, exist_ok=True)

                def load(f):
                    i = folders.index(f)
                    server, machine = flown[i]
                    return [machine], dict(about, server=server, machine=machine,
                                           began=i * group_judge.APART)
                values = lambda steps, *a: {"the run is valid": ("", "yes"),
                                            "refill": ("", steps[0])}
                with mock.patch.object(group_judge.grader, "load", load), \
                        mock.patch.object(group_judge.grader, "invalid", lambda *a: None), \
                        mock.patch.object(group_judge, "values_of", values), \
                        mock.patch.object(group_judge, "recording", lambda f: f):
                    return group_judge.judge(folders[:-12], folders[-12:])

            for originals, expect in (
                    ([("here", 36)], group_judge.ELSEWHERE),
                    ([("here", 36), ("there", 4)], group_judge.ELSEWHERE),   # too few there
                    ([("here", 90), ("there", 30)], group_judge.MATCHED),
                    ([("there", 36)], group_judge.MATCHED)):
                verdict, lines = judged(originals)
                self.assertEqual(verdict, expect, (originals, lines))

    def test_empty_folders_are_not_one_recording(self):
        with tempfile.TemporaryDirectory() as top:
            folders = [os.path.join(top, x) for x in ("a", "b", "c")]
            for folder in folders:
                os.mkdir(folder)
            open(os.path.join(folders[2], "run.json"), "w").close()
            self.assertIsNone(group_judge.twice(folders))
            self.assertIsNotNone(group_judge.twice(folders + folders[:1]))

    def test_the_reference_split_passes(self):
        draw = random.Random(3)
        pool = runs(27, hull=("hull", lambda i: draw.uniform(80, 100)),
                    dead=("", lambda i: draw.choice("01")))
        wrong = 0
        for _ in range(20):
            draw.shuffle(pool)
            wrong += family(pool[:21], pool[21:]) <= group_judge.ALPHA
        self.assertLessEqual(wrong, 1)


if __name__ == "__main__":
    # tools/test_lab.py wants this last line.
    done = unittest.main(exit=False).result
    bad = len(done.failures) + len(done.errors)
    print(f"{done.testsRun - bad}/{done.testsRun} passed")
    sys.exit(1 if bad else 0)
