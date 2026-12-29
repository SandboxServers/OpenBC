#!/usr/bin/env python3
"""How long a server makes a player wait who left and comes back from the same address.

    python tools/stock_again.py LAB --launcher openbc-play.exe --bin build-win \\
        --server ours|stock --record DIR --after 3 --out DIR [--port PORT] [--key same]
        [--end kill]

A replayed client (openbc-replay saying what an original client said, --record as for
stock_ready.py) joins and leaves as a game does, with its goodbye. Another program
connects from the same address so many seconds later. steps.json says when that one
first heard from the server and what became of it. A wait is only a wait if the first
client had been let in: without that the run fails.

A connect carries a number, the key, by which the original tells a connection from the
last one. A game joining through the menus says a new one each time, and so does each
client here. --key same has both say 38, as the lab's games started with -Client do. --end kill ends the first one without a goodbye, as a crash does; --after
then counts from the kill.
"""

import argparse
import os
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import stock_ready                                          # noqa: E402
from stock_roster import browser                            # noqa: E402
from stock_world import Table                               # noqa: E402


def first_heard(path):
    """The seconds into its script at which a client first heard the server, or None."""
    try:
        with open(path, encoding="ascii") as f:
            for line in f:
                part = line.split("\t")
                if len(part) == 5 and part[1] == "S>C":
                    return float(part[0])
    except OSError:
        pass
    return None


def let_in(path):
    """Whether this client got as far as the mission's settings (0x35): the host sends
    them only to who is in the game."""
    try:
        with open(path, encoding="ascii") as f:
            return any(part[1] == "S>C" and part[4].startswith("35")
                       for part in (line.split("\t") for line in f) if len(part) == 5)
    except OSError:
        return False


def scene(table, a):
    with open(table.path("said.tsv"), "w", encoding="ascii", newline="\n") as f:
        lines = stock_ready.said(a.record)[0]
        f.write("".join(f"0.000\tC>S\t0\tr\t{m}\n" for m in lines)
                + f"2.000\tC>S\t0\tr\t{stock_ready.READY}\n")

    def words(out):
        return ([os.path.abspath(os.path.join(a.bin, "openbc-replay.exe")),
                 "--join", f"127.0.0.1:{a.port}", "--in", table.path("said.tsv"),
                 "--out", table.path(out), "--from", "127.0.0.2", "--ready", "file"]
                + (["--key", "38"] if a.key == "same" else []))
    env = dict(os.environ, __COMPAT_LAYER="RunAsInvoker")

    def client(out):
        return subprocess.run(words(out), env=env, capture_output=True, text=True,
                              timeout=90)

    if a.end == "kill":
        first = subprocess.Popen(words("first.tsv") + ["--seconds", "60"], env=env,
                                 stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            time.sleep(4)
            # What it has heard is not written out yet: the server list says who is in.
            inside = browser(a.port).get("numplayers") == "1" and first.poll() is None
        finally:
            first.kill()
            first.wait()
        left = time.time()
        if not inside:
            raise SystemExit("the first client did not get in")
    else:
        first = client("first.tsv")
        left = time.time()
        if first.returncode or not let_in(table.path("first.tsv")):
            raise SystemExit(f"the first client did not get in: {first.stderr[-300:]}")
    time.sleep(a.after)
    began = time.time() - left
    again = client("again.tsv")
    heard = first_heard(table.path("again.tsv"))
    table.found.update({
        "asked after the leaving (s)": round(began, 1),
        "heard after the leaving (s)": None if heard is None else round(began + heard, 1),
        "became of it": again.stderr.strip()[-200:] or
                        ("let in" if let_in(table.path("again.tsv")) else "not let in"),
    })


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("lab")
    ap.add_argument("--launcher", required=True)
    ap.add_argument("--bin", default="build-win")
    ap.add_argument("--server", choices=("ours", "stock"), required=True)
    ap.add_argument("--record", required=True)
    ap.add_argument("--after", type=float, required=True, help="seconds from leaving")
    ap.add_argument("--key", choices=("own", "same"), default="own")
    ap.add_argument("--end", choices=("leave", "kill"), default="leave")
    ap.add_argument("--out", required=True)
    ap.add_argument("--port", type=int, default=22101)
    ap.add_argument("--lane", type=int, default=0)
    a = ap.parse_args()
    with Table(a, 3) as table:
        os.environ["OPENBC_GAME_PORT"] = str(a.port)
        scene(table, a)


if __name__ == "__main__":
    sys.exit(main())
