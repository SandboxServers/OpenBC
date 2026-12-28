#!/usr/bin/env python3
"""Hold the join of each player on our server against the original's, from the packets
of two runs made with --tap (JOIN-05, JOIN-18).

  join_wire.py STOCK_RUN OURS_RUN [PLAYER_ADDRESS ...]

Every expected player (both of the lab, unless named) and nobody else has to have a whole
join. For each: the file check (every 0x20, 0x21 and 0x28, byte for byte, in order), then
what the host says up to the new player's mission settings: the game settings (0x00, but
not the game time in them), 0x01 and 0x35, with the player's 0x2A between. Exit code 0 if
all of that is the same, 1 if not, 2 if a join is not there or not whole.
"""
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))

CHECK = ("20", "21", "28")      # requests, answers, all of them in
THEN = ("00", "01", "2a", "35")
ROUNDS = ("00", "01", "02", "03", "ff")     # the numbers of the requests, in order
# What a join is made of: who sends it, and the first bytes, sent reliably every one
WHOLE = ([x for n in ROUNDS for x in (("S>C", "20" + n), ("C>S", "21" + n))]
         + [("S>C", "28")],
         [("S>C", "00"), ("S>C", "01"), ("C>S", "2a"), ("S>C", "35")])
PLAYERS = ("127.0.0.1", "127.0.0.2")        # where the lab's two clients are


def whole(run):
    """Every message a join is made of is there, once and in its order, from the right
    side, reliably, and every answer with its request's number."""
    def fits(message, want):
        way, reliable, data = message.split()
        return way == want[0] and reliable == "r" and data.startswith(want[1])
    return bool(run) and all(len(part) == len(wants) and all(map(fits, part, wants))
                             for part, wants in zip(run, WHOLE))


def join(messages):
    """{player: (file check, what follows)} of a --messages list, in order of sending."""
    players = {}
    for line in messages:
        _, way, who, reliable, data = line.rstrip("\n").split("\t")
        check, then = players.setdefault(who, ([], []))
        kind = data[:2]
        settled = any(m.endswith(":35") for m in then)
        if settled:
            continue
        if kind in CHECK:
            check.append(f"{way} {reliable} {data}")
        elif check and kind in THEN:
            if kind == "00":
                data = data[:2] + "--------" + data[10:]    # the host's game time
            then.append(f"{way} {reliable} {data}" + (":35" if kind == "35" else ""))
    return players


def differences(stock, ours, expected=PLAYERS):
    """What is not the same, and what is not there, as lines. Players by their number."""
    lacking, wrong = [], []
    for name, run in (("the original", stock), ("ours", ours)):
        lacking += [f"player {who}: was not to be there on {name}"
                    for who in sorted(set(run) - set(expected))]
    for who in expected:
        a, b = stock.get(who), ours.get(who)
        for name, run in (("the original", a), ("ours", b)):
            if not whole(run):
                lacking.append(f"player {who}: no whole join on {name}")
        if not a or not b:
            continue
        for part, x, y in (("file check", a[0], b[0]), ("settings", a[1], b[1])):
            if x != y:
                at = next((i for i, (p, q) in enumerate(zip(x, y)) if p != q), min(len(x), len(y)))
                wrong.append(f"player {who}: {part} differs at message {at + 1}: "
                             f"{(x[at:at + 1] or ['nothing'])[0][:60]} | "
                             f"{(y[at:at + 1] or ['nothing'])[0][:60]}")
    return lacking, wrong


def read(run):
    with tempfile.TemporaryDirectory() as folder:
        out = os.path.join(folder, "messages.tsv")
        subprocess.run([sys.executable, "-B", os.path.join(HERE, "wire_view.py"), run,
                        "--messages", out], check=True, stdout=subprocess.DEVNULL)
        with open(out, encoding="ascii") as f:
            return join(f)


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    if len(argv) < 2:
        print(__doc__)
        return 2
    stock, ours = (read(run) for run in argv[:2])
    lacking, wrong = differences(stock, ours, tuple(argv[2:]) or PLAYERS)
    for line in lacking + wrong:
        print(line)
    if lacking or not stock:
        print("NO COMPARISON")
        return 2
    print(f"{'DIFFERENT' if wrong else 'MATCHED'}: the join of {len(stock)} players")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
