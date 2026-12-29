#!/usr/bin/env python3
"""A player whose game files differ, on either server.

    python tools/stock_files.py LAB --third LAB3 --launcher openbc-play.exe --bin build-win \\
        --server ours|stock --change KIND --out DIR [--port PORT]
    python tools/stock_files.py --compare DIR_STOCK DIR_OURS

One player is in the game. The third lab's client gets one change under its scripts
folder and joins; then the change is taken back and it joins once more. steps.json has
what it said, what the server sent it and what the server browser was told. Only that
lab's copy is changed (scripts are copies, not links), never an installed game.
Loopback only.
"""
import argparse
import collections
import contextlib
import json
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import slow_link                                            # noqa: E402
import stock_lab                                            # noqa: E402
import wire_view                                            # noqa: E402
from stock_door import news                                 # noqa: E402
from stock_roster import browser, end                       # noqa: E402
from stock_world import SOVEREIGN, VORCHA, Table            # noqa: E402

# What is done to which file under scripts/. A byte after a compiled module's code is
# never read, so "longer" changes what the file check sees and nothing the game does.
CHANGES = {
    "app": ("longer", "App.pyc"),
    "ship": ("longer", "ships/Akira.pyc"),
    "hardpoint": ("longer", "ships/Hardpoints/akira.pyc"),
    "missing": ("gone", "ships/Hardpoints/akira.pyc"),
    "extra": ("added", "ships/Hardpoints/zz_extra.pyc"),
    "multiplayer": ("longer", "Multiplayer/SpeciesToShip.pyc"),
}
EXTRA_FROM = "ships/Hardpoints/akira.pyc"
THIRD = "127.0.0.3"
ASKS_KEY, REFUSALS = "0x20", (0x22, 0x23)
# What must be there on both sides before two runs can be called the same.
NEEDED = ("change", "changed", "changed said", "changed sent", "browser", "again said",
          "again sent", "browser again")


@contextlib.contextmanager
def changed(scripts, kind):
    """The change in this scripts folder, taken back on the way out. A file is put in
    another's place, never written into: a lab may share a file with another."""
    how, name = CHANGES[kind]
    path = os.path.join(scripts, name)
    before = None
    if how != "added":
        with open(path, "rb") as f:
            before = f.read()
    elif os.path.exists(path):
        raise FileExistsError(path)

    def put(data):
        if os.path.exists(path):
            os.remove(path)
        if data is not None:
            with open(path, "wb") as f:
                f.write(data)

    try:
        if how == "added":
            with open(os.path.join(scripts, EXTRA_FROM), "rb") as f:
                put(f.read())
        else:
            put(before + b"\0" if how == "longer" else None)
        yield path
    finally:
        put(before)


def settled(row):
    """Whether a report says how the join ended. "no game" does not: the pilot says it
    before it has tried, and while it waits."""
    return (row[2] == "state" and row[3] == "flying" or
            row[2] == "told" and row[3].startswith("Disconnected"))


def sent(messages, since):
    """What the server sent the third client from `since` on: how many messages of each
    kind, and the refusals whole."""
    kinds, refused = collections.Counter(), []
    for at, way, host, reliable, data in messages:
        if way != "S>C" or host != THIRD or not reliable or not data or at < since:
            continue
        kinds[f"0x{data[0]:02X}"] += 1
        if data[0] in REFUSALS:
            refused.append(data.hex())
    return {"kinds": dict(sorted(kinds.items())), "refused": sorted(set(refused))}


def answered(table, a, start, path):
    """The original asks the player before it gives them its file. Press the button, see
    what comes of it, and join once more with what that left on the disk."""
    found = table.found

    def held():                     # None: there is no such file, as for --change missing
        if not os.path.exists(path):
            return None
        with open(path, "rb") as f:
            return f.read()

    offered = held()
    began = time.time()
    gamma = start("Gamma", THIRD, a.third, "client", VORCHA, "0 -15 0")
    found["shown"] = bool(gamma.wait(lambda f: f[2] == "dialog" and f[3] == "shown", 40))
    table.watch(30)                     # unanswered
    found["before the answer"] = news(gamma, began)
    pressed = time.time()
    gamma.order(dialog=a.answer)
    table.watch(40)
    gamma.poll()
    found["dialog"] = [f[3:] for f in gamma.lines if f[2] == "dialog"]
    found["after the answer"] = news(gamma, pressed)
    found["browser"] = browser(a.port)
    found["sent"] = sent(wire_view.messages(table.path("wire.tsv")), began)
    gamma.__exit__()
    table.games.remove(gamma)
    found["file written"] = held() != offered
    table.watch(75)                     # the original holds an address for a while
    later = time.time()
    again = start("Gamma-again", "127.0.0.4", a.third, "client", VORCHA, "0 -15 0")
    found["shown again"] = bool(again.wait(
        lambda f: f[2] == "dialog" and f[3] == "shown" or
        f[2] == "state" and f[3] == "flying", 60)) and any(
        f[2] == "dialog" for f in again.lines)
    table.watch(10)
    again.poll()
    found["again said"] = news(again, later)
    found["browser again"] = browser(a.port)


def scene(table, a):
    found = table.found
    found["change"] = a.change

    def start(name, own, lab, copy, ship, at):
        return table.start(stock_lab.client(
            lab, table.path(f"{name}.log"), a.launcher, "127.0.0.1", name.split("-")[0],
            copy, ship=ship, at=at, do="hold", team=0), own)

    def join(what, log):
        began = time.time()
        gamma = start(log, THIRD, a.third, "client", VORCHA, "0 -15 0")
        gamma.wait(settled, 60)
        table.watch(20)                 # a refused one takes up to 15 s to go
        gamma.poll()
        found[f"{what} said"] = news(gamma, began)
        found["browser" + (" again" if what == "again" else "")] = browser(a.port)
        gamma.__exit__()
        table.games.remove(gamma)
        found[f"{what} sent"] = sent(wire_view.messages(table.path("wire.tsv")), began)

    if not start("Alpha", "127.0.0.1", a.lab, "client", SOVEREIGN, "0 0 0").state("flying", 60):
        raise SystemExit("the first player did not get in")
    table.watch(5)
    with changed(os.path.join(a.third, "client", "scripts"), a.change) as path:
        found["changed"] = os.path.relpath(path, a.third).replace(os.sep, "/")
        if a.answer:
            found["answer"] = a.answer
            answered(table, a, start, path)
            end(table)
            return
        join("changed", "Gamma")
    table.watch(45)                     # the seat of one who was ended comes free
    join("again", "Gamma-again")
    end(table)


def outcome(said):
    """What the client said, without the times: its states and what it was told."""
    return [[e[1], e[2]] for e in said]


def names(answer):
    return sorted(v for k, v in (answer or {}).items() if k.startswith("player_"))


# What a run with an answer to the box has to hold, on both sides.
ANSWERED = ("change", "answer", "shown", "dialog", "before the answer", "after the answer",
            "sent", "file written", "shown again", "again said", "browser",
            "browser again")


def answer_differences(stock, ours):
    lines = [f"{who}: no {what}" for who, run in (("original", stock), ("ours", ours))
             for what in ANSWERED if what not in run]
    for who, run in (("original", stock), ("ours", ours)):
        if not run.get("shown"):
            lines.append(f"{who}: no box was shown")
        # One who came again and ended before anything was told says nothing of either.
        if not run.get("shown again") and not any(
                e[1] == "told" or e[1:] == ["state", "flying"]
                for e in run.get("again said", [])):
            lines.append(f"{who}: nothing came of coming again")
    for what in ("change", "answer", "shown", "dialog", "file written", "shown again",
                 "sent"):
        if stock.get(what) != ours.get(what):
            lines.append(f"{what}\n  original {stock.get(what)}\n  ours     {ours.get(what)}")
    for what in ("before the answer", "after the answer", "again said"):
        a, b = outcome(stock.get(what, [])), outcome(ours.get(what, []))
        if a != b:
            lines.append(f"{what}\n  original {a}\n  ours     {b}")
    for what in ("browser", "browser again"):
        a, b = names(stock.get(what)), names(ours.get(what))
        if a != b:
            lines.append(f"{what}\n  original {a}\n  ours     {b}")
    return lines


def differences(stock, ours):
    if "answer" in stock or "answer" in ours:
        return answer_differences(stock, ours)
    lines = [f"{who}: no {what}" for who, run in (("original", stock), ("ours", ours))
             for what in NEEDED if not run.get(what)]
    for who, run in (("original", stock), ("ours", ours)):
        for what in ("changed sent", "again sent"):
            if ASKS_KEY not in (run.get(what) or {}).get("kinds", {}):
                lines.append(f"{who}: {what}: no file check was asked")
    for what in ("changed said", "again said"):
        a, b = outcome(stock.get(what, [])), outcome(ours.get(what, []))
        if a != b:
            lines.append(f"{what}\n  original {a}\n  ours     {b}")
    for what in ("change", "changed sent", "again sent"):
        if stock.get(what) != ours.get(what):
            lines.append(f"{what}\n  original {stock.get(what)}\n  ours     {ours.get(what)}")
    for what in ("browser", "browser again"):
        a, b = names(stock.get(what)), names(ours.get(what))
        if a != b:
            lines.append(f"{what}\n  original {a}\n  ours     {b}")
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
    ap.add_argument("--change", choices=tuple(CHANGES))
    ap.add_argument("--answer", choices=("OK", "Cancel"),
                    help="press this in the box the original shows before it gives a file")
    ap.add_argument("--port", type=int, default=22101)
    ap.add_argument("--lane", type=int, default=0)
    ap.add_argument("--out")
    ap.add_argument("--compare", nargs=2, metavar=("DIR_STOCK", "DIR_OURS"))
    a = ap.parse_args()
    if a.compare:
        lines = differences(*map(read_run, a.compare))
        print("\n".join(lines) if lines else "the same")
        return 1 if lines else 0
    if not all((a.lab, a.third, a.launcher, a.server, a.change, a.out)):
        ap.error("a run needs LAB, --third, --launcher, --server, --change and --out")
    with Table(a, 3) as table:
        with slow_link.Link(a.port + 500, a.port, 0, 0, record=table.path("wire.tsv")):
            os.environ["OPENBC_GAME_PORT"] = str(a.port + 500)
            scene(table, a)


if __name__ == "__main__":
    sys.exit(main())
