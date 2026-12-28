#!/usr/bin/env python3
"""What those who stay are told when somebody leaves at a stage of the game.

    python tools/stock_leave.py LAB --third LAB3 --launcher openbc-play.exe --bin build-win \\
        --server ours|stock --stage selection|dying|check|ready|alive|results \\
        --how quit|kill --out DIR
    python tools/stock_leave.py --compare STOCK_DIR OURS_DIR

Two clients fly, a third comes and leaves: with no ship chosen yet (selection), with its
ship blowing up (dying), while the server checks its files (check) or just as it says it
is in the game (ready, both only by kill), flying (alive) or when the round is over
(results, after two minutes of it); by
the menu (quit) or by its program being ended (kill). steps.json has, for each of the
two, the players' messages (4 boot, 5 gone) and the reliable game messages it was sent
from then on, the browser's answers, and then whether the third can come again and its
player number. For alive and results the third has first been shot at and has blown itself
up, so that there is a score to keep, and every screen's score table is noted: kills and
deaths are compared as they are, points within POINTS of each other. --compare holds two runs against each other without the times. LAB3 is
another lab, for the third client's copy. Loopback only.
"""
import argparse
import collections
import json
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import read_trace                                           # noqa: E402
import slow_link                                            # noqa: E402
import stock_lab                                            # noqa: E402
import wire_view                                            # noqa: E402
from stock_roster import about_players, browser, end        # noqa: E402
from stock_world import SOVEREIGN, VORCHA, Table            # noqa: E402
from wire_view import decrypt                                 # noqa: E402

STAYING = ("127.0.0.1", "127.0.0.2")
LEAVER = "127.0.0.3"
STAYING_NAMES = ("Alpha", "Beta")
CHECKSUM_REQUEST = 0x20
IN_GAME = 0x2A
GOODBYE = 0x05                      # the transport's message of one who leaves
SCORED = ("alive", "results")       # stages that have a score to compare
POINTS = 0.15                       # by how much the damage of 6 s of fire may differ
ROUND_MINUTES = 2
# What a run has to hold: two runs that lack the same thing agree perfectly.
NEEDED = ("told", "browser 5 s after", "browser 75 s after", "comes again", "its number")


def told_after(wire, when):
    """For each who stays: ["4"/"5" about N] and {game opcode: how often} sent after."""
    with open(wire, encoding="ascii") as f:
        players = about_players(f)
    told = {host: {"players": [], "game": collections.Counter()} for host in STAYING}
    for at, host, kind, number, _ in players:
        if host in told and at >= when and kind in (4, 5):
            told[host]["players"].append(f"{kind} about {number}")
    for at, way, player, reliable, payload in wire_view.messages(wire):
        host = player.rsplit(":", 1)[0]
        if host in told and way == "S>C" and reliable and at >= when and payload:
            told[host]["game"][f"0x{payload[0]:02X}"] += 1
    return told


def left_when(wire, marked):
    """From when on to read: the leaver's own goodbye, when there is one. The mark of the
    script is for one whose program was ended: a goodbye has been seen 2 s before it."""
    with open(wire, encoding="ascii") as f:
        for line in f:
            when, way, player, data = line.rstrip("\n").split("\t")
            if way == "C>S" and player.startswith(LEAVER + ":"):
                data = bytes.fromhex(data)
                if data[0] != 0x5C and any(kind == GOODBYE for kind, *_ in
                                           read_trace.parts(decrypt(data))):
                    return float(when)
    return marked


def told_in(folder, marked):
    wire = os.path.join(folder, "wire-left.tsv")
    return told_after(wire, left_when(wire, marked))


def read_run(folder):
    """steps.json, with what was told read anew from the recorded packets."""
    with open(os.path.join(folder, "steps.json"), encoding="utf-8") as f:
        run = json.load(f)
    if "left at" in run:
        run["told"] = told_in(folder, run["left at"])
    return run


def table(line):
    """A "scores" line of the pilot: kills, deaths and points by player number."""
    groups = (line.split(" ") + ["", "", ""])[:3]
    return [{int(k): int(v) for k, v in (x.split(":") for x in g.split(",") if x)}
            for g in groups]


def tables_alike(one, two):
    a, b = table(one), table(two)
    return (a[:2] == b[:2] and set(a[2]) == set(b[2]) and
            all(abs(a[2][k] - b[2][k]) <= POINTS * max(abs(a[2][k]), abs(b[2][k]))
                for k in a[2]))


def differences(stock, ours):
    """Lines that say what differs between two runs of one scene, or what one lacks."""
    lines = []
    for side, run in (("original", stock), ("ours", ours)):
        lines += [f"{side}: no {key}" for key in NEEDED if run.get(key) in (None, "", [])]
        lines += [f"{side}: nothing about what {host} was told" for host in STAYING
                  if host not in (run.get("told") or {})]
        lines += [f"{side}: {host} was not told of the leaving" for host in STAYING
                  if not (run.get("told") or {}).get(host, {}).get("players")]
    stages = {run.get("stage") for run in (stock, ours)}
    scored = stages & set(SCORED)
    # Who comes while the results are shown waits, and is told no scores by either.
    tables = STAYING_NAMES if "results" in stages else (*STAYING_NAMES, "Again")
    for side, run in (("original", stock), ("ours", ours)):
        if scored:
            lines += [f"{side}: no score table of {who}" for who in tables
                      if not any(table((run.get("scores") or {}).get(who) or ""))]
    for who in sorted(set(stock.get("scores") or {}) | set(ours.get("scores") or {})):
        a, b = [(run.get("scores") or {}).get(who, "") for run in (stock, ours)]
        if not tables_alike(a, b):
            lines.append(f"score table of {who}\n  original {a}\n  ours     {b}")
    for key in sorted(set(stock) | set(ours)):
        if key not in ("left at", "scores") and stock.get(key) != ours.get(key):
            lines.append(f"{key}\n  original {stock.get(key)}\n  ours     {ours.get(key)}")
    return lines


class Timed(Table):
    """A server whose round ends after ROUND_MINUTES."""

    def __enter__(self):
        a = self.a
        if a.server == "stock":
            self.dedi = self.start(stock_lab.dedi(a.lab, self.path("server.log"),
                                                  a.launcher, self.system,
                                                  time=ROUND_MINUTES))
            if not self.dedi.state("hosting", 60):
                self.__exit__()
                raise SystemExit("the original server did not start")
        else:
            # Ours starts the next round by itself after 30 s; the original waits for
            # its host, which a dedicated server has none to press.
            self.start_ours("--time-limit", str(ROUND_MINUTES), "--restart-after", "0")
        return self


def scene(table, a):
    found = table.found

    def client(name, own, lab, copy, ship, at):
        return table.start(stock_lab.client(
            lab, table.path(f"{name}.log"), a.launcher, "127.0.0.1", name, copy,
            ship=ship, at=at, do="hold", team=0), own)

    def flying(game, what):
        if not game.state("flying", 60):
            raise SystemExit(f"{what} did not get in")

    found["stage"] = a.stage
    alpha = client("Alpha", "127.0.0.1", a.lab, "client", VORCHA, "0 0 0")
    flying(alpha, "Alpha")
    beta = client("Beta", "127.0.0.2", a.lab, "client2", SOVEREIGN, "0 30 0")
    flying(beta, "Beta")
    table.watch(5)
    gamma = client("Gamma", LEAVER, a.third, "client",
                   0 if a.stage in ("selection", "ready") else VORCHA, "0 -30 0")
    def seen(way, opcode, what):
        deadline = time.time() + 60
        while not any(w == way and player.split(":")[0] == LEAVER and payload[:1] ==
                      bytes([opcode]) for _, w, player, _, payload in
                      wire_view.messages(table.path("wire.tsv"))):
            if time.time() > deadline:
                raise SystemExit(what)
            time.sleep(0.1)

    if a.stage == "check":
        seen("S>C", CHECKSUM_REQUEST, "no file check was asked of the third")
    elif a.stage == "ready":
        seen("C>S", IN_GAME, "the third did not say it is in the game")
    elif a.stage == "selection":
        if not gamma.state("choosing", 60):
            raise SystemExit("the third did not get to ship selection")
        table.watch(5)
    else:
        flying(gamma, "the third")
        table.watch(5)
        if a.stage in SCORED:
            alpha.act("target Gamma", 3)
            alpha.act("fire primary 1", 3)
            table.watch(6)
            alpha.act("fire primary 0", 3)
        reported = len(gamma.lines)
        gamma.act("selfdestruct", 3)
        if not gamma.state("dead", 20):
            raise SystemExit("the third's ship did not blow up")
        if a.stage in SCORED:
            # A new report: that it flew before says nothing about the next ship.
            if not gamma.wait(lambda f: f[2] == "state" and f[3] == "flying"
                              and f in gamma.lines[reported:], 60):
                raise SystemExit("the third got no new ship")
            table.watch(5)
        if a.stage == "results":
            if not alpha.state("round over", ROUND_MINUTES * 60 + 30):
                raise SystemExit("the round did not end")
            table.watch(5)
    found["left at"] = time.time()
    if a.how == "quit":
        gamma.act("quit", 3)
        table.watch(3)
    gamma.__exit__()
    table.games.remove(gamma)
    table.watch(5)
    found["browser 5 s after"] = browser(a.port)
    table.watch(70)                     # a silent one is dropped after some 45 s
    found["browser 75 s after"] = browser(a.port)
    until = time.time()
    with open(table.path("wire.tsv"), encoding="ascii") as f:
        lines = [x for x in f if x.endswith("\n") and float(x.split("\t")[0]) < until]
    with open(table.path("wire-left.tsv"), "w", encoding="ascii") as f:
        f.writelines(lines)
    found["told"] = told_in(a.out, found["left at"])

    again = client("Again", LEAVER, a.third, "client", VORCHA, "0 -30 0")
    if a.stage == "results":
        table.watch(30)
        states = [f[3] for f in again.lines if f[2] == "state"]
        found["comes again"] = states[-1] if states else None
    else:
        found["comes again"] = bool(again.state("flying", 60))
        table.watch(5)
    if a.stage in SCORED:
        found["scores"] = {
            who: next((f[3] for f in reversed(game.lines) if f[2] == "scores"), "")
            for who, game in (("Alpha", alpha), ("Beta", beta), ("Again", again))}
    with open(table.path("wire.tsv"), encoding="ascii") as f:
        numbers = [n for at, host, kind, n, name in about_players(x for x in f
                   if x.endswith("\n")) if kind == 0 and name == "Again"]
    found["its number"] = numbers[0] if numbers else None
    end(table)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("lab", nargs="?")
    ap.add_argument("--third")
    ap.add_argument("--launcher")
    ap.add_argument("--bin", default="build-win")
    ap.add_argument("--server", choices=("ours", "stock"))
    ap.add_argument("--stage", choices=("selection", "dying", "check", "ready", "alive",
                                        "results"))
    ap.add_argument("--how", choices=("quit", "kill"), default="quit")
    ap.add_argument("--port", type=int, default=22101)
    ap.add_argument("--lane", type=int, default=0)
    ap.add_argument("--out")
    ap.add_argument("--compare", nargs=2, metavar=("STOCK", "OURS"))
    a = ap.parse_args()
    if a.compare:
        lines = differences(*map(read_run, a.compare))
        print("\n".join(lines) or "the same")
        return 1 if lines else 0
    if not (a.lab and a.third and a.launcher and a.server and a.stage and a.out):
        ap.error("LAB, --third, --launcher, --server, --stage and --out are needed")
    if a.stage in ("check", "ready") and a.how == "quit":
        ap.error("there is no menu to quit from before the game is there")
    with (Timed if a.stage == "results" else Table)(a, 3) as table:
        with slow_link.Link(a.port + 500, a.port, 0, 0, record=table.path("wire.tsv")):
            os.environ["OPENBC_GAME_PORT"] = str(a.port + 500)
            scene(table, a)
    return 0


if __name__ == "__main__":
    sys.exit(main())
