#!/usr/bin/env python3
"""What those who stay are told when somebody leaves at a stage of the game.

    python tools/stock_leave.py LAB --third LAB3 --launcher openbc-play.exe --bin build-win \\
        --server ours|stock --stage selection|dying|check --how quit|kill --out DIR
    python tools/stock_leave.py --compare STOCK_DIR OURS_DIR

Two clients fly, a third comes and leaves: with no ship chosen yet (selection), with its
ship blowing up (dying), or while the server checks its files (check, only by kill); by
the menu (quit) or by its program being ended (kill). steps.json has, for each of the
two, the players' messages (4 boot, 5 gone) and the reliable game messages it was sent
from then on, the browser's answers, and then whether the third can come again and its
player number. --compare holds two runs against each other without the times. LAB3 is
another lab, for the third client's copy. Loopback only.
"""
import argparse
import collections
import json
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import slow_link                                            # noqa: E402
import stock_lab                                            # noqa: E402
import wire_view                                            # noqa: E402
from stock_roster import about_players, browser, end        # noqa: E402
from stock_world import SOVEREIGN, VORCHA, Table            # noqa: E402

STAYING = ("127.0.0.1", "127.0.0.2")
LEAVER = "127.0.0.3"
CHECKSUM_REQUEST = 0x20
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


def differences(stock, ours):
    """Lines that say what differs between two runs of one scene, or what one lacks."""
    lines = []
    for side, run in (("original", stock), ("ours", ours)):
        lines += [f"{side}: no {key}" for key in NEEDED if run.get(key) in (None, "", [])]
        lines += [f"{side}: nothing about what {host} was told" for host in STAYING
                  if host not in (run.get("told") or {})]
    for key in sorted(set(stock) | set(ours)):
        if key != "left at" and stock.get(key) != ours.get(key):
            lines.append(f"{key}\n  original {stock.get(key)}\n  ours     {ours.get(key)}")
    return lines


def scene(table, a):
    found = table.found

    def client(name, own, lab, copy, ship, at):
        return table.start(stock_lab.client(
            lab, table.path(f"{name}.log"), a.launcher, "127.0.0.1", name, copy,
            ship=ship, at=at, do="hold", team=0), own)

    def flying(game, what):
        if not game.state("flying", 60):
            raise SystemExit(f"{what} did not get in")

    flying(client("Alpha", "127.0.0.1", a.lab, "client", VORCHA, "0 0 0"), "Alpha")
    flying(client("Beta", "127.0.0.2", a.lab, "client2", SOVEREIGN, "0 30 0"), "Beta")
    table.watch(5)
    gamma = client("Gamma", LEAVER, a.third, "client",
                   0 if a.stage == "selection" else VORCHA, "0 -30 0")
    if a.stage == "check":
        deadline = time.time() + 60
        while not any(way == "S>C" and player.split(":")[0] == LEAVER and payload[:1] ==
                      bytes([CHECKSUM_REQUEST]) for _, way, player, _, payload in
                      wire_view.messages(table.path("wire.tsv"))):
            if time.time() > deadline:
                raise SystemExit("no file check was asked of the third")
            time.sleep(0.1)
    elif a.stage == "selection":
        if not gamma.state("choosing", 60):
            raise SystemExit("the third did not get to ship selection")
        table.watch(5)
    else:
        flying(gamma, "the third")
        table.watch(5)
        gamma.act("selfdestruct", 3)
        if not gamma.state("dead", 20):
            raise SystemExit("the third's ship did not blow up")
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
    found["told"] = told_after(table.path("wire-left.tsv"), found["left at"])

    again = client("Again", LEAVER, a.third, "client", VORCHA, "0 -30 0")
    found["comes again"] = bool(again.state("flying", 60))
    table.watch(5)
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
    ap.add_argument("--stage", choices=("selection", "dying", "check"))
    ap.add_argument("--how", choices=("quit", "kill"), default="quit")
    ap.add_argument("--port", type=int, default=22101)
    ap.add_argument("--lane", type=int, default=0)
    ap.add_argument("--out")
    ap.add_argument("--compare", nargs=2, metavar=("STOCK", "OURS"))
    a = ap.parse_args()
    if a.compare:
        runs = []
        for folder in a.compare:
            with open(os.path.join(folder, "steps.json"), encoding="utf-8") as f:
                runs.append(json.load(f))
        lines = differences(*runs)
        print("\n".join(lines) or "the same")
        return 1 if lines else 0
    if not (a.lab and a.third and a.launcher and a.server and a.stage and a.out):
        ap.error("LAB, --third, --launcher, --server, --stage and --out are needed")
    if a.stage == "check" and a.how == "quit":
        ap.error("there is no menu to quit from while the files are checked")
    with Table(a, 3) as table:
        with slow_link.Link(a.port + 500, a.port, 0, 0, record=table.path("wire.tsv")):
            os.environ["OPENBC_GAME_PORT"] = str(a.port + 500)
            scene(table, a)
    return 0


if __name__ == "__main__":
    sys.exit(main())
