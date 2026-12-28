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
         drop=lambda name, t: False, cut=False, steps=("fly 0",), obeys=True):
    """A run: these parts are hurt, the two named are healed at the rule's rate, and an
    order among the steps is obeyed or not."""
    queue = list(healed) + [n for n in hurt if n not in healed]
    crews = len(healed)
    whole = [{"what": repair_rates.FROM, "began": 0, "ended": 1}]
    t, given = 1, {}                        # an order, by the second it takes hold
    for what in steps:
        long = 2 if what.startswith("repair ") else 30
        whole.append({"what": what, "began": t, "ended": t + long - 1})     # then the next order
        if what.startswith("repair ") and obeys:
            given[t] = what[7:].replace("_", " ")
        t += long
    whole.append({"what": repair_rates.UNTIL, "began": t, "ended": t + 1})
    health = {name: PARTS[AT[name]][1] * percent / 100 for name, percent in hurt.items()}
    lines = []
    for now in range(t):
        listed = [n for n in queue if health[n] < PARTS[AT[n]][1]]
        if now - 1 in given:
            name = given[now - 1]
            busy = listed.index(name) < 2
            queue.remove(name)
            queue.insert(len(queue) if busy else 0, name)
            listed = [n for n in queue if n in listed]
        for name in (listed[:crews] if 0 < now < t - 1 else []):
            full, complexity = PARTS[AT[name]][1:]
            rate = repair_rates.POINTS / min(len(listed), 2) / complexity
            health[name] = min(full, health[name] + speed * rate)
        values = []
        for name, full, _ in PARTS:
            got = health.get(name, full)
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


def judged(steps_gained):
    """Whether a part's gain of so many 255ths, at the rule's rate, is enough to judge by."""
    rate, step = repair_rates.rule("Aft Tractor", 1), 4.0
    span = steps_gained * step / rate
    gains = {"Aft Tractor": (steps_gained * step, span, step)}
    return not repair_rates.judge(({"Aft Tractor"}, [("fly 0", [(["Aft Tractor"], gains)], [])]))


def main():
    two_only = {"hurt": {"Aft Torpedo": 50.0, "Aft Tractor": 70.0}}
    nothing = {"healed": ()}
    short = {"drop": lambda name, t: t == 9}
    ordered = {"steps": ("fly 0", "repair Hull", "fly 0", "repair Aft_Torpedo", "fly 0")}
    # one is soon whole and the one that waited takes its crew; then all of them are
    soon = {"hurt": {**HURT, "Aft Tractor": 95.0}}
    heals = {"hurt": {"Hull": 99.0, "Aft Torpedo": 80.0, "Aft Tractor": 85.0},
             "steps": ("fly 0",) * 4}
    cases = [
        ("one waits, then is healed, within a step", both(soon, soon) == "match"),
        ("and healed double as fast once it has a crew",
         both(soon, {**soon, "speed": 2.0}) == "different"),
        ("all become whole, at the right speed", both(heals, heals) == "match"),
        ("all become whole, at double speed on both",
         both({**heals, "speed": 2.0}, {**heals, "speed": 2.0}) == "different"),
        ("orders are obeyed alike", both(ordered, ordered) == "match"),
        ("another part waited first, the same orders obeyed",
         both(ordered, {**ordered, "healed": ("Hull", "Aft Tractor")}) == "match"),
        ("ours ignore the orders", both(ordered, {**ordered, "obeys": False}) == "different"),
        ("both ignore the orders", both({**ordered, "obeys": False},
                                        {**ordered, "obeys": False}) == "different"),
        ("alike runs match", verdict() == "match"),
        ("healed half as fast", verdict(speed=0.5) == "different"),
        ("all three at once", verdict(healed=tuple(HURT)) == "different"),
        ("nothing healed on both sides", both(nothing, nothing) == "different"),
        ("nothing had to wait, on both sides", both(two_only, two_only) == "different"),
        ("a part short in a report on both sides", both(short, short) == "refused"),
        ("the last half of the reports gone on both sides",
         both({"cut": True}, {"cut": True}) == "refused"),
        ("other steps", verdict(steps=("fly 0", "fly 0")) == "different"),
        ("half the rate would pass: not judged", not judged(3.6) and judged(3.9)),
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
