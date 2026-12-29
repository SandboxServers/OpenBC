#!/usr/bin/env python3
"""The original's server with original clients only, fighting each other for hours.

    python tools/stock_fight.py --bin PROGRAMS --labs A,B:client2,C --port P --out FOLDER
                                [--hours H] [--seed N] [--bare]

No bot takes part, so what ends this server is not of our bots' making. Each of --labs
is a lab copy (LAB, or LAB:FOLDER for another client in it); the first also holds the
server. The clients are told now and then whom to go for, how, and in which ship to
come back, as long_run.py tells its second client. Ends when the server does, after
--hours, or when FOLDER/stop is there. FOLDER/summary.json says how it stands, once a
minute and at the end; a game's own crash report is kept beside it.
"""
import argparse
import json
import os
import random
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import long_run                                                             # noqa: E402


FROZEN = 30     # seconds without a frame: the server's game stands still
TICKS = 90      # and of our server, which logs its ticks every 60


def ours(a, path):
    """Our server, as the long run starts it."""
    with open(path("server.out"), "w", encoding="utf-8") as out:
        return subprocess.Popen(
            [os.path.join(a.bin, "openbc-server.exe"), "-p", str(a.port), "--no-master",
             "--bind", "127.0.0.1", "--max", str(long_run.SEATS + 1),
             "--data", os.path.join(a.bin, "data", "vanilla-1.1"),
             "--manifest", os.path.join(long_run.ROOT, "manifests", "vanilla-1.1.json"),
             "--log-file", path("server.log"), "--track", path("server.tsv"), "--tick-report"],
            cwd=long_run.ROOT, stdout=out, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL)


def shut_in(route="/proc/net/route", route6="/proc/net/ipv6_route"):
    """Nothing but loopback leads anywhere, as in a network namespace of its own. Where
    that cannot be read, the answer is no."""
    try:
        with open(route, encoding="ascii") as f:
            four = [line.split()[0] for line in f.readlines()[1:] if line.strip()]
        with open(route6, encoding="ascii") as f:
            six = [line.split()[-1] for line in f if line.strip()]
    except (OSError, UnicodeError):
        return False
    return all(name == "lo" for name in four + six)


def stalled(watched, now, moved, limit=FROZEN):
    """A watched server that has written nothing for FROZEN seconds stands still.  Without
    the launcher nobody writes its frames, so there is nothing to watch it by."""
    return watched and now - moved > limit


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--bin", required=True)
    ap.add_argument("--labs", required=True)
    ap.add_argument("--port", type=int, required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--hours", type=float, default=3.0)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--bare", action="store_true", help="see long_run.py")
    ap.add_argument("--apart", type=float, default=0.0,
                    help="seconds between one client's start and the next")
    ap.add_argument("--ours", action="store_true", help="on our server instead")
    ap.add_argument("--menus", action="store_true",
                    help="clients join through the menus, each with its own connect number")
    ap.add_argument("--no-launcher", action="store_true",
                    help="nothing of ours in the server's process; only where nothing gets out "
                         "(unshare -rn, loopback up), and with --bare --port 22101")
    a = ap.parse_args()
    if a.no_launcher and not (a.bare and a.port == 22101 and not a.ours and shut_in()):
        ap.error("--no-launcher needs --bare, --port 22101, the original and no route but "
                 "loopback: its server would otherwise reach for the real master servers")
    labs = []                                   # (lab folder, its client's folder)
    for spec in a.labs.split(","):
        lab, copy = spec, ""
        if ":" in spec[2:]:                     # not the colon of a drive
            lab, _, copy = spec.rpartition(":")
        labs.append((os.path.abspath(lab), copy or "client"))
    if not 1 <= len(labs) <= long_run.SEATS:
        ap.error(f"between 1 and {long_run.SEATS} labs")
    a.bin, a.out = os.path.abspath(a.bin), os.path.abspath(a.out)
    os.makedirs(a.out)

    def path(name):
        return os.path.join(a.out, name)

    a.original, a.watch, a.slots, a.round = labs[0][0], labs[0][0], None, 0
    a.seats = long_run.SEATS
    chance = random.Random(a.seed)
    names = [f"Stock{i + 1}" for i in range(len(labs))]
    clients = [None] * len(labs)
    joins, lost, think = [0] * len(labs), [0] * len(labs), [0.0] * len(labs)
    start = time.time()
    due = [0.0] * len(labs)
    said, why, server = 0.0, "the hours are up", None
    frames, moved = -1, 0.0         # the size of the server's frame log, and when it grew

    def keep(lab, role, name):
        """The game's own crash report, if it wrote one since the start."""
        report = os.path.join(lab, role, "stbc.RPT")
        if os.path.exists(report) and os.path.getmtime(report) >= start:
            shutil.copy(report, path(name))
            return True
        return False

    def tell(ended):
        with open(path("summary.json.new"), "w", encoding="utf-8") as f:
            json.dump({"flown seconds": round(time.time() - start), "ended": ended,
                       "clients": len(labs), "bots": 0, "bare": a.bare,
                       "server": "ours" if a.ours else "original", "apart": a.apart,
                       "menus": a.menus,
                       "launcher": not a.no_launcher,
                       "freeze watched": not a.no_launcher,
                       "joins": sum(joins), "clients lost": sum(lost)}, f)
        os.replace(path("summary.json.new"), path("summary.json"))

    os.environ["OPENBC_GAME_PORT"] = str(a.port)
    long_run.stock_lab.MINIMIZE = True
    try:
        server = ours(a, path) if a.ours else long_run.Original(a, path)
        due = [time.time() + a.apart * i for i in range(len(labs))]     # from a server that is up
        while time.time() - start < a.hours * 3600:
            now = time.time()
            if server.poll() is not None:
                why = f"the server ended with {server.returncode}"
                break
            # A game that runs writes its frames a second at a time.  Ours logs its ticks
            # once a minute, ships or none; its track stands still while nobody flies.
            seen = path("server.log" if a.ours else "server.frames")
            size = os.path.getsize(seen) if os.path.exists(seen) else 0
            if size != frames:
                frames, moved = size, now
            elif stalled(not a.no_launcher, now, moved, TICKS if a.ours else FROZEN):
                why = "the server froze"
                break
            if os.path.exists(path("stop")):
                why = "stop is there"
                break
            for i, (lab, copy) in enumerate(labs):
                game = clients[i]
                if game is None:
                    if now >= due[i]:
                        joins[i] += 1
                        clients[i] = long_run.Watcher(
                            a, path, joins[i], lab, names[i], f"127.0.0.{20 + i}",
                            f"{-35 + 10 * i} {90 - 20 * (i % 2)} 0", copy)
                        think[i] = time.time() + 20
                    continue
                if not game.look():
                    lost[i] += 1
                    keep(lab, copy, f"{names[i].lower()}-{joins[i]}.rpt")
                    print(f"{names[i]} lost after {now - start:.0f} s", flush=True)
                    game.leave()
                    clients[i], due[i] = None, now + long_run.RETURN
                elif now >= think[i]:
                    game.command(chance, [n for n in names if n != names[i]])
                    think[i] = now + chance.uniform(*long_run.THINK)
            if not a.ours:
                server.game.poll()
            if now - said >= 60:
                tell("")
                said = now
            time.sleep(0.2)
    finally:
        long_run.close_all([c.leave for c in clients if c]
                           + ([server.kill] if server else []), every=True)
        if server and not a.ours:
            keep(labs[0][0], "dedi", "dedi.rpt")
        tell(why)
    print(why, f"after {time.time() - start:.0f} s", flush=True)
    return 0 if why == "the hours are up" else 1


if __name__ == "__main__":
    sys.exit(main())
