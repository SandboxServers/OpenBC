#!/usr/bin/env python3
"""A captain who leaves and is back while the old ship still burns, a stock client looking on.

    python tools/wreck_rejoin.py --bin PROGRAMS --out FOLDER --watch LAB [--original LAB]
                                 [--tries 30] [--stay 8] [--away 1 8] [--seed 1]
                                 [--port 22608] [--slots FOLDER]

The server has two seats, so the one left is the only one to come back to.
A player's ship is lost when the player leaves, and burns for 5 to 15 seconds on the
others' screens. Who comes back to the same seat in that time gets a ship with the same
number. The watcher and the captain are those of long_run.py; OPENBC_CLEAR_WRECK in the
environment is passed on to our server.

FOLDER gets tries.tsv: a line a try with the seconds away and whether the watcher's game
ended, its crash reports (watcherN.rpt), the logs and the captain's recordings.
Windows only.
"""
import argparse
import os
import random
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import stock_lab                                          # noqa: E402
from long_run import Original, Watcher                    # noqa: E402
from soak import ROOT                                     # noqa: E402
from stock_controls import close_all                      # noqa: E402

AFTER = 20      # seconds a try is watched after the captain is back


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--bin", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--watch", required=True, metavar="LAB")
    ap.add_argument("--original", metavar="LAB")
    ap.add_argument("--slots", metavar="FOLDER")
    ap.add_argument("--tries", type=int, default=30)
    ap.add_argument("--stay", type=float, default=8.0)
    ap.add_argument("--away", type=float, nargs=2, default=(1.0, 8.0),
                    metavar=("LEAST", "MOST"))
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--port", type=int, default=22608)
    a = ap.parse_args()
    a.out = os.path.abspath(a.out)
    a.round = 60                    # minutes: no round ends between two tries
    a.seats = 2                     # the watcher and the captain
    os.makedirs(a.out)
    path = lambda name: os.path.join(a.out, name)
    root = os.path.abspath(a.bin)
    if not os.path.isdir(os.path.join(root, "manifests")):
        root = ROOT
    data = os.path.join(root, "data", "vanilla-1.1")
    chance = random.Random(a.seed)

    def program(name, out, *options):
        with open(path(out), "w", encoding="utf-8") as f:
            return subprocess.Popen(
                [os.path.abspath(os.path.join(a.bin, name + ".exe")), *options],
                cwd=root, stdout=f, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL)

    server, watcher, captain, watchers = None, None, None, 1

    def watch(seconds):
        """Let so long go by; False once the watcher's game has ended."""
        end = time.time() + seconds
        alive = True
        while time.time() < end:
            if a.original:
                server.game.poll()
                server.poll()
            alive = watcher.look() and alive
            time.sleep(0.2)
        return alive

    def join(number, seconds):
        tag = f"captain-{number:04d}"
        return program(
            "openbc-bot", tag + ".out", "--join", f"127.0.0.1:{a.port}", "--data", data,
            "--answers", os.path.join(root, "manifests", "vanilla-1.1-answers.txt"),
            "--name", "Cap1", "--from", "127.0.0.2",
            "--mind", str(a.seed * 1000 + number), "--deck", "--pos", "0,60,0",
            "--track", path(tag + ".tsv"), "--capture", path(tag + ".cap"),
            "--duration", str(seconds))

    with open(path("tries.tsv"), "w", encoding="utf-8") as f:
        f.write("try\tleft\tback\tseconds away\twatcher ended\tafter leaving\n")
    lost = 0
    try:
        if a.original:
            os.environ["OPENBC_GAME_PORT"] = str(a.port)
            os.environ["OPENBC_NO_DRAW"] = "64"
            stock_lab.MINIMIZE = True
            server = Original(a, path)
        else:
            server = program(
                "openbc-server", "server.out", "-p", str(a.port), "--no-master",
                "--bind", "127.0.0.1", "--max", str(a.seats + 1), "--data", data, "--manifest",
                os.path.join(root, "manifests", "vanilla-1.1.json"),
                "--log-file", path("server.log"), "--track", path("server.tsv"))
        for number in range(1, a.tries + 1):
            if watcher is None:
                watcher = Watcher(a, path, watchers)
                if a.original:
                    server.watcher = watcher
                watch(30)
            captain = join(number * 2 - 1, int(a.stay))
            watch(a.stay + 0.5)
            captain.wait(30)
            left = time.time()
            away = chance.uniform(*a.away)
            alive = watch(away)
            back = time.time()
            captain = join(number * 2, AFTER)
            alive = watch(AFTER + 0.5) and alive
            captain.wait(30)
            ended = ""
            if not alive or not watcher.look():
                lost += 1
                ended = "with no crash report"
                report = os.path.join(a.watch, "client", "stbc.RPT")
                if os.path.exists(report):
                    stamp = os.path.getmtime(report)
                    if stamp > left:
                        ended = f"{stamp - left:.0f} s"
                    shutil.copy(report, path(f"watcher{watchers}.rpt"))
                watcher.leave()
                watcher, watchers = None, watchers + 1
            row = f"{number}\t{left:.1f}\t{back:.1f}\t{back - left:.1f}" \
                  f"\t{'yes' if ended else 'no'}\t{ended}"
            with open(path("tries.tsv"), "a", encoding="utf-8") as f:
                f.write(row + "\n")
            print(row, flush=True)
            watch(16) if watcher else time.sleep(2)     # the last wreck burns out
    finally:
        closers = [watcher.leave] if watcher else []
        if captain and captain.poll() is None:
            closers.append(captain.kill)
        if server:
            closers.append(server.kill)
        stopped = close_all(closers, every=True)
        if stopped:
            raise stopped
    print(f"the watcher's game ended in {lost} of {a.tries} tries")
    return 0


if __name__ == "__main__":
    sys.exit(main())
