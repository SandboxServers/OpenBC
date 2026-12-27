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


def silent(seconds, state="flying"):
    s = step()
    s["alpha"].update(silent=seconds, state=state)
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
    ("both logs were empty", [silent(None, None)], [silent(None, None)], True),
    ("both logs stopped", [silent(30.0)], [silent(30.0)], True),
    ("a log one second old", [silent(1.0)], [silent(1.0)], False),
    ("neither round ended", [step(answer="never over")], [step(answer="never over")], True),
    ("nobody was killed", [step(answer="never lost")], [step(answer="never lost")], True),
]


def differ(first, second, *more):
    with tempfile.TemporaryDirectory() as folder:
        more = {f"more{i}": steps for i, steps in enumerate(more)}
        for name, steps in {"a": first, "b": second, **more}.items():
            os.mkdir(os.path.join(folder, name))
            with open(os.path.join(folder, name, "steps.json"), "w", encoding="utf-8") as f:
                json.dump(steps, f)
        with contextlib.redirect_stdout(io.StringIO()):
            return bool(stock_controls.compare(os.path.join(folder, "a"),
                                               os.path.join(folder, "b"),
                                               [os.path.join(folder, x) for x in more]))


def kill(points, kills=1, place=0.0):
    s = step("do attack until Beta", "lost")
    s["look"] = "scores place"
    for x in ("alpha", "beta"):
        s[x]["scores"] = f"2:{kills},3:0 2:0,3:{kills} 2:{points}"
        s[x]["ships"]["Alpha"]["at"] = [place if x == "beta" else 0.0, 0.0, 0.0]
    return [s]


def slider(percent):
    s = step("alert 0")
    s["look"] = "gear"
    for x in ("alpha", "beta"):
        s[x]["ships"]["Alpha"]["gear"] = f"power=-,{percent},100"
    return [s]


# With more runs of the original, its own scatter does not count, and more than that does.
SCATTER = [
    ("points among the original's", kill(1749), kill(1775), [kill(1790)], False),
    ("points just outside", kill(1749), kill(1800), [kill(1790)], False),
    ("points far outside", kill(1749), kill(2071), [kill(1790)], True),
    ("one kill more", kill(1749), kill(1775, kills=2), [kill(1790)], True),
    ("a place it was unsure of too", kill(1749), kill(1749, place=9.0),
     [kill(1749, place=9.0)], False),
    ("a place it was always sure of", kill(1749), kill(1749, place=9.0), [kill(1749)],
     True),
    ("a slider as in one of them", slider(-125), slider(125), [slider(125)], False),
    ("a slider as in none of them", slider(-125), slider(50), [slider(125)], True),
    ("other steps in one", kill(1749), kill(1749), [[step()]], True),
]


def on_map(name):
    steps = [step()]
    for x in ("alpha", "beta"):
        steps[0][x]["map"] = name
    return steps


CASES += [("the same map", on_map("Multi3"), on_map("Multi3"), False),
          ("another map", on_map("Multi3"), on_map("Multi1"), True),
          ("a map not recorded in one", on_map("Multi3"), on_map(None), True)]


def main():
    wrong = 0
    for name, first, second, want in CASES:
        ok = differ(first, second) == want
        wrong += not ok
        print("ok  " if ok else "FAIL", name)
    for name, first, second, more, want in SCATTER:
        ok = differ(first, second, *more) == want
        wrong += not ok
        print("ok  " if ok else "FAIL", name)
    total = len(CASES) + len(SCATTER)
    print(f"{total - wrong}/{total} passed")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
