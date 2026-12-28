"""tools/power_rates.py reads whole samples of the power draws, or none.
python tests/test_power_rates.py"""
import os
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools"))
import power_rates                                          # noqa: E402

NAMES = ("Shield Generator", "Disruptor Beams", "Disruptor Cannons", "Torpedoes",
         "Impulse Engines", "Warp Engines", "Sensor Array")
FULL, RESERVE = 1000.0, 500.0


def charges():
    """A made up run: the reserve drains, then the main battery, then both fill."""
    main, backup = FULL, RESERVE
    for t in range(120):
        yield t, main, backup
        if t < 40:
            backup = max(backup - 20, 0.0)
        elif t < 60:
            main = main - 20
        elif main < FULL:
            main = min(main + 25, FULL)
        else:
            backup = min(backup + 25, RESERVE)


def log(give=lambda name, t: 40.0, drop=lambda t, part: False, per_line=3):
    lines = []
    for t, main, backup in charges():
        entries = [f"{n}=100,125%,{give(n, t):.1f},1" for n in NAMES]
        parts = [entries[i:i + per_line] for i in range(0, len(entries), per_line)]
        for i, part in enumerate(parts, 1):
            if not drop(t, i):
                lines.append("\t".join([str(len(lines)), "0.000", "draws", f"{t}.00", "Alpha",
                                        f"{main} {backup} 800.0 0.0",
                                        f"{i}/{len(parts)}/{len(NAMES)}", "|".join(part)]))
    return "".join(line + "\n" for line in lines)


class Fake:
    """Stands in for a ship, its power, its systems, and for App and string."""
    def __init__(self, **calls):
        self.__dict__.update({k: (v if callable(v) else (lambda v=v: v))
                              for k, v in calls.items()})


def piloted(names):
    """What tools/stock_pilot/Local.py itself writes for a ship with these systems."""
    with open(os.path.join(HERE, "..", "tools", "stock_pilot", "Local.py"), "rb") as f:
        source = f.read().decode("latin-1").replace("\r\n", "\n")
    start = source.index("DRAWS = ")
    lines = []

    def log(*what):                  # as Log() there: tabs, and at most 230 characters
        lines.append("\t".join([str(len(lines)), "1798451390.796",
                                *map(str, what)])[:230] + "\n")
    systems = [Fake(GetName=n, GetNormalPowerWanted=150.0, GetPowerPercentageWanted=1.25,
                    GetPowerReceived=187.5, IsOn=1) for n in names]
    power = Fake(GetMainBatteryPower=99215.7, GetBackupBatteryPower=100000.0,
                 GetPowerOutput=800.0, GetPowerDispensed=0.0)
    app = Fake(IsNull=lambda x: 0, PoweredSubsystem_Cast=lambda x: x)
    app.g_kUtopiaModule = Fake(GetGameTime=1234.5)
    space = {"App": app,
             "string": Fake(join=lambda parts, by: by.join(parts)), "Log": log}
    exec(source[start:source.index("def Hit(", start)], space)
    space["Draws"](Fake(GetPowerSubsystem=power, GetSubsystems=systems,
                        GetName="A ship with a long name"))
    return "".join(lines)


def rows(text):
    with tempfile.TemporaryDirectory() as folder:
        with open(os.path.join(folder, "alpha.log"), "w", encoding="latin-1") as f:
            f.write(text)
        return power_rates.read(os.path.join(folder, "alpha.log"))


def verdict(stock, ours):
    """"match", "different" or "refused"."""
    try:
        sides = [[power_rates.figures(rows(text)) for text in side] for side in (stock, ours)]
    except power_rates.Incomplete:
        return "refused"
    return "different" if power_rates.compare(*sides) else "match"


def main():
    whole = log()
    less = log(give=lambda name, t: 20.0 if name == "Sensor Array" and 40 <= t < 60 else 40.0)
    one_part = log(drop=lambda t, part: t == 50 and part == 3)
    every_third = log(drop=lambda t, part: part == 3)
    cut = whole.replace("Sensor Array=100,125%,40.0,1", "Sensor Arr", 1)
    old = "1\t0.000\tdraws\t1.00\tAlpha\t1000 500 800 0\tShield Generator=100,100%,4.0,1|Warp\n"
    two = [power_rates.figures(rows(whole))] * 2
    many = [f"Disruptor Cannons {i}" for i in range(14)]
    cases = [
        ("what the pilot writes of 14 systems is read whole",
         sorted(rows(piloted(many))[0][3]) == sorted(many)),
        ("all seven systems are read", sorted(rows(whole)[0][3]) == sorted(NAMES)),
        ("alike runs match", verdict([whole] * 3, [whole] * 3) == "match"),
        ("the last system given less is found", verdict([whole] * 3, [whole, less]) == "different"),
        ("one part gone on both sides", verdict([one_part] * 3, [one_part]) == "refused"),
        ("a part gone from every sample on both sides",
         verdict([every_third] * 3, [every_third]) == "refused"),
        ("a part gone on one side", verdict([whole] * 3, [one_part]) == "refused"),
        ("a line cut short", verdict([cut] * 3, [cut]) == "refused"),
        ("a row from before the parts", verdict([old] * 3, [old]) == "refused"),
        ("no rows at all", power_rates.compare([power_rates.figures(rows(whole))] * 3, []) != []),
        ("two runs of the original are too few", power_rates.compare(two, two) != []),
        ("a figure that neither side has", power_rates.compare(
            [{"backup falls": 1.0}] * 3, [{"backup falls": 1.0}]) != []),
    ]
    good = 0
    for name, ok in cases:
        good += bool(ok)
        print("ok  " if ok else "FAIL", name)
    print(f"{good}/{len(cases)} passed")
    return 0 if good == len(cases) else 1


if __name__ == "__main__":
    sys.exit(main())
