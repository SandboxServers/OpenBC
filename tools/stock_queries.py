#!/usr/bin/env python3
"""What a server answers to the server browser's questions, on either server.

    python tools/stock_queries.py LAB --launcher openbc-play.exe --bin build-win \\
        --server ours|stock --out DIR [--port PORT] [--system N] [--mission N]
        [--time MIN]
        [--frags N] [--kills] [--empty-only]
    python tools/stock_queries.py --compare STOCK_DIR OURS_DIR

The questions are asked of the empty lobby, with original clients as they come and go
(one client, two of one name, the first one gone, one of a long name), and after all have
left. Meanwhile "status" is asked every half second and each new answer noted. A listener
on the master server's port of this PC notes what the original tells it (ours is run with
--no-master). Everything goes to
queries.json. --compare holds two such files against each other, without the query
numbers. Loopback only.
"""

import argparse
import json
import contextlib
import os
import re
import socket
import subprocess
import sys
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import stock_lab                                            # noqa: E402
from stock_world import SOVEREIGN, VORCHA, ROOT, Table      # noqa: E402

MASTER_PORT = 27900
# Where the questions come from: an address no client has. The original finds a player's
# port by the address alone, so a question from a player's address takes their packets.
ASKER = "127.0.0.9"
QUESTIONS = {
    "basic": "\\basic\\", "info": "\\info\\", "rules": "\\rules\\",
    "players": "\\players\\", "status": "\\status\\", "status unclosed": "\\status",
    "rules then basic": "\\rules\\\\basic\\", "secure": "\\secure\\ABCDEF",
    "basic and secure": "\\basic\\\\secure\\ABCDEF",
    "status and secure": "\\status\\\\secure\\ABCDEF",
    "echo and basic": "\\echo\\hello there\\basic\\", "echo": "\\echo\\hello",
    "packets": "\\packets\\", "unknown": "\\nonsense\\", "not a query": "hello",
    "long echo": "\\echo\\" + "x" * 200 + "\\status\\",
    "status with a number": "\\status\\\\queryid\\7.7",
}
LONG_NAME = "Zo\u00e9 Abcdefghijklmnopqrstuvwxyz ABCDEFGHIJKLMNOPQRSTUVWXYZ"


def ask(port, question, quiet=0.5):
    """Every datagram that comes back, as text."""
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.bind((ASKER, 0))
        s.settimeout(quiet)
        s.sendto(question.encode("latin-1"), ("127.0.0.1", port))
        got = []
        while True:
            try:
                got.append(s.recv(4096).decode("latin-1"))
            except (socket.timeout, ConnectionError):
                return got


def unnumbered(answer):
    """An answer without the number of the question."""
    return [re.sub(r"\\queryid\\\d+\.", r"\\queryid\\N.", a) for a in answer]


class Listener(threading.Thread):
    """Call function(self) until stopped."""

    def __init__(self, function):
        super().__init__(daemon=True)
        self.function, self.stopping, self.seen = function, threading.Event(), []

    def run(self):
        self.function(self)

    def stop(self):
        self.stopping.set()
        self.join(5)
        return self.seen


def poll(port, began):
    def run(me):
        last = None
        while not me.stopping.wait(0.3):
            now = unnumbered(ask(port, "\\status\\", 0.2))
            if now != last:
                me.seen.append([round(time.time() - began, 1), now])
                last = now
    return run


def master(port, began):
    """Notes what the server on that port tells the master server of this PC."""
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.bind(("127.0.0.1", MASTER_PORT))
    except OSError:
        s.close()
        return lambda me: me.seen.append("the port is taken: nothing was heard")
    s.settimeout(0.2)

    def run(me):
        with s:
            while not me.stopping.is_set():
                try:
                    data, sender = s.recvfrom(4096)
                except (socket.timeout, ConnectionError):
                    continue
                if sender[1] == port:
                    me.seen.append([round(time.time() - began, 1), data.decode("latin-1")])
    return run


class Lobby(Table):
    """Table, with the settings a host chooses."""

    def __enter__(self):
        a = self.a
        if a.server == "stock":
            self.dedi = self.start(stock_lab.dedi(
                a.lab, self.path("server.log"), a.launcher, a.system, f"Mission{a.mission}",
                time=a.time,
                frags=a.frags, points=0 if a.kills else 1))
            if not self.dedi.state("hosting", 60):
                self.__exit__()
                raise SystemExit("the original server did not start")
            return self
        limits = []
        if a.time > 0:
            limits += ["--time-limit", str(a.time)]
        if a.frags > 0:
            limits += ["--frag-limit", str(a.frags)]
        limits += ["--kill-limit" if a.kills else "--score-limit"]
        self.server = subprocess.Popen(
            [os.path.abspath(os.path.join(a.bin, "openbc-server.exe")), "-p", str(a.port),
             "--no-master", "--bind", "127.0.0.1", "-n", a.game_name or "My Game",
             "--data", os.path.abspath(os.path.join(a.bin, "data", "vanilla-1.1")),
             "--manifest", os.path.join(ROOT, "manifests", "vanilla-1.1.json"),
             "--log-file", self.path("server.log"), "-v", "--system", str(a.system),
             "-m", f"Multiplayer.Episode.Mission{a.mission}.Mission{a.mission}", *limits],
            cwd=ROOT, env=dict(os.environ, __COMPAT_LAYER="RunAsInvoker"),
            stdin=subprocess.DEVNULL, stdout=open(self.path("server.out"), "w"),
            stderr=subprocess.STDOUT, creationflags=subprocess.CREATE_NEW_PROCESS_GROUP)
        time.sleep(1)
        return self


def name_set(options, name):
    """The original host's options file with this game name; the file holds two bytes a
    letter."""
    changed, n = re.subn(rb"(?m)^(Game Name-)[^\r\n]*", lambda m: m.group(1) +
                         name.encode("utf-16-le"), options)
    if n != 1:
        raise ValueError("the options file does not say the game's name")
    return changed


@contextlib.contextmanager
def named(lab, name):
    """The original host of this lab copy under this game name, and as before after."""
    path = os.path.join(lab, "dedi", "options.cfg")
    with open(path, "rb") as f:
        was = f.read()
    with open(path, "wb") as f:
        f.write(name_set(was, name))
    try:
        yield
    finally:
        with open(path, "wb") as f:
            f.write(was)


def scene(lobby, a):
    found = lobby.found
    began = time.time()
    # Ours runs with --no-master on this PC, and so tells no master anything.
    heard = Listener(master(a.port, began) if a.server == "stock" else
                     lambda me: me.seen.append("not listened for: ours tells no master"))
    heard.start()
    polled = Listener(poll(a.port, began))
    answers = found["answers"] = {}

    def battery(state):
        answers[state] = {name: unnumbered(ask(a.port, q)) for name, q in QUESTIONS.items()}
        for game in lobby.games:
            game.poll()

    def join(name, file, ship, at, copy, own):
        game = lobby.start(stock_lab.client(
            a.lab, lobby.path(file), a.launcher, "127.0.0.1", name, copy,
            ship=ship, at=at, do="hold", team=0), own)
        found[f"{file} got in"] = bool(game.state("flying", 60))
        if not found[f"{file} got in"]:
            raise SystemExit(f"{name} did not get in: the run shows nothing from here on")
        lobby.watch(2)
        return game

    def leave(game):
        game.act("quit", 3)          # killed, it would stay in the game a while
        lobby.watch(5)
        game.__exit__()
        lobby.games.remove(game)

    with lobby:
        try:
            lobby.watch(3)
            battery("empty")
            polled.start()
            if not a.empty_only:
                one = join("Alpha", "one.log", VORCHA, "0 0 0", "client", "127.0.0.1")
                battery("one")
                two = join("Alpha", "two.log", SOVEREIGN, "0 40 0", "client2", "127.0.0.2")
                battery("two of one name")
                leave(one)
                battery("the first gone")
                three = join(LONG_NAME, "three.log", VORCHA, "0 -40 0", "client",
                             "127.0.0.1")
                battery("a long name in the hole")
                leave(three)
                leave(two)
                battery("all gone")
        finally:
            if polled.ident:
                found["status as it changed"] = polled.stop()
            found["told the master"] = heard.stop()
            lobby.found = {}
            with open(os.path.join(a.out, "queries.json"), "w", encoding="utf-8") as f:
                json.dump(found, f, indent=1)


def compare(stock, ours):
    """Lines that say what differs or is missing on either side, and how many questions
    were held against each other."""
    lines, held = [], 0
    for side, capture in (("original", stock), ("ours", ours)):
        lines += [f"{side}: {what}: no" for what, came in capture.items()
                  if what.endswith(" got in") and not came]
    a, b = stock["answers"], ours["answers"]
    for state in [*a, *(s for s in b if s not in a)]:
        x, y = a.get(state, {}), b.get(state, {})
        for name in [*x, *(n for n in y if n not in x)]:
            want, got = x.get(name), y.get(name)
            held += name in x and name in y
            if got != want:
                lines.append(f"{state} | {name}\n  original {want}\n  ours     {got}")
    return lines, held


def read(folder):
    with open(os.path.join(folder, "queries.json"), encoding="utf-8") as f:
        return json.load(f)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("lab", nargs="?")
    ap.add_argument("--compare", nargs=2, metavar=("STOCK", "OURS"))
    ap.add_argument("--launcher")
    ap.add_argument("--bin", default="build-win")
    ap.add_argument("--server", choices=("ours", "stock"))
    ap.add_argument("--port", type=int, default=22101)
    ap.add_argument("--lane", type=int, default=0)
    ap.add_argument("--system", type=int, default=3)
    ap.add_argument("--mission", type=int, choices=(1, 2, 3, 5), default=1)
    ap.add_argument("--time", type=int, default=-1)
    ap.add_argument("--frags", type=int, default=-1)
    ap.add_argument("--kills", action="store_true", help="the limit is of kills")
    ap.add_argument("--empty-only", action="store_true")
    ap.add_argument("--game-name", help="the game's name on either server")
    ap.add_argument("--out")
    a = ap.parse_args(argv)
    if a.compare:
        lines, held = compare(*(read(folder) for folder in a.compare))
        print("\n".join(lines))
        print(f"{len(lines)} of {held} answers differ")
        return 1 if lines or not held else 0
    if not (a.lab and a.launcher and a.server and a.out):
        ap.error("LAB, --launcher, --server and --out are needed to ask")
    with (named(a.lab, a.game_name) if a.game_name and a.server == "stock"
          else contextlib.nullcontext()):
        scene(Lobby(a, a.system), a)
    return 0


if __name__ == "__main__":
    sys.exit(main())
