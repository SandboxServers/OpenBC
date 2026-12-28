#!/usr/bin/env python3
"""A player who joins while the results are shown, on either server (JOIN-09).

    python tools/stock_wait.py LAB --third LAB3 --launcher openbc-play.exe --bin build-win \\
        --server ours|stock --scene stays|restart --out DIR [--port PORT]
    python tools/stock_wait.py --compare DIR_STOCK DIR_OURS

One player is in a round of two minutes. When it is over a second one joins. stays: no
new round comes. restart: the host starts one AFTER seconds later, and when the first
newcomer has given up or got in, another joins. steps.json has what they said, with the seconds from its start, and what the server browser was told.
Loopback only.
"""
import argparse
import json
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import stock_lab                                            # noqa: E402
from stock_door import news                                 # noqa: E402
from stock_leave import ROUND_MINUTES, Timed                # noqa: E402
from stock_roster import browser, end                       # noqa: E402
from stock_world import SOVEREIGN, VORCHA                   # noqa: E402

AFTER = 20              # seconds from the newcomer's start to the new round
GIVEN_UP = 60           # more than the 45 s a newcomer waits
STAYS = 100             # how long it is watched when none comes
SLACK = 5.0             # how far apart the two times may be
NEEDED = ("scene", "said", "browser")


class Waiting(Timed):
    def __enter__(self):
        if self.a.server == "ours" and self.a.scene == "restart":
            # Ours counts from the round's end; the newcomer starts 5 s after it.
            self.start_ours("--time-limit", str(ROUND_MINUTES), "--restart-after",
                            str(AFTER + 5))
            return self
        return super().__enter__()


def scene(table, a):
    found = table.found
    found["scene"] = a.scene

    def start(name, own, lab, copy, ship, at):
        return table.start(stock_lab.client(
            lab, table.path(f"{name}.log"), a.launcher, "127.0.0.1", name, copy,
            ship=ship, at=at, do="hold", team=0), own)

    alpha = start("Alpha", "127.0.0.1", a.lab, "client", SOVEREIGN, "0 0 0")
    if not alpha.state("flying", 60):
        raise SystemExit("the first player did not get in")
    if not alpha.state("round over", ROUND_MINUTES * 60 + 30):
        raise SystemExit("the round did not end")
    table.watch(5)
    began = time.time()
    gamma = start("Gamma", "127.0.0.3", a.third, "client", VORCHA, "0 -15 0")
    if a.scene == "restart":
        table.watch(max(0, began + AFTER - time.time()))
        found["browser"] = browser(a.port)
        if a.server == "stock":
            found["host"] = table.dedi.act("restart", 5)
        gamma.wait(lambda f: f[2] == "state" and f[3] == "flying", 60)
        table.watch(max(0, began + GIVEN_UP - time.time()))
        found["browser after"] = browser(a.port)
        gamma.poll()
        found["said"] = news(gamma, began)
        gamma.__exit__()
        table.games.remove(gamma)
        table.watch(GIVEN_UP)           # the original holds an address for a while
        later = time.time()
        again = start("Gamma-again", "127.0.0.4", a.third, "client", VORCHA, "0 -15 0")
        again.wait(lambda f: f[2] == "state" and f[3] == "flying", GIVEN_UP)
        again.poll()
        found["after the restart"] = news(again, later)
    else:
        table.watch(AFTER)
        found["browser"] = browser(a.port)
        table.watch(STAYS - AFTER)
        found["browser after"] = browser(a.port)
    if a.scene == "stays":
        gamma.poll()
        found["said"] = news(gamma, began)
    end(table)


def outcome(said):
    return [[e[1], e[2]] for e in said]


def names(answer):
    return sorted(v for k, v in (answer or {}).items() if k.startswith("player_"))


def differences(stock, ours):
    lines = [f"{who}: no {what}" for who, run in (("original", stock), ("ours", ours))
             for what in NEEDED if not run.get(what)]
    if stock.get("scene") != ours.get("scene"):
        lines.append("not the same scene")
    whats = ["said"]
    if "restart" in (stock.get("scene"), ours.get("scene")):
        whats.append("after the restart")
        lines += [f"{who}: no {whats[1]}" for who, run in (("original", stock), ("ours", ours))
                  if not run.get(whats[1])]
    for what in whats:
        a, b = stock.get(what, []), ours.get(what, [])
        if outcome(a) != outcome(b):
            lines.append(f"{what}\n  original {a}\n  ours     {b}")
            continue
        late = [(x[2], x[0], y[0]) for x, y in zip(a, b) if abs(x[0] - y[0]) > SLACK]
        # How long a game takes to start is the PC's matter; the wait is the server's.
        if what == "said" and late:
            lines.append(f"times (what, original, ours): {late}")
    for what in ("browser", "browser after"):
        x, y = names(stock.get(what)), names(ours.get(what))
        if x != y:
            lines.append(f"{what}\n  original {x}\n  ours     {y}")
    return lines


def read_run(folder):
    with open(os.path.join(folder, "steps.json"), encoding="utf-8") as f:
        return json.load(f)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("lab", nargs="?")
    ap.add_argument("--third")
    ap.add_argument("--launcher")
    ap.add_argument("--bin", default="build-win")
    ap.add_argument("--server", choices=("ours", "stock"))
    ap.add_argument("--scene", choices=("stays", "restart"))
    ap.add_argument("--port", type=int, default=22101)
    ap.add_argument("--lane", type=int, default=0)
    ap.add_argument("--out")
    ap.add_argument("--compare", nargs=2, metavar=("DIR_STOCK", "DIR_OURS"))
    a = ap.parse_args()
    if a.compare:
        lines = differences(*map(read_run, a.compare))
        print("\n".join(lines) if lines else "the same")
        return 1 if lines else 0
    if not all((a.lab, a.third, a.launcher, a.server, a.scene, a.out)):
        ap.error("a run needs LAB, --third, --launcher, --server, --scene and --out")
    with Waiting(a, 3) as table:
        os.environ["OPENBC_GAME_PORT"] = str(a.port)
        scene(table, a)


if __name__ == "__main__":
    sys.exit(main())
