#!/usr/bin/env python3
"""set_judge.py on made-up sets."""
import json
import os
import shutil
import sys
import tempfile
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import set_judge                                                  # noqa: E402

KILL = "step 5 'fire primary 1', alpha: 'Alpha kills +1' happened"


def events(yes, total):
    return [{KILL: ("", str(i < yes))} for i in range(total)]


def test_fisher():
    assert abs(set_judge.fisher(5, 17, 0, 9) - 0.1285) < 0.001
    assert set_judge.fisher(5, 10, 5, 10) == 1.0
    assert set_judge.fisher(12, 12, 0, 12) < 0.001


def test_killphaser():
    """5 of 17 against 0 of 9: not shown, and too few to call it matched."""
    differs, open_ = set_judge.often(events(5, 17), events(0, 9), {})
    assert not differs and "original 5 of 17, ours 0 of 9" in open_[0]
    assert set_judge.word_of(["MATCHED"] * 9, differs, open_) == set_judge.UNDECIDED


def test_often():
    differs, open_ = set_judge.often(events(9, 17), events(0, 14), {})
    assert differs and not open_
    assert set_judge.word_of(["MATCHED"] * 14, differs, open_) == set_judge.DIFFERENT
    # as often, and enough of both
    assert set_judge.often(events(5, 14), events(4, 12), {}) == ([], [])
    # always there on the original: the run's own comparison tells that, not this
    assert set_judge.often(events(12, 12), events(0, 12), {}) == ([], [])


def test_two_groups():
    def hull(values):
        return [{"step 2, alpha sees Beta's hull": ("hull", v)} for v in values]
    theirs = hull([50.0, 50.2, 50.1] * 2 + [80.0, 80.1] * 3)
    differs, open_ = set_judge.often(theirs, hull([80.0] * 12), {"hull": 1.0})
    assert differs and "50.0 to 50.2: original 6 of 12, ours 0 of 12" in differs[0]
    assert set_judge.often(theirs, hull([50.0] * 6 + [80.0] * 6), {"hull": 1.0}) == ([], [])
    # one group only, or a single odd original: no two groups to count
    assert set_judge.often(hull([50.0] * 11 + [80.0]), hull([50.0] * 12),
                           {"hull": 1.0}) == ([], [])


def test_machines():
    scene = {"steps": [{"do": "beta alert 0"}]}
    node, laptop = ({"machine info": {"system": name}}
                    for name in ("Windows-10-10.0.19045-SP0", "Windows-11-10.0.26300-SP0"))
    assert set_judge.mixed_machines(scene, [node, node], [node]) is None
    assert set_judge.mixed_machines(scene, [node, laptop], [node])
    assert set_judge.mixed_machines(scene, [laptop], [node])
    assert set_judge.mixed_machines(scene, [node, laptop], [node, laptop])
    assert set_judge.mixed_machines({"steps": [{"do": "do hold"}]}, [laptop], [node]) is None


def test_unlike():
    """Every recording counts in how often, so every one is held to what compare() asks."""
    with tempfile.TemporaryDirectory() as top:
        def run(name, **about):
            folder = os.path.join(top, name)
            os.mkdir(folder)
            with open(os.path.join(folder, "run.json"), "w", encoding="utf-8") as f:
                json.dump({"scene": "controls 1 x", "pilot": "p", "run": name, **about}, f)
            with open(os.path.join(folder, "alpha.log"), "w", encoding="utf-8") as f:
                f.write(name)
            return folder
        a, b, other = run("a"), run("b"), run("c", pilot="q")
        assert set_judge.unlike([a], [b]) is None
        assert "given twice" in set_judge.unlike([a, a], [b])
        assert "given twice" in set_judge.unlike([a], [a])
        assert "not the same pilot" in set_judge.unlike([a, other], [b])
        # a second set holds nothing of the first, under no name
        d, e = run("d"), run("e")
        assert set_judge.repeated([a, b], [d, e]) is None
        assert set_judge.repeated([], [a]) is None
        assert "not a second set" in set_judge.repeated([a, b], [b, d])
        # also behind a run the first set holds twice
        assert "not a second set" in set_judge.repeated([a, a, b], [b, d])
        copy = os.path.join(top, "copy")
        shutil.copytree(a, copy)
        assert "not a second set" in set_judge.repeated([a], [d, copy])
        assert set_judge.judge([e], [a, d], first=[a])[0] == set_judge.NO_COMPARISON
        x, y, z = (run(n, server="stock") for n in "xyz")
        assert set_judge.shared([a, x, y], [x, y, z]).startswith("2 of the 3 originals")
        assert "not known" in set_judge.shared([a], [x])


def test_pilot_proof_second_set():
    """--first holds for a pilot proof too: its second set repeats nothing of the first."""
    import contextlib
    import io
    import pilot_proof
    with tempfile.TemporaryDirectory() as top:
        def run(name):
            folder = os.path.join(top, name)
            os.mkdir(folder)
            with open(os.path.join(folder, "run.json"), "w", encoding="utf-8") as f:
                json.dump({"server": "stock", "name": name}, f)
            return folder
        old, new, first_new, again = run("old"), run("new"), run("first"), run("spare")
        shutil.rmtree(again)
        shutil.copytree(first_new, again)       # a copy under another name
        def said(*arguments):
            out = io.StringIO()
            with mock.patch.object(sys, "argv", ["set_judge.py", *arguments, "--pilot-proof"]), \
                    mock.patch.object(pilot_proof, "judge", return_value=("MATCHED", [])), \
                    contextlib.redirect_stdout(out):
                set_judge.main()
            return out.getvalue()
        for repeat in (first_new, again):
            text = said(old, "--against", new, repeat, "--first", old, first_new)
            assert "NO COMPARISON: not a second set" in text and "MATCHED" not in text, text
        text = said(old, "--against", new, "--first", old, first_new)
        assert "MATCHED" in text and "1 of the 1 old runs were in the first set too" in text, text


def test_pilot_proof():
    """Two pilots on the original: allowed only when asked for, and nothing else with it."""
    with tempfile.TemporaryDirectory() as top:
        def run(name, pilot, server="stock", **about):
            folder = os.path.join(top, name)
            os.mkdir(folder)
            with open(os.path.join(folder, "run.json"), "w", encoding="utf-8") as f:
                json.dump({"scene": "controls 1 x", "pilot": pilot, "server": server,
                           "run": name, **about}, f)
            with open(os.path.join(folder, "alpha.log"), "w", encoding="utf-8") as f:
                f.write(name)
            return folder
        a, b = run("a", "p"), run("b", "p")
        c, d = run("c", "q"), run("d", "q")
        unlike = set_judge.unlike
        assert "not the same pilot" in unlike([a, b], [c, d])
        assert unlike([a, b], [c, d], True) is None
        assert "one pilot a side" in unlike([a, c], [b, d], True)    # mixed sides
        assert "one pilot a side" in unlike([a], [b], True)          # nothing is tried
        assert "of the original" in unlike([a], [run("e", "q", "ours")], True)
        assert "not the same helper" in unlike([a], [run("f", "q", helper="h")], True)
        undrawn = run("g", "q", no_draw="64")
        assert "all drawn or all undrawn" in unlike([a], [undrawn], True)
        assert unlike([run("h", "p", no_draw="64")], [undrawn], True) is None
        with mock.patch.object(set_judge.grader, "compare", return_value="MATCHED") as held, \
                mock.patch.object(set_judge, "unlike", return_value=None):
            try:
                set_judge.among([a, b], [c], pilot_proof=True)
            except (KeyError, ValueError):
                pass                    # made-up runs have no scene to count in
            assert held.call_args.args[4] is True
            assert held.call_args.kwargs["apart"] == ("pilot",)


def test_returner():
    """A kept score is read past before anything is counted."""
    steps = [{"what": "x"}]
    scene = {"setup": {}, "players": [], "steps": [{"do": "x"}]}
    sides = {"o": {"server": "stock", "scene": "s"}, "u": {"server": "ours", "scene": "s"}}
    with mock.patch.object(set_judge, "unlike", return_value=None), \
            mock.patch.object(set_judge.grader, "compare", return_value=set_judge.MATCHED), \
            mock.patch.object(set_judge.grader, "load",
                              side_effect=lambda f: (list(steps), sides[f])), \
            mock.patch.object(set_judge.scenes, "find", return_value=scene), \
            mock.patch.object(set_judge.grader, "past_returns") as past, \
            mock.patch.object(set_judge.group_judge, "values_of", return_value={}), \
            mock.patch.object(set_judge.grader.world_check, "gaps", return_value=[]), \
            mock.patch.object(set_judge, "mixed_machines", return_value=None):
        set_judge.judge(["o"], ["u"])
    assert past.call_count == 1 and past.call_args[0][1] == [steps]


def test_same_machine():
    """Each machine's runs against its own originals: the mix alone differs nowhere."""
    def judged(originals, ours):
        """originals, ours: [(machine, value, how many)]. A set reads as DIFFERENT where
        the share of one value is not alike."""
        flown = {}
        for side, groups in (("s", originals), ("o", ours)):
            for machine, value, n in groups:
                flown.update({f"{side}{len(flown) + i}": (machine, value) for i in range(n)})

        def share(runs):
            return sum(flown[f][1] == "b" for f in runs) / len(runs)

        def among(theirs, mine, one_run=12, first=(), pilot_proof=False):
            word = set_judge.DIFFERENT if abs(share(theirs) - share(mine)) > 0.2 \
                else set_judge.MATCHED
            return word, [word], [], [], []

        with mock.patch.object(set_judge, "among", among), \
                mock.patch.object(set_judge.grader, "load",
                                  lambda f: ([], {"machine": flown[f][0]})):
            sides = [[f for f in flown if f[0] == side] for side in "so"]
            return set_judge.judge(*sides)[0]

    elsewhere = set_judge.grader.ELSEWHERE
    # ten runs are too few on either machine
    assert judged([("A", "a", 90), ("B", "b", 10)], [("A", "a", 10), ("B", "b", 90)]) == elsewhere
    assert judged([("A", "a", 90), ("B", "b", 30)],
                  [("A", "a", 20), ("B", "b", 90)]) == set_judge.MATCHED
    two = [("A", "a", 20), ("B", "a", 20)], [("A", "a", 20), ("B", "b", 20)]
    assert judged(*two) == set_judge.DIFFERENT      # on B alone
    # ...which is enough, though another machine has too few
    assert judged(two[0], two[1] + [("C", "a", 2)]) == set_judge.DIFFERENT
    assert judged([("A", "a", 40)], [("A", "a", 20), ("B", "b", 20)]) == elsewhere
    assert judged([("A", "a", 40)], [("A", "b", 3)]) == set_judge.DIFFERENT     # one machine


if __name__ == "__main__":
    TESTS = (test_fisher, test_killphaser, test_often, test_two_groups, test_machines,
             test_unlike, test_pilot_proof_second_set, test_pilot_proof, test_returner,
             test_same_machine)
    for test in TESTS:
        test()
        print("ok ", test.__name__)
    print(f"{len(TESTS)}/{len(TESTS)} passed")
