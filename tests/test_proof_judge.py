#!/usr/bin/env python3
"""tools/proof_judge.py: what counts towards a proof, and the drawn baseline rule."""
import json
import os
import sys
import tempfile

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
    for change in ({"pictures": {"alpha": 40.0}}, {"pictures": None}, {"machine": "laptop"},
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


def test_untrusted_runs_do_not_count():
    with tempfile.TemporaryDirectory() as root:
        for n, trusted in enumerate((False, True)):
            folder = os.path.join(root, f"pu-{n}-late-stock-client")
            os.mkdir(folder)
            with open(os.path.join(folder, "run.json"), "w", encoding="utf-8") as f:
                json.dump({"scene": "late 1 0", "machine": "node3", "speed": None,
                           "machine trusted": trusted}, f)
        good, bad = proof_judge.counted(root, "pu", "late")
        assert not good and len(bad) == 2, (good, bad)
        assert "not judged" in bad[0] and "no steps" in bad[1], bad


def test_list():
    with tempfile.TemporaryDirectory() as root:
        path = os.path.join(root, "list")
        with open(path, "wb") as f:
            f.write(b"ram\r\ncloaks")
        proof_judge.add_to_list(path, "hull")
        proof_judge.add_to_list(path, "ram")
        with open(path, "rb") as f:
            assert f.read() == b"ram\r\ncloaks\r\nhull\r\n"


def main():
    tests = [test_drawn_baseline, test_untrusted_runs_do_not_count, test_list]
    for test in tests:
        test()
        print("ok  ", test.__name__)
    print(f"{len(tests)}/{len(tests)} passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
