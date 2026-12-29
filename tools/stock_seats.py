#!/usr/bin/env python3
"""The race for the last seat, on either server.

    python tools/stock_seats.py LAB --third LAB3 --launcher openbc-play.exe --bin build-win \\
        --server ours|stock --scene race|halfway|twice|middle --out DIR [--port PORT]

A server of two seats with one player in it. race: two more clients start at once.
halfway: a second one starts, and its program is ended as soon as the server has answered
its connect; another comes --after seconds (5) after that, and once more 60 s after it. twice: every packet through the relay arrives twice; the second player quits and
another takes the seat. middle: three seats are filled, a fourth tries, the second
leaves, the fourth takes the seat and the second is turned away. steps.json has
what each client said, and what the server browser was told. LAB3 is another lab, for
the third client's copy. Loopback only.
"""
import argparse
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import read_trace                                           # noqa: E402
import slow_link                                            # noqa: E402
import stock_lab                                            # noqa: E402
from stock_door import news                                 # noqa: E402
from stock_roster import browser, end                       # noqa: E402
from stock_world import SOVEREIGN, VORCHA, Table            # noqa: E402
from wire_view import decrypt                               # noqa: E402


def answered(lines, host):
    """Whether the server has answered the connect of the client at this address."""
    for line in lines:
        fields = line.rstrip("\n").split("\t")
        if len(fields) != 4 or fields[1] != "S>C" or fields[2].rsplit(":", 1)[0] != host:
            continue
        data = bytes.fromhex(fields[3])
        if data and data[0] != 0x5C and any(p[0] == 3 for p in read_trace.parts(decrypt(data))):
            return True
    return False


def scene(table, a):
    found = table.found

    def start(name, own, lab, copy, ship, at):
        return table.start(stock_lab.client(
            lab, table.path(f"{name}.log"), a.launcher, "127.0.0.1", name, copy,
            ship=ship, at=at, do="hold", team=0), own)

    def settle(what, game, began):
        game.wait(lambda f: f[2] == "state" and f[3] in ("no game", "flying"), 45)
        table.watch(20)                 # a refused one takes up to 15 s to go
        game.poll()
        found[what] = news(game, began)

    def gone(game):
        game.__exit__()
        table.games.remove(game)

    if not start("Alpha", "127.0.0.1", a.lab, "client", VORCHA, "0 0 0").state("flying", 60):
        raise SystemExit("the first player did not get in")
    table.watch(5)
    def tries(what, name, own, lab, copy, at):
        """Whether one who comes now gets a seat; the program stays if it does."""
        began = time.time()
        game = start(name, own, lab, copy, VORCHA, at)
        settle(what, game, began)
        found[f"browser, {what}"] = browser(a.port)
        return game

    if a.scene == "middle":         # three seats: the middle one is left and taken
        beta = tries("the second", "Beta", "127.0.0.2", a.lab, "client2", "0 15 0")
        tries("the third", "Gamma", "127.0.0.3", a.third, "client", "0 -15 0")
        gone(tries("a fourth", "Delta", "127.0.0.4", a.third, "client2", "0 30 0"))
        table.watch(20)
        beta.act("quit", 3)
        table.watch(20)             # the original holds a place for a while
        gone(beta)
        found["browser after Beta quit"] = browser(a.port)
        tries("into the middle seat", "Delta", "127.0.0.4", a.third, "client2", "0 30 0")
        tries("one too many", "Beta", "127.0.0.2", a.lab, "client2", "0 15 0")
    elif a.scene == "twice":          # every packet arrives twice, the connect too
        began = time.time()
        beta = start("Beta", "127.0.0.2", a.lab, "client2", SOVEREIGN, "0 15 0")
        settle("Beta", beta, began)
        table.watch(5)
        found["browser with both"] = browser(a.port)
        beta.act("quit", 3)
        table.watch(10)
        gone(beta)
        found["browser after Beta quit"] = browser(a.port)
        began = time.time()         # no second entry of Beta's may hold the seat
        gamma = start("Gamma", "127.0.0.3", a.third, "client", VORCHA, "0 -15 0")
        settle("Gamma", gamma, began)
        found["browser, Gamma"] = browser(a.port)
    elif a.scene == "race":
        began = time.time()
        beta = start("Beta", "127.0.0.2", a.lab, "client2", SOVEREIGN, "0 15 0")
        gamma = start("Gamma", "127.0.0.3", a.third, "client", VORCHA, "0 -15 0")
        settle("Beta", beta, began)
        gamma.poll()
        found["Gamma"] = news(gamma, began)
        found["browser"] = browser(a.port)
    else:
        beta = start("Beta", "127.0.0.2", a.lab, "client2", SOVEREIGN, "0 15 0")
        deadline = time.time() + 60
        while True:
            with open(table.path("wire.tsv"), encoding="ascii") as f:
                if answered(f, "127.0.0.2"):
                    break
            if time.time() > deadline:
                raise SystemExit("Beta's connect was never answered")
            time.sleep(0.1)
        gone(beta)                  # which also takes what it last reported
        found["Beta had said"] = news(beta, time.time() - 60)
        found["browser after Beta went"] = browser(a.port)
        table.watch(a.after)
        for what in (f"Gamma {a.after:g} s later", "Gamma a minute later"):
            began = time.time()
            gamma = start("Gamma", "127.0.0.3", a.third, "client", VORCHA, "0 -15 0")
            settle(what, gamma, began)
            found[f"browser, {what}"] = browser(a.port)
            gone(gamma)
            table.watch(60)
    end(table)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("lab")
    ap.add_argument("--third", required=True)
    ap.add_argument("--launcher", required=True)
    ap.add_argument("--bin", default="build-win")
    ap.add_argument("--server", choices=("ours", "stock"), required=True)
    ap.add_argument("--scene", choices=("race", "halfway", "twice", "middle"), required=True)
    ap.add_argument("--port", type=int, default=22101)
    ap.add_argument("--after", type=float, default=5,
                    help="halfway: seconds until the next one tries, to find when "
                         "the seat comes free")
    ap.add_argument("--lane", type=int, default=0)
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    with Table(a, 3, seats=3 if a.scene == "middle" else 2) as table:
        with slow_link.Link(a.port + 500, a.port, 0, 0, record=table.path("wire.tsv"),
                            dup=1.0 if a.scene == "twice" else 0.0):
            os.environ["OPENBC_GAME_PORT"] = str(a.port + 500)
            scene(table, a)


if __name__ == "__main__":
    main()
