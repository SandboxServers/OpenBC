#!/usr/bin/env python3
"""tools/proof_judge.py: what counts towards a proof, and the drawn baseline rule."""
import contextlib
import io
import json
import os
import sys
import tempfile
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import proof_judge
import stock_controls as grader


def test_drawn_baseline():
    about = {"machine": "this-pc", "no_draw": None, "speed": None, "scene": "nosuch 1 0",
             "machine trusted": False, "pictures": {"alpha": 64.0, "server": 12.0},
             "halt ms": {"alpha": grader.HALT_MS}}
    assert "halts up to" in grader.drawn_baseline(about)
    assert grader.drawn_baseline({**about, "halt ms": {"alpha": grader.HALT_MS + 1}}) is None
    assert grader.drawn_baseline({**about, "halt ms": {}}) is None
    assert grader.untrusted(about) is None
    for change in ({"pictures": {"alpha": 40.0}}, {"pictures": None}, {"machine": "attic"},
                   {"no_draw": "64"}, {"speed": "4"}, {"spoiled": "x"}):
        assert grader.drawn_baseline({**about, **change}) is None, change
        assert grader.untrusted({**about, **change}), change
    # A scene with a limit for halts holds the run to it.
    with open(grader.LIMITS, encoding="utf-8") as f:
        name, limit = next((k, v["halt_ms"]) for k, v in json.load(f).items()
                           if isinstance(v, dict) and v.get("halt_ms"))
    there = {**about, "scene": name + " 1 0", "halt ms": {"alpha": limit}}
    assert "halts up to" in grader.drawn_baseline(there)
    assert grader.drawn_baseline({**there, "halt ms": {"alpha": limit + 1}}) is None
    assert grader.untrusted({"machine trusted": True}) is None


def test_quiet_drawn():
    with tempfile.TemporaryDirectory() as run:
        def put(name, text):
            with open(os.path.join(run, name), "w", encoding="ascii") as f:
                f.write(text)
        put("steps.json", json.dumps([{"began": 120.0, "ended": 130.0}]))
        # 9 s of loading, then a line a second: halts of 3000 before the steps, 800 in them.
        halts = [0, 0, 3000] + [16] * 12 + [800] + [16] * 20
        put("alpha.frames", "".join(f"{9000 if i == 0 else 1000}\t60\t0\t0\t0\t0\t{h}\n"
                                    for i, h in enumerate(halts)))
        put("alpha.log", "0\t109.0\tstate\tstarted\n")
        assert grader.step_halts(run) == {"alpha": 800}, grader.step_halts(run)
        about = {"machine": "this-pc", "no_draw": None, "speed": None, "scene": "nosuch 1 0",
                 "pictures": {"alpha": 64.0}, "halt ms": {"alpha": 3000}, "fights beside": 2,
                 "machine trusted": False}
        assert "over 500: name it" in grader.drawn_baseline(about, run)
        assert grader.drawn_baseline(about) is None             # no files to tell from
        assert grader.drawn_baseline({**about, "fights beside": 3}, run) is None
        assert grader.drawn_baseline({**about, "scene": "late 1 0"}, run) is None
        assert grader.drawn_baseline({**about, "scene": "late 1 0",
                                      "halt ms": {"alpha": 900}}, run)
        put("alpha.frames", "9000\t1\t0\t0\t0\t0\t0\n" + "1000\t60\t0\t0\t0\t0\t1001\n" * 40)
        assert grader.drawn_baseline(about, run) is None
        # a log that ends before the scene, or one without halts, tells nothing
        low = {**about, "halt ms": {"alpha": 100}}
        for text in ("9000\t1\t0\t0\t0\t0\t0\n" + "1000\t60\t0\t0\t0\t0\t16\n" * 5,
                     "9000\t1\t0\n" + "1000\t60\t0\n" * 40):
            put("alpha.frames", text)
            assert grader.step_halts(run) is None
            assert grader.drawn_baseline(low, run) is None
        # but a game told to leave has to reach only that far
        put("alpha.frames", "9000\t1\t0\t0\t0\t0\t0\n" + "1000\t60\t0\t0\t0\t0\t16\n" * 15)
        assert grader.step_halts(run) is None
        put("alpha.log", "0\t109.0\tstate\tstarted\n1\t123.0\tact\tquit\tdone\n")
        assert grader.step_halts(run) == {"alpha": 16}
        put("alpha.log", "0\t109.0\tstate\tstarted\n")
        # nor has a game the scene drops, which is killed; another's drop excuses nothing
        put("steps.json", json.dumps([{"what": "do hold", "began": 120.0, "ended": 123.0},
                                      {"what": "drop Alpha", "began": 123.0, "ended": 130.0}]))
        assert grader.step_halts(run) == {"alpha": 16}
        put("steps.json", json.dumps([{"what": "do hold", "began": 120.0, "ended": 123.0},
                                      {"what": "host boot Alpha", "began": 123.0,
                                       "ended": 130.0}]))
        assert grader.step_halts(run) == {"alpha": 16}
        put("steps.json", json.dumps([{"what": "do hold", "began": 120.0, "ended": 123.0},
                                      {"what": "drop Beta", "began": 123.0, "ended": 130.0}]))
        assert grader.step_halts(run) is None
        put("steps.json", json.dumps([{"began": 120.0, "ended": 130.0}]))
        # nor does one game's log for two games
        put("alpha.frames", "9000\t1\t0\t0\t0\t0\t0\n" + "1000\t60\t0\t0\t0\t0\t16\n" * 40)
        assert grader.drawn_baseline(low, run)
        assert grader.drawn_baseline({**low, "halt ms": {"alpha": 16, "beta": 16}}, run) is None


def test_untrusted_runs_do_not_count():
    with tempfile.TemporaryDirectory() as root:
        for n, trusted in enumerate((False, True)):
            folder = os.path.join(root, f"pu-{n}-late-stock-client")
            os.mkdir(folder)
            with open(os.path.join(folder, "run.json"), "w", encoding="utf-8") as f:
                json.dump({"scene": "late 1 0", "machine": "attic", "speed": None,
                           "machine trusted": trusted}, f)
        good, bad = proof_judge.counted(root, "pu", "late")
        assert not good and len(bad) == 2, (good, bad)
        assert "not judged" in bad[0] and "no steps" in bad[1], bad


def test_only_matched_proves(monkeypatched=None):
    real = grader.compare
    try:
        for verdicts, word in (((grader.MATCHED,) * 3, "PROVEN"),
                               ((grader.INCONCLUSIVE,) * 3, "UNDECIDED"),
                               ((grader.MATCHED, grader.TO_CONFIRM, grader.MATCHED), "UNDECIDED"),
                               ((grader.MATCHED, grader.DIFFERENT, grader.MATCHED), "NOT PROVEN")):
            said = iter(verdicts)
            grader.compare = lambda *a, **k: next(said)
            assert proof_judge.judge(["a", "b", "c"], ["d", "e", "f"])[0] == word, verdicts
    finally:
        grader.compare = real


def test_drawn_rule_over_trust():
    about = {"machine": "this-pc", "no_draw": None, "speed": None, "scene": "nosuch 1 0",
             "machine trusted": True, "pictures": {"alpha": 64.0},
             "halt ms": {"alpha": grader.DRAWN_HALT_MS + 1}, "fights beside": 2}
    assert proof_judge.outside_drawn_rule(about, None)
    assert proof_judge.outside_drawn_rule({**about, "halt ms": {"alpha": 100}}, None) is None
    assert proof_judge.outside_drawn_rule({**about, "no_draw": "64"}, None) is None


def test_join_load():
    """One stall of a game that loads inside a "join" step is left out, and no other."""
    since = grader.JOIN_LOAD_SINCE
    steps = [{"what": "join Beta", "began": 120.0, "ended": 126.5},
             {"what": "target Beta", "began": 126.5, "ended": 130.0}]
    with tempfile.TemporaryDirectory() as run:
        def put(halts, pictures=60):
            with open(os.path.join(run, "beta.frames"), "w", encoding="ascii") as f:
                f.write("".join(f"{9000 if i == 0 else 1000}\t{pictures}\t0\t0\t0\t0\t{h}\n"
                                for i, h in enumerate(halts)))

        def halted(**stalls):
            halts = [16] * 30
            for at, ms in stalls.items():
                halts[int(at[1:])] = ms
            return halts

        with open(os.path.join(run, "steps.json"), "w", encoding="ascii") as f:
            json.dump(steps, f)
        with open(os.path.join(run, "beta.log"), "w", encoding="ascii") as f:
            f.write("0\t109.0\tstate\tstarted\n")
        about = {"machine": "this-pc", "no_draw": None, "speed": None, "scene": "nosuch 1 0",
                 "pictures": {"beta": 64.0}, "halt ms": {"beta": 1500}, "fights beside": 1,
                 "began": since}
        # line n ends at 109 + n seconds: line 12 runs from 120 to 121
        put(halted(l13=1500))
        assert "join load left out: beta 1500" in grader.drawn_baseline(about, run)
        assert grader.step_halts(run) == {"beta": 1500}, "asked without it, nothing is left out"
        assert grader.drawn_baseline({**about, "began": since - 1}, run) is None
        assert grader.drawn_baseline({**about, "scene": "late 1 0"}, run) is None
        for why, halts in (("straddles the end of the join step", halted(l18=1500)),
                           ("a second stall after it", halted(l13=1500, l20=1500)),
                           ("a second in the join step", halted(l12=1500, l14=1500)),
                           ("too long", halted(l13=2001)),
                           ("not steady before the next step", halted(l17=1500))):
            put(halts)
            assert grader.drawn_baseline(about, run) is None, why
        put(halted(l13=1500), pictures=40)
        assert grader.drawn_baseline(about, run) is None, "the picture is not steady after"
        put(halted(l13=1500))
        for other in ("alpha", "server"):   # who does not join has no load to leave out
            for end, text in ((".frames", None), (".log", "0\t109.0\tstate\tstarted\n")):
                if text is None:
                    with open(os.path.join(run, "beta.frames"), encoding="ascii") as f:
                        text = f.read()
                with open(os.path.join(run, other + end), "w", encoding="ascii") as f:
                    f.write(text)
            assert grader.drawn_baseline(about, run) is None, f"{other}'s halt during a join"
            assert grader.step_halts(run, {}) [other] == 1500
            os.remove(os.path.join(run, other + ".frames"))


def test_untrusted_is_refused():
    """compare() takes no run of a machine not judged, as first, further or confirming."""
    with tempfile.TemporaryDirectory() as root:
        runs = []
        for n in range(3):
            runs.append(os.path.join(root, str(n)))
            os.mkdir(runs[n])
            with open(os.path.join(runs[n], "steps.json"), "w", encoding="utf-8") as f:
                f.write("[]" + " " * n)
            with open(os.path.join(runs[n], "run.json"), "w", encoding="utf-8") as f:
                json.dump({"scene": "late 1 0", "machine": "attic", "speed": None,
                           "machine trusted": n != 1}, f)
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            verdict = grader.compare(runs[0], runs[1], [runs[2]])
        assert verdict == grader.NO_COMPARISON and "not judged" in out.getvalue()
        assert "not judged" in grader.unfit([{}], {"machine trusted": False}, {"steps": []})


def test_paired_only():
    """A drawn run of a machine that is judged against itself only."""
    about = {"machine": "laptop-drawn", "machine trusted": False, "no_draw": None,
             "speed": None, "scene": "nosuch 1 0", "pictures": {"alpha": 200.0},
             "halt ms": {"alpha": 100}}
    assert grader.paired_only(about)
    assert grader.untrusted(about), "no other judge takes it"
    assert grader.untrusted(about, paired=True) is None
    for change in ({"machine": "attic"}, {"scene": "ram 1 0"}, {"no_draw": "64"},
                   {"halt ms": {"alpha": grader.HALT_MS + 1}}, {"pictures": None}):
        assert not grader.paired_only({**about, **change}), change
        assert grader.untrusted({**about, **change}, paired=True), change
    rules = [{"do": "fire", "events": ["Beta shield 1 falls", "Beta hull holds"]}, {"do": "go"}]
    assert grader.without_shields(rules) == [{"do": "fire", "events": ["Beta hull holds"]},
                                             {"do": "go"}]
    steps = [{"alpha": {"ships": {"Beta": {"hull": "90", "shields": "1,2"}}}}]
    seen = grader.health(grader.even_shields(steps)[0]["alpha"])
    assert seen == {"Beta's hull": 90.0, "Beta's shield 0": 100.0, "Beta's shield 1": 100.0}
    hits = {"steps": [{"do": "fire", "events": ["Beta shield 1 falls"]}]}
    hull = {"steps": [{"do": "ram", "events": ["Beta hull holds"]}]}
    assert grader.paired_verdict(grader.MATCHED, "nosuch", hits) == grader.INCONCLUSIVE
    assert grader.paired_verdict(grader.MATCHED, "shieldraise", hull) == grader.INCONCLUSIVE
    assert grader.paired_verdict(grader.MATCHED, "nosuch", hull) == grader.MATCHED
    looked = {"steps": [{"do": "fire", "look": "gear hurt"}]}
    assert grader.paired_verdict(grader.MATCHED, "nosuch", looked) == grader.INCONCLUSIVE
    assert grader.paired_verdict(grader.DIFFERENT, "nosuch", hits) == grader.DIFFERENT
    with tempfile.TemporaryDirectory() as root:
        runs = []
        for n, machine in enumerate(("this-pc", "laptop-drawn")):
            runs.append(os.path.join(root, str(n)))
            os.mkdir(runs[n])
            with open(os.path.join(runs[n], "steps.json"), "w", encoding="utf-8") as f:
                f.write("[]" + " " * n)
            with open(os.path.join(runs[n], "run.json"), "w", encoding="utf-8") as f:
                json.dump({**about, "machine": machine, "machine trusted": machine == "this-pc"},
                          f)
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            verdict = grader.compare(runs[0], runs[1])
        assert verdict == grader.NO_COMPARISON and "same machine" in out.getvalue()


def test_crash_on_a_paired_machine():
    """A crash is confirmed by a run of the same machine, judged as the comparison is."""
    about = {"machine": "laptop-drawn", "machine trusted": False, "no_draw": None,
             "speed": None, "scene": "nosuch 1 0", "pictures": {"alpha": 200.0},
             "halt ms": {"alpha": 100}, "server": "ours", "games crashed": 1}
    stock = {**about, "server": "stock", "games crashed": 0}
    with tempfile.TemporaryDirectory() as root:
        for name, x in (("same", about), ("other", {**about, "machine": "this-pc",
                                                    "machine trusted": True})):
            os.mkdir(os.path.join(root, name))
            with open(os.path.join(root, name, "steps.json"), "w", encoding="utf-8") as f:
                f.write("[]")
            with open(os.path.join(root, name, "run.json"), "w", encoding="utf-8") as f:
                json.dump(x, f)
        for name, verdict in (("same", grader.DIFFERENT), ("other", grader.TO_CONFIRM)):
            with contextlib.redirect_stdout(io.StringIO()):
                assert grader.broke((stock, about), [os.path.join(root, name)],
                                    "a", "b", True) == verdict, name


def test_old_version_is_left_out():
    why = proof_judge.not_of_the_scene([{}], {"scene": "late 999 0"})
    assert "was changed since" in why, why


def test_list():
    with tempfile.TemporaryDirectory() as root:
        path = os.path.join(root, "list")
        with open(path, "wb") as f:
            f.write(b"ram\r\ncloaks")
        proof_judge.add_to_list(path, "hull")
        proof_judge.add_to_list(path, "ram")
        with open(path, "rb") as f:
            assert f.read() == b"ram\r\ncloaks\r\nhull\r\n"


def test_six():
    """Six of each, all of them; fewer is waiting, and the book says it once."""
    runs = {k: [f"{k}{i}" for i in range(n)] for k, n in (("p[de]", 6), ("pu", 5))}
    asked = []

    def counted(root, pattern, scene, each=3):
        return runs[pattern][:each], []

    with tempfile.TemporaryDirectory() as top, \
            mock.patch.object(proof_judge, "counted", counted), \
            mock.patch.object(proof_judge, "judge",
                              lambda d, u, repeat: asked.append((len(d), len(u), repeat)) or ("PROVEN", "")), \
            mock.patch.object(grader, "load", lambda f: ([], {})), \
            mock.patch.object(grader, "drawn_baseline", lambda *a: None):
        book = os.path.join(top, "book")
        with contextlib.redirect_stdout(io.StringIO()) as out:
            proof_judge.main([top, "shields", "--book", book, "--six"])
        assert "waiting: 6 drawn, 5 undrawn" in out.getvalue() and not asked
        runs["pu"].append("pu5")
        with contextlib.redirect_stdout(io.StringIO()):
            proof_judge.main([top, "shields", "--book", book, "--six"])
            proof_judge.main([top, "shields", "--book", book, "--six"])
        assert asked == [(6, 6, True)], asked
    try:
        with contextlib.redirect_stderr(io.StringIO()):
            proof_judge.main([".", "--book", "x", "--six"])
    except SystemExit:
        pass
    else:
        raise AssertionError("--six without scenes")


def test_same_machine():
    """A NOT PROVEN beside drawn originals of another machine is not settled, and the book
    takes the scene again once drawn ones of that machine are there."""
    drawn = {f"d{i}": "here" for i in range(3)}
    undrawn = [f"u{i}" for i in range(3)]

    def counted(root, pattern, scene, each=3):
        return (list(drawn) if pattern == "p[de]" else undrawn)[:each], []

    def load(folder):
        return [], {"machine": drawn.get(folder, "there")}

    with tempfile.TemporaryDirectory() as top, \
            mock.patch.object(proof_judge, "counted", counted), \
            mock.patch.object(proof_judge, "judge",
                              lambda d, u, repeat: ("PROVEN", "") if "e0" in d else ("NOT PROVEN", "hull")), \
            mock.patch.object(grader, "load", load), \
            mock.patch.object(grader, "drawn_baseline", lambda *a: None):
        book, names = os.path.join(top, "book"), os.path.join(top, "list")
        open(names, "wb").close()
        asked = [top, "shields", "--book", book, "--list", names]

        def rows():
            with contextlib.redirect_stdout(io.StringIO()):
                proof_judge.main(asked)
            with open(book, encoding="utf-8") as f:
                return [x.split("\t")[2] for x in f]

        assert rows() == [grader.ELSEWHERE]
        assert rows() == [grader.ELSEWHERE]     # said once
        with open(names, "rb") as f:
            assert not f.read()
        drawn.update({f"e{i}": "there" for i in range(3)})
        assert rows() == [grader.ELSEWHERE, "PROVEN"]
        assert rows() == [grader.ELSEWHERE, "PROVEN"]


def test_near():
    """Undrawn runs of the drawn originals' machine come first, whatever would be found."""
    runs = {"p[de]": ["d0", "d1", "d2"], "pu": ["a0", "a1", "a2", "b0", "b1", "b2"]}

    def counted(root, pattern, scene, each=3):
        return runs[pattern][:each], []

    def load(folder):
        return [], {"machine": "there" if folder.startswith("a") else "here"}

    asked = []
    with tempfile.TemporaryDirectory() as top, \
            mock.patch.object(proof_judge, "counted", counted), \
            mock.patch.object(grader, "load", load), \
            mock.patch.object(grader, "drawn_baseline", lambda *a: None):
        for n, word in enumerate(("PROVEN", "NOT PROVEN", "UNDECIDED")):
            book = os.path.join(top, str(n))
            with mock.patch.object(proof_judge, "judge",
                                   lambda d, u, repeat: asked.append(u) or (word, "")), \
                    contextlib.redirect_stdout(io.StringIO()):
                proof_judge.main([top, "shields", "--book", book])
        assert asked == [["b0", "b1", "b2"]] * 3, asked
        assert proof_judge.near(top, "shields", [], 3)[0] == ["a0", "a1", "a2"]
        runs["pu"] = ["a0", "a1", "a2", "b0"]
        assert proof_judge.near(top, "shields", runs["p[de]"], 3)[0] == ["b0", "a0", "a1"]
        # a row marked superseded no longer stands for its scene
        book = os.path.join(top, "old")
        with open(book, "w", encoding="utf-8") as f:
            f.write("shields\t03:00\tNOT PROVEN\tsuperseded: judged again; hull\t\n")
        runs["pu"] = ["b0", "b1", "b2"]
        with mock.patch.object(proof_judge, "judge", lambda d, u, repeat: ("PROVEN", "")), \
                contextlib.redirect_stdout(io.StringIO()) as out:
            proof_judge.main([top, "shields", "--book", book])
        assert "shields PROVEN" in out.getvalue(), out.getvalue()


def test_superseded_loses_the_mark():
    """A proof marked superseded takes its scene off the proven list and nothing else,
    waiting or not proven, and only a new PROVEN puts it back."""
    runs = {"p[de]": [], "pu": []}

    def counted(root, pattern, scene, each=3):
        return runs[pattern][:each], []

    with tempfile.TemporaryDirectory() as top, \
            mock.patch.object(proof_judge, "counted", counted), \
            mock.patch.object(grader, "load", lambda f: ([], {})), \
            mock.patch.object(grader, "drawn_baseline", lambda *a: None):
        book, names, marked, six = (os.path.join(top, x)
                                    for x in ("book", "list", "proven-scenes", "six"))

        def put(path, text):
            with open(path, "wb") as f:
                f.write(text)

        def read(path):
            with open(path, "rb") as f:
                return f.read()

        def judged(word=None, *more):
            with mock.patch.object(proof_judge, "judge", lambda d, u, repeat: (word, "")), \
                    contextlib.redirect_stdout(io.StringIO()):
                proof_judge.main([top, "shields", "--book", book, "--list", names, *more])
            assert read(names) == b"ram\r\nshields\r\n"      # flown on either way
            return read(marked)

        old = b"shields\t03:00\tPROVEN\tsuperseded: judged again\t\n"
        put(book, old)
        put(names, b"ram\r\nshields\r\n")
        put(marked, b"ram\r\nshields\r\n")
        assert judged() == b"ram\r\n"                 # more runs awaited
        runs.update({"p[de]": ["d0", "d1", "d2"], "pu": ["u0", "u1", "u2"]})
        assert judged("UNDECIDED") == b"ram\r\n"
        put(book, old)
        assert judged("PROVEN") == b"ram\r\nshields\r\n"
        assert judged() == b"ram\r\nshields\r\n"      # and stays
        put(book, old)
        put(six, b"shields\t04:00\tPROVEN\tMATCHED\t\n")
        assert b"shields" in judged("UNDECIDED", "--also", six)
        os.remove(marked)                               # a first proof makes the list
        os.remove(book)
        assert judged("PROVEN") == b"shields\n"


def test_repeat():
    """--six: the same difference in two undrawn runs, not one run's DIFFERENT."""
    speed, path = (3, "alpha sees points of 2"), (4, "beta sees Alpha's path")

    def judged(each, repeat=True):
        said = iter(each)

        def compare(*a, found=None):
            verdict, seen = next(said)
            found.update(seen)
            return verdict
        with mock.patch.object(grader, "compare", compare):
            return proof_judge.judge(["d"] * 6, ["u"] * len(each), repeat)[0]

    ok = (grader.MATCHED, {})
    one = (grader.DIFFERENT, {speed: "+"})
    assert judged([one, ok, ok]) == "UNDECIDED"
    assert judged([one, (grader.TO_CONFIRM, {speed: "+"}), ok]) == "NOT PROVEN"
    assert judged([one, (grader.DIFFERENT, {path: "+x"}), ok]) == "UNDECIDED"
    assert judged([one, (grader.DIFFERENT, {speed: "-"}), ok]) == "UNDECIDED"
    assert judged([ok, ok, ok]) == "PROVEN"
    # three of each as before: the grader's DIFFERENT is enough
    assert judged([one, ok, ok], repeat=False) == "NOT PROVEN"


def main():
    tests = [test_only_matched_proves, test_drawn_rule_over_trust, test_join_load, test_untrusted_is_refused,
             test_paired_only, test_crash_on_a_paired_machine,
             test_drawn_baseline, test_quiet_drawn, test_untrusted_runs_do_not_count,
             test_old_version_is_left_out, test_list,
             test_six, test_repeat,
             test_same_machine, test_near,
             test_superseded_loses_the_mark]
    for test in tests:
        test()
        print("ok  ", test.__name__)
    print(f"{len(tests)}/{len(tests)} passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
