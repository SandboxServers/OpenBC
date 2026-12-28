"""tools/update_rates.py files each update under how far off its ship was.
python tests/test_update_rates.py"""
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
    real = update_rates.wire_view.messages
    update_rates.wire_view.messages = lambda path: iter(sent)
    try:
        with tempfile.TemporaryDirectory() as folder:
            made_up.run(folder, place)
            found = update_rates.intervals(folder)
    finally:
        update_rates.wire_view.messages = real
    return {key: round(sum(v) / len(v), 2) for key, v in found.items()}


def main():
    cases = [(f"at {d} units", measured(d, every), {("own", 0): every, ("other", b): every})
             for d, every, b in ((100, 0.1, 0), (200, 0.2, 1), (300, 0.5, 2), (500, 1.0, 3))]
    cases.append(("another ship in the player's own place is still another's",
                  measured(0, 0.2), {("own", 0): 0.2, ("other", 0): 0.2}))
    cases.append(("on an edge it is not filed", measured(171, 0.2), {("own", 0): 0.2}))
    cases.append(("a player of whom nothing is known", measured(200, 0.2, "10.0.0.9"), {}))
    good = 0
    for name, got, want in cases:
        good += got == want
        print("ok  " if got == want else f"FAIL ({got} instead of {want})", name)
    print(f"{good}/{len(cases)} passed")
    return 0 if good == len(cases) else 1


if __name__ == "__main__":
    sys.exit(main())
