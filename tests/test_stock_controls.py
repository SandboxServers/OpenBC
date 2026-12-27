"""The comparison of two runs has to see what differs: python tests/test_stock_controls.py"""
import contextlib
import io
import json
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import stock_controls  # noqa: E402


def side(hull="95", shields="96,100", errors=()):
    def ship(h, s):
        return {"gear": "x=1", "hull": h, "shields": s, "at": None, "id": "1", "dead": "0"}
    return {"ships": {"Alpha": ship(hull, shields), "Beta": ship("*", "100,100")},
            "scores": [], "state": "flying", "players": None, "messages": [],
            "errors": list(errors)}


def step(what="fire primary 1", answer="done", **seen):
    return {"what": what, "answer": answer, "look": "gear hurt", "alpha": side(**seen),
            "beta": side(**seen)}


def without_beta():
    s = step()
    s["beta"] = {}
    return s


CASES = [       # name, first run, second run, do they differ?
    ("same", [step()], [step()], False),
    ("a little scatter", [step()], [step(hull="91")], False),
    ("hull 95 and 1", [step()], [step(hull="1")], True),
    ("shield 96 and 1", [step()], [step(shields="1,100")], True),
    ("a pilot failed", [step()], [step(errors=["boom"])], True),
    ("other steps", [step()], [step("fly 0")], True),
    ("a step was skipped", [step(), step("fly 0")], [step()], True),
    ("a player was missing", [step()], [without_beta()], True),
    ("nothing happened", [], [], True),
    ("neither round ended", [step(answer="never over")], [step(answer="never over")], True),
    ("nobody was killed", [step(answer="never lost")], [step(answer="never lost")], True),
]


def differ(first, second):
    with tempfile.TemporaryDirectory() as folder:
        for name, steps in (("a", first), ("b", second)):
            os.mkdir(os.path.join(folder, name))
            with open(os.path.join(folder, name, "steps.json"), "w", encoding="utf-8") as f:
                json.dump(steps, f)
        with contextlib.redirect_stdout(io.StringIO()):
            return bool(stock_controls.compare(os.path.join(folder, "a"),
                                               os.path.join(folder, "b")))


def main():
    wrong = 0
    for name, first, second, want in CASES:
        ok = differ(first, second) == want
        wrong += not ok
        print("ok  " if ok else "FAIL", name)
    print(f"{len(CASES) - wrong}/{len(CASES)} passed")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
