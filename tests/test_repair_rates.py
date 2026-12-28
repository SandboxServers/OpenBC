"""tools/repair_rates.py says which parts the crews healed, and finds where two runs differ.
python tests/test_repair_rates.py"""
import json
import os
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools"))
import repair_rates                                         # noqa: E402

PARTS = repair_rates.ship()
AT = {name: i for i, (name, _, _) in enumerate(PARTS)}
HURT = {"Hull": 90.0, "Aft Torpedo": 50.0, "Aft Tractor": 70.0}


def made(folder, healed=("Aft Torpedo", "Aft Tractor"), speed=1.0, hurt=HURT,
         drop=lambda name, t: False, cut=False, steps=("fly 0",)):
    """A run: these parts are hurt, those are healed at the rule's rate."""
    whole = [{"what": repair_rates.FROM, "began": 0, "ended": 1}]
    t = 1
    for what in steps:
        whole.append({"what": what, "began": t, "ended": t + 30})
        t += 30
    whole.append({"what": repair_rates.UNTIL, "began": t, "ended": t + 1})
    health = {name: PARTS[AT[name]][1] * percent / 100 for name, percent in hurt.items()}
    lines = []
    for now in range(t):
        values = []
        for name, full, complexity in PARTS:
            got = health.get(name, full)
            if name in healed:
                got = min(full, got + speed * 16.0 / complexity * now)
            values.append("*" if got >= full else "%.2f" % (100 * got / full))
        if drop(None, now):
            values = values[:-1]
        text = ",".join(values)
        lines.append(f"0\t{now}\tship\tAlpha\t7\t1")
        lines.append(f"0\t{now}\tparts\t7\t0\t{text[:40]}")
        if not cut:
            lines.append(f"0\t{now}\tparts\t7\t1\t{text[40:]}")
    os.makedirs(folder)
    with open(os.path.join(folder, "alpha.log"), "w", encoding="latin-1") as f:
        f.write("\n".join(lines) + "\n")
    with open(os.path.join(folder, "steps.json"), "w", encoding="utf-8") as f:
        json.dump(whole, f)
    return folder


def verdict(**ours):
    return both({}, ours)


def both(stock, ours):
    """"match", "different" or "refused"."""
    with tempfile.TemporaryDirectory() as folder:
        try:
            one = repair_rates.work(made(os.path.join(folder, "a"), **stock))
            two = repair_rates.work(made(os.path.join(folder, "b"), **ours))
        except repair_rates.Incomplete:
            return "refused"
    return "different" if repair_rates.compare(one, two) else "match"


def main():
    two_only = {"hurt": {"Aft Torpedo": 50.0, "Aft Tractor": 70.0}}
    nothing = {"healed": ()}
    short = {"drop": lambda name, t: t == 9}
    cases = [
        ("alike runs match", verdict() == "match"),
        ("another part waits", verdict(healed=("Hull", "Aft Tractor")) == "different"),
        ("healed half as fast", verdict(speed=0.5) == "different"),
        ("all three at once", verdict(healed=tuple(HURT)) == "different"),
        ("nothing healed on both sides", both(nothing, nothing) == "different"),
        ("nothing had to wait, on both sides", both(two_only, two_only) == "different"),
        ("a part short in a report on both sides", both(short, short) == "refused"),
        ("the last half of the reports gone on both sides",
         both({"cut": True}, {"cut": True}) == "refused"),
        ("other steps", verdict(steps=("fly 0", "repair Hull")) == "different"),
        ("no step to judge on both sides", both({"steps": ()}, {"steps": ()}) == "refused"),
    ]
    good = 0
    for name, ok in cases:
        good += bool(ok)
        print("ok  " if ok else "FAIL", name)
    print(f"{good}/{len(cases)} passed")
    return 0 if good == len(cases) else 1


if __name__ == "__main__":
    sys.exit(main())
