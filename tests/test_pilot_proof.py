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


def made(top, name, **about):
    """A made-up run folder. "read": what the judge is to read of it."""
    folder = os.path.join(top, name)
    os.mkdir(folder)
    with open(os.path.join(folder, "run.json"), "w", encoding="utf-8") as f:
        json.dump({"scene": "controls", "server": "stock", "name": name, **about}, f)
    with open(os.path.join(folder, "steps.json"), "w", encoding="utf-8") as f:
        json.dump([{"what": name}], f)
    return folder


def judged(old, new, bad=None):
    """judge() with the reading of a record made up; bad: name to why it is invalid."""
    def values_of(steps, about, scene, folder=None):
        out = {HULL: ("hull", 99.22), MESSAGES: ("", "a")}
        out.update({k: tuple(v) for k, v in about.get("read", {}).items()})
        out.update({k: ("system", x) for step in steps for k, x in step.get("sys", {}).items()})
        return out
    def with_systems(steps, folder):
        with open(os.path.join(folder, "run.json"), encoding="utf-8") as f:
            steps[0]["sys"] = json.load(f).get("systems", {})
        return steps
    def invalid(steps, *a):
        return (bad or {}).get(steps[0]["what"])
    with mock.patch.object(pilot_proof.scenes, "find", return_value={}), \
            mock.patch.object(pilot_proof.grader, "invalid", side_effect=invalid), \
            mock.patch.object(pilot_proof.grader, "other_maps", return_value=set()), \
            mock.patch.object(pilot_proof.grader, "past_ghosts",
                              side_effect=lambda s, *a: (s, [])), \
            mock.patch.object(pilot_proof.grader, "with_systems", side_effect=with_systems), \
            mock.patch.object(pilot_proof.group_judge, "values_of", side_effect=values_of), \
            mock.patch("set_judge.unlike", return_value=None):
        return pilot_proof.judge(old, new)


def test_a_failed_new_run_is_not_flown_over():
    """A crash, a new script error and a silent pilot on the new side differ at once;
    the same error on the old side too does not."""
    with tempfile.TemporaryDirectory() as top:
        old = [made(top, "old", host_errors=["known"])]
        for name, about, why, said in (
                ("crash", {"games crashed": 1}, None, "crashed"),
                ("error", {"host_errors": ["new one"]}, None, "no old run has: new one"),
                ("silent", {}, "beta wrote nothing at 'x'", "wrote nothing"),
                # faster than real time and outside its limit, or behind: it still tells
                ("fast crash", {"games crashed": 1, "speed": 4}, None, "crashed"),
                ("slow pilot", {"speed": 4, "kept up": False},
                 "beta's pilot failed at 'x': no", "pilot failed")):
            word, lines = judged(old, [made(top, name, **about)], {name: why})
            assert word == pilot_proof.DIFFERENT and any(said in x for x in lines), (name, lines)
        for name, about, why, said in (
                ("same", {"host_errors": ["known"]}, "the order was not carried out",
                 "not carried out"),
                ("fast", {"speed": 4, "kept up": True}, None, "cannot be judged"),
                ("behind", {"speed": 4, "kept up": False}, None, "could not keep up"),
                ("unsaid", {"records": 3}, None, "does not say its")):
            word, lines = judged(old, [made(top, name, **about)], {name: why})
            assert word == pilot_proof.NO_COMPARISON and said in lines[-1], (name, lines)
        # a crash that left no steps, and a record nobody can read
        bare = made(top, "bare", **{"games crashed": 1})
        os.remove(os.path.join(bare, "steps.json"))
        assert judged(old, [bare])[0] == pilot_proof.DIFFERENT
        torn = made(top, "torn")
        with open(os.path.join(torn, "steps.json"), "w", encoding="utf-8") as f:
            f.write("[{")
        word, lines = judged(old, [torn])
        assert word == pilot_proof.NO_COMPARISON and "cannot be read" in lines[-1], lines


def sides(top, old, new):
    """Run folders of two lists of run.json."""
    return ([made(top, f"{side}{i}", **about) for i, about in enumerate(abouts)]
            for side, abouts in (("old", old), ("new", new)))


def test_each_machine_against_its_own():
    """A machine that comes out otherwise, flown more on one side, is no difference."""
    def run(machine):
        return {"machine": machine, "read": {HULL: ["hull", 99.0 if machine == "a" else 70.0]}}
    with tempfile.TemporaryDirectory() as top:
        word, lines = judged(*sides(top, [run("a")] * 36 + [run("b")] * 12,
                                    [run("a")] * 12 + [run("b")] * 36))
        assert word == pilot_proof.MATCHED, lines
    with tempfile.TemporaryDirectory() as top:     # too few on one machine says nothing
        word, lines = judged(*sides(top, [run("a")] * 12 + [run("b")] * 3,
                                    [run("a")] * 12 + [run("b")] * 3))
        assert word == pilot_proof.UNDECIDED, lines


def test_systems_are_read():
    """A ship's systems are not in steps.json, and are compared all the same."""
    with tempfile.TemporaryDirectory() as top:
        word, lines = judged(*sides(top, [{"systems": {"Beta's system 3": 100.0}}] * 12,
                                    [{"systems": {"Beta's system 3": 60.0}}] * 12))
        assert word == pilot_proof.DIFFERENT and any("system 3" in x for x in lines), lines


def test_no_starbase_is_no_match():
    with tempfile.TemporaryDirectory() as top:
        blind = {"read": {pilot_proof.group_judge.NO_BASE: ["", "yes"]}}
        word, lines = judged(*sides(top, [{}] * 12, [{}] * 11 + [blind]))
        assert word == pilot_proof.NO_COMPARISON and "Starbase" in lines[-1], lines


def test_one_point_is_no_certainty():
    """Points are measured: the tolerance and the shares judge them."""
    name = "step 5 'fire secondary 1', beta sees points of 2"
    old = runs([99.22] * 12)
    new = runs([99.22] * 12)
    for i, (a, b) in enumerate(zip(old, new)):
        a[name], b[name] = ("points", 403), ("points", 404 if i == 0 else 403)
    for tolerance in ({"points": 1}, {}):
        word, lines = pilot_proof.decide(old, new, tolerance)
        assert word == pilot_proof.MATCHED, lines


def test_a_value_outside_every_old_one_differs():
    """Where the old runs themselves differ, a value none of them has is still new."""
    old = runs([99.22] * 12, messages=["a", "b"] * 6)
    word, lines = decide(old, runs([99.22] * 12, messages=["a", "b"] * 5 + ["a", "c"]))
    assert word == pilot_proof.DIFFERENT and "no old run has in 1 new" in lines[0], lines
    # a share of values both sides know: the shares find it, no certainty
    word, lines = decide(old, runs([99.22] * 12, messages=["b"] * 12))
    assert word == pilot_proof.DIFFERENT, lines
    assert not pilot_proof.certain(old, runs([99.22] * 12, messages=["b"] * 12))


def test_a_scene_nobody_knows_is_no_traceback():
    with tempfile.TemporaryDirectory() as top:
        good = [made(top, "old")]
        for name, about in (("none", {"scene": None}), ("gone", {"scene": "nowhere 1 0000"}),
                            ("changed", {"scene": "controls 1 00000000"})):
            folder = made(top, name, **about)
            word, lines = pilot_proof.judge(good, [folder])
            assert word == pilot_proof.NO_COMPARISON and "not known" in lines[-1], (name, lines)
        bare = made(top, "bare")
        with open(os.path.join(bare, "run.json"), "w", encoding="utf-8") as f:
            json.dump({"server": "stock"}, f)
        word, lines = pilot_proof.judge([bare], [bare])
        assert word == pilot_proof.NO_COMPARISON, lines
        assert any(x.startswith("left out") and "not known" in x for x in lines), lines


def test_systems_take_the_hulls_tolerance():
    name = "step 5 'fire secondary 1', beta sees Beta's system 3"
    old, new = runs([99.22] * 12), runs([99.22] * 12)
    for a, b in zip(old, new):
        a[name], b[name] = ("system", 90.0), ("system", 90.4)
    for tolerance, want in (({"hull": 2.0}, pilot_proof.MATCHED),
                            ({"hull": 2.0, "system": 0.1}, pilot_proof.DIFFERENT)):
        word, lines = pilot_proof.decide(old, new, tolerance)
        assert word == want, (tolerance, lines)


if __name__ == "__main__":
    TESTS = (test_chance_passes, test_a_changed_share_is_found,
             test_what_is_no_chance_differs_at_the_first, test_few_runs_say_nothing,
             test_what_can_be_found, test_a_failed_new_run_is_not_flown_over,
             test_each_machine_against_its_own, test_systems_are_read,
             test_no_starbase_is_no_match, test_one_point_is_no_certainty,
             test_a_value_outside_every_old_one_differs,
             test_a_scene_nobody_knows_is_no_traceback,
             test_systems_take_the_hulls_tolerance)
    for test in TESTS:
        test()
        print("ok ", test.__name__)
    print(f"{len(TESTS)}/{len(TESTS)} passed")
