"""tools/shield_rates.py reads how fast shields fill, and finds where two runs differ.
python tests/test_shield_rates.py"""
import json
import os
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools"))
import shield_rates                                         # noqa: E402

RULE = shield_rates.rule()


def made(folder, speed=1.0, filling=(1,), screens=("alpha", "beta"), short=False, quiet=True):
    os.makedirs(folder)
    steps = [{"what": "beta fire primary 0", "began": 0, "ended": 1},
             {"what": shield_rates.QUIET if quiet else "alert 2", "began": 1, "ended": 41}]
    with open(os.path.join(folder, "steps.json"), "w") as f:
        json.dump(steps, f)
    for screen in screens:
        with open(os.path.join(folder, screen + ".log"), "w") as f:
            for t in range(42):
                v = [100.0] * 6
                for i in filling:
                    v[i] = 40.0 + speed * RULE[i] * t
                values = ",".join(f"{x:.2f}" for x in v[:5 if short else 6])
                f.write("\t".join(["0", str(t), "ship", "Alpha", "7", "1", "0", "0", "0",
                                   "0", "0", "0", "*", values, "0", "0 1 0"]) + "\n")
    return folder


def both(stock, ours):
    """"match", "different" or "refused"."""
    with tempfile.TemporaryDirectory() as folder:
        try:
            one = shield_rates.fills(made(os.path.join(folder, "a"), **stock))
            two = shield_rates.fills(made(os.path.join(folder, "b"), **ours))
        except (shield_rates.Incomplete, OSError):
            return "refused"
    return "different" if shield_rates.compare(one, two) else "match"


def main():
    cases = [
        ("alike runs match", both({}, {}) == "match"),
        ("ours fill faster", both({}, {"speed": 1.3}) == "different"),
        ("both fill faster than the rule", both({"speed": 2}, {"speed": 2}) == "different"),
        ("another facing fills", both({}, {"filling": (0,)}) == "different"),
        ("nothing fills on both sides", both({"filling": ()}, {"filling": ()}) == "refused"),
        ("a facing missing from reports on both sides",
         both({"short": True}, {"short": True}) == "refused"),
        ("the other screen missing on both sides",
         both({"screens": ("alpha",)}, {"screens": ("alpha",)}) == "refused"),
        ("no quiet step on both sides", both({"quiet": False}, {"quiet": False}) == "refused"),
    ]
    good = 0
    for name, ok in cases:
        good += bool(ok)
        print("ok  " if ok else "FAIL", name)
    print(f"{good}/{len(cases)} passed")
    return 0 if good == len(cases) else 1


if __name__ == "__main__":
    sys.exit(main())
