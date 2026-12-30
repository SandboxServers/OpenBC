"""tools/update_rates.py files each update under how far off its ship was.
python tests/test_update_rates.py"""
import json
import os
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools"))
sys.path.insert(0, HERE)
import test_world_check as made_up                          # noqa: E402
import update_rates                                         # noqa: E402


def measured(distance, every, player="127.0.0.1"):
    """What is found when Beta rests that far from Alpha and Alpha's game is told of both
    ships that often."""
    def place(view, number, t, s):
        return {**s, "at": (distance if number == made_up.BETA else 0.0, 0.0, 0.0)}
    sent = []
    for i in range(int(20 / every)):
        t = made_up.T0 + 5 + i * every
        for number in (made_up.ALPHA, made_up.BETA):
            body = bytes([update_rates.UPDATE]) + struct.pack("<I", number) + bytes(4)
            sent.append((t, "S>C", player, False, body))
    real = update_rates.told
    update_rates.told = lambda run: iter(sent)
    try:
        with tempfile.TemporaryDirectory() as folder:
            made_up.run(folder, place)
            found = update_rates.intervals(folder)
    finally:
        update_rates.told = real
    return {key: round(sum(v) / len(v), 2) for key, v in found.items()}


def from_games():
    """The lines made from a game's packet log: only what passed between it and the server."""
    log = [(2_000_000, ">", "127.0.0.1:22126", "02"), (1_000_000, ">", "255.255.255.255:22101", "05"),
           (3_000_000, "<", "127.0.0.1:22126", "03"), (4_000_000, ">", "127.0.0.1:22126", "04"),
           (2_500_000, "<", "127.0.0.9:1", "06")]
    with tempfile.TemporaryDirectory() as folder:
        with open(os.path.join(folder, "beta.packets.trace"), "w", encoding="ascii") as f:
            f.writelines(f"{t}\t{i}\t{way}\t{at}\t1\t{data}\n"
                         for i, (t, way, at, data) in enumerate(log))
        return update_rates.from_games(folder)


def rejoined():
    """A later life's captures are read, each as a connection of its own."""
    with tempfile.TemporaryDirectory() as folder:
        for name, port in (("alpha", 1), ("alpha2", 2)):
            with open(os.path.join(folder, f"{name}.packets.trace"), "w", encoding="ascii") as f:
                f.write(f"{port}000000\t0\t>\t127.0.0.1:22126\t1\t0{port}\n")
        return update_rates.from_games(folder)


def accelerated():
    with tempfile.TemporaryDirectory() as folder:
        with open(os.path.join(folder, "run.json"), "w", encoding="utf-8") as f:
            json.dump({"speed": 4}, f)
        try:
            update_rates.told(folder)
        except ValueError:
            return "refused"
        return "read"


def by_step():
    """Updates are counted in the step they came in, after it has settled, and only those
    the viewer got about the other's ship."""
    def sent(t, number, player="127.0.0.1"):
        body = bytes([update_rates.UPDATE]) + struct.pack("<I", number) + bytes(4)
        return (made_up.T0 + t, "S>C", player, False, body)
    messages = [sent(1.0, made_up.BETA), sent(2.0, made_up.BETA), sent(2.5, made_up.BETA),
                sent(3.0, made_up.BETA), sent(3.0, made_up.ALPHA),
                sent(3.2, made_up.BETA, "127.0.0.2"), sent(12.0, made_up.BETA)]
    # the action was answered long after it was ordered
    steps = [{"what": "near", "began": made_up.T0 - 4, "watched": made_up.T0,
              "ended": made_up.T0 + 10},
             {"what": "far", "began": made_up.T0 + 10, "ended": made_up.T0 + 20}]
    real = update_rates.told
    update_rates.told = lambda run: iter(messages)
    try:
        with tempfile.TemporaryDirectory() as folder:
            made_up.run(folder)
            with open(os.path.join(folder, "steps.json"), "w", encoding="utf-8") as f:
                json.dump(steps, f)
            return update_rates.by_step(folder)
    finally:
        update_rates.told = real


def respawned():
    """A wreck and the ship after it are two: their updates make no gap between them."""
    def sent(t, number):
        body = bytes([update_rates.UPDATE]) + struct.pack("<I", number) + bytes(4)
        return (made_up.T0 + t, "S>C", "127.0.0.1", False, body)
    second = made_up.BETA + 1
    messages = sorted([sent(2.0 + i, made_up.BETA) for i in range(3)]
                      + [sent(2.1 + i, second) for i in range(3)])
    real = update_rates.told, update_rates.world_check.views_of
    view = type("View", (), {"player": "Beta", "ships": {(made_up.BETA, "Beta"): [],
                                                         (second, "Beta"): []}})
    update_rates.told = lambda run: iter(messages)
    update_rates.world_check.views_of = lambda run: {"beta": view}
    try:
        with tempfile.TemporaryDirectory() as folder:
            with open(os.path.join(folder, "steps.json"), "w", encoding="utf-8") as f:
                json.dump([{"what": "x", "began": made_up.T0, "ended": made_up.T0 + 10}], f)
            (what, count, median), = update_rates.by_step(folder)
            return what, count, round(median, 3)
    finally:
        update_rates.told, update_rates.world_check.views_of = real


def main():
    cases = [(f"at {d} units", measured(d, every), {("own", 0): every, ("other", b): every})
             for d, every, b in ((100, 0.1, 0), (200, 0.2, 1), (300, 0.5, 2), (500, 1.0, 3))]
    cases.append(("another ship in the player's own place is still another's",
                  measured(0, 0.2), {("own", 0): 0.2, ("other", 0): 0.2}))
    cases.append(("on an edge it is not filed", measured(171, 0.2), {("own", 0): 0.2}))
    cases.append(("a player of whom nothing is known", measured(200, 0.2, "10.0.0.9"), {}))
    cases.append(("a game's own packet log stands in for the tap", from_games(),
                  ["2.000000\tC>S\t127.0.0.2:1\t02", "3.000000\tS>C\t127.0.0.2:1\t03",
                   "4.000000\tC>S\t127.0.0.2:1\t04"]))
    cases.append(("step by step, from when the action was answered", by_step(),
                  [("near", 3, 0.5), ("far", 1, None)]))
    cases.append(("a later life's captures too", rejoined(),
                  ["1.000000\tC>S\t127.0.0.1:1\t01", "2.000000\tC>S\t127.0.0.1:2\t02"]))
    cases.append(("packet logs of an accelerated run are not read", accelerated(), "refused"))
    cases.append(("two ships of one name", respawned(), ("x", 6, 1.0)))
    good = 0
    for name, got, want in cases:
        good += got == want
        print("ok  " if got == want else f"FAIL ({got} instead of {want})", name)
    print(f"{good}/{len(cases)} passed")
    return 0 if good == len(cases) else 1


if __name__ == "__main__":
    sys.exit(main())
