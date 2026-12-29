#!/usr/bin/env python3
"""One fight of bots only: our server and openbc-bot, no game client.

    python tools/bot_fight.py --bin PROGRAMS --out FOLDER --port P --seed N
                              [--count 4] [--ships a,b,c,d] [--seconds 170]

FOLDER gets server.log, bot.log and run.json. The server reads the manifest and the
data of the tree this file is in. Exit code: 0 flown, 1 the bots ended badly, 2 the
server ended before its time.
"""
import argparse
import json
import os
import re
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SHIPS = "galaxy,warbird,sovereign,vorcha"
SETTLE = 2          # seconds the server has before the bots ask to join
SPARE = 60          # seconds past their duration the bots may take to leave


def commands(bins, out, port, seed, count, ships, seconds):
    exe = ".exe" if os.name == "nt" else ""
    server = [os.path.join(bins, "openbc-server" + exe), "--no-master", "--bind", "127.0.0.1",
              "-p", str(port), "-v", "--log-file", os.path.join(out, "server.log"),
              "--manifest", "manifests/vanilla-1.1.json"]
    bots = [os.path.join(bins, "openbc-bot" + exe), "--join", f"127.0.0.1:{port}",
            "--count", str(count), "--mind", str(seed), "--ship", ships,
            "--duration", str(seconds), "-v"]
    return server, bots


SEATS = 8


def flew(log, count):
    """How many of count bots came into the game and were still there at the end, by
    bot.log: openbc-bot itself ends well while any one of them is left."""
    said = re.findall(r"\[bot\] (Bot\d*): (in game|closed)", log)
    closed = {name for name, state in said if state == "closed"}
    return min(count, len({name for name, state in said if state == "in game"} - closed))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--bin", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--port", type=int, required=True)
    ap.add_argument("--seed", type=int, required=True)
    ap.add_argument("--count", type=int, default=4)
    ap.add_argument("--ships", default=SHIPS)
    ap.add_argument("--seconds", type=int, default=170)
    a = ap.parse_args(argv)
    if not 1 <= a.count <= SEATS:
        ap.error(f"--count takes 1 to {SEATS}: a server has no more seats")
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    server_argv, bot_argv = commands(os.path.abspath(a.bin), out, a.port, a.seed, a.count,
                                     a.ships, a.seconds)
    about = {"scene": "bots", "server": "ours", "seed": a.seed, "count": a.count,
             "ships": a.ships, "seconds": a.seconds}
    with open(os.path.join(out, "server.console.log"), "wb") as said:
        server = subprocess.Popen(server_argv, cwd=ROOT, stdout=said, stderr=subprocess.STDOUT,
                                  stdin=subprocess.DEVNULL)
        try:
            time.sleep(SETTLE)
            with open(os.path.join(out, "bot.log"), "wb") as log:
                try:
                    about["bot rc"] = subprocess.run(
                        bot_argv, cwd=ROOT, stdout=log, stderr=subprocess.STDOUT,
                        stdin=subprocess.DEVNULL, timeout=a.seconds + SPARE,
                        check=False).returncode
                except subprocess.TimeoutExpired:
                    about["bot rc"] = None
            about["server ended early"] = server.poll()
        finally:
            server.kill()
            server.wait()
    with open(os.path.join(out, "bot.log"), encoding="utf-8", errors="replace") as f:
        about["bots flew"] = flew(f.read(), a.count)
    with open(os.path.join(out, "run.json"), "w", encoding="utf-8") as f:
        json.dump(about, f)
    print(about, flush=True)
    if about["server ended early"] is not None:
        return 2
    return 0 if about["bot rc"] == 0 and about["bots flew"] == a.count else 1


if __name__ == "__main__":
    sys.exit(main())
