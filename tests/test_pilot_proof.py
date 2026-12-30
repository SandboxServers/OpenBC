#!/usr/bin/env python3
"""pilot_proof.py on made-up readings."""
import json
import os
import sys
import tempfile
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import pilot_proof                                                # noqa: E402

pilot_proof.group_judge.EXACT = 2000        # fewer splits drawn: these cases are clear
HULL = "step 5 'fire secondary 1', beta sees Beta's hull"
MESSAGES = "step 5 'fire secondary 1', beta sees messages"
HIT = "step 5 'fire secondary 1', beta: 'Beta hit' happened"
ALIVE = "step 9 'do stop', beta: 'Beta gone' happened"


def runs(hull, **other):
    """One run for each hull value; other: name to a list of values beside it."""
    names = {"messages": MESSAGES, "hit": HIT, "gone": ALIVE}
    out = []
    for i, x in enumerate(hull):
        run = {HULL: ("hull", x), MESSAGES: ("", "a"), HIT: ("", "True"), ALIVE: ("", "True")}
        for key, values in other.items():
            run[names[key]] = ("", values[i])
        out.append(run)
    return out


def decide(old, new):
    return pilot_proof.decide(old, new, {"hull": 0.1})


def test_chance_passes():
    """A rare value on one side only is what the original does: named, and passed."""
    word, lines = decide(runs([99.22] * 12), runs([99.22] * 10 + [99.61] * 2))
    assert word == pilot_proof.MATCHED, lines
    assert any(x.startswith("never on the old side: " + HULL) and "99.61" in x
               for x in lines), lines
    assert any("four times in five" in x for x in lines), lines


def test_a_changed_share_is_found():
    word, lines = decide(runs([99.22] * 12), runs([97.0] * 12))
    assert word == pilot_proof.DIFFERENT, lines


def test_what_is_no_chance_differs_at_the_first():
    for key, value in (("messages", "b"), ("gone", "False")):
        other = ["a" if key == "messages" else "True"] * 11 + [value]
        word, lines = decide(runs([99.22] * 12), runs([99.22] * 12, **{key: other}))
        assert word == pilot_proof.DIFFERENT and "every old run" in lines[0], (key, lines)
    # a hit that misses once is chance
    word, lines = decide(runs([99.22] * 12), runs([99.22] * 12, hit=["True"] * 11 + ["False"]))
    assert word == pilot_proof.MATCHED, lines
    # an event a run is not asked about is no missing message
    unasked = runs([99.22] * 12)
    del unasked[3][HIT]
    assert decide(runs([99.22] * 12), unasked)[0] == pilot_proof.MATCHED
    # within the tolerance the shares count alike, and the value is named all the same
    word, lines = decide(runs([99.22] * 12), runs([99.25] * 12))
    assert word == pilot_proof.MATCHED and any("99.25" in x for x in lines), lines
    missing = runs([99.22] * 12)
    del missing[3][MESSAGES]
    assert decide(runs([99.22] * 12), missing)[0] == pilot_proof.DIFFERENT
    gap = runs([99.22] * 12)
    del gap[3][HULL]
    assert decide(runs([99.22] * 12), gap)[0] == pilot_proof.MATCHED


def test_few_runs_say_nothing():
    word, lines = decide(runs([99.22] * 3), runs([99.22] * 3))
    assert word == pilot_proof.UNDECIDED, lines


def test_what_can_be_found():
    """The fewer runs, the bigger the change that passes unseen."""
    twelve = pilot_proof.found_from(0.0, 12, 12, 0.05)
    assert 0.4 < twelve < 0.6, twelve
    assert pilot_proof.found_from(0.0, 48, 48, 0.05) < twelve
    assert pilot_proof.found_from(0.0, 12, 12, 1e-12) is None
    assert pilot_proof.critical_of([1.0] * 100) == pilot_proof.ALPHA
    assert pilot_proof.critical_of([0.001] * 6 + [1.0] * 94) < 0.001


def test_a_failed_new_run_is_not_flown_over():
    """A crash, a new script error and a silent pilot on the new side differ at once;
    the same error on the old side too does not."""
    with tempfile.TemporaryDirectory() as top:
        def run(name, **about):
            folder = os.path.join(top, name)
            os.mkdir(folder)
            with open(os.path.join(folder, "run.json"), "w", encoding="utf-8") as f:
                json.dump({"scene": "controls", "server": "stock", **about}, f)
            with open(os.path.join(folder, "steps.json"), "w", encoding="utf-8") as f:
                json.dump([{"what": name}], f)
            return folder
        old = [run("old", host_errors=["known"])]
        def judged(new, why=None):
            with mock.patch.object(pilot_proof.scenes, "find", return_value={}), \
                    mock.patch.object(pilot_proof.grader, "invalid",
                                   side_effect=lambda s, *a: why if s[0]["what"] != "old" else None):
                return pilot_proof.judge(old, [new])
        for name, about, why, said in (
                ("crash", {"games crashed": 1}, None, "crashed"),
                ("error", {"host_errors": ["new one"]}, None, "no old run has: new one"),
                ("silent", {}, "beta wrote nothing at 'x'", "wrote nothing")):
            word, lines = judged(run(name, **about), why)
            assert word == pilot_proof.DIFFERENT and any(said in x for x in lines), (name, lines)
        word, lines = judged(run("same", host_errors=["known"]), "the order was not carried out")
        assert word == pilot_proof.NO_COMPARISON and "not carried out" in lines[-1], lines
        # a crash that left no steps, and a record nobody can read
        bare = run("bare", **{"games crashed": 1})
        os.remove(os.path.join(bare, "steps.json"))
        assert judged(bare)[0] == pilot_proof.DIFFERENT
        torn = run("torn")
        with open(os.path.join(torn, "steps.json"), "w", encoding="utf-8") as f:
            f.write("[{")
        word, lines = judged(torn)
        assert word == pilot_proof.NO_COMPARISON and "cannot be read" in lines[-1], lines


if __name__ == "__main__":
    TESTS = (test_chance_passes, test_a_changed_share_is_found,
             test_what_is_no_chance_differs_at_the_first, test_few_runs_say_nothing,
             test_what_can_be_found, test_a_failed_new_run_is_not_flown_over)
    for test in TESTS:
        test()
        print("ok ", test.__name__)
    print(f"{len(TESTS)}/{len(TESTS)} passed")
