#!/usr/bin/env python3
"""A few busy minutes on our server, with nobody but bots.

    python tools/soak.py --bin build-win --out DIR [--seconds 180] [--seed 1] [--lose 0.03]
        [--round MINUTES]

Groups of bots keep coming and going: most leave properly, some lines just die, every
second group is behind a slow and lossy link, ships are destroyed and rounds end and
start again. When all are gone, the server must list nobody and a newcomer must be told
of no ship. Memory is sampled all along. The same seed gives the same schedule.
Keep it over 70 s, so that a round of one minute ends. Writes report.json to DIR, prints it, and fails if something is left over or an error
was logged.
"""
import argparse
import collections
import ctypes
import json
import os
import random
import re
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import slow_link                                            # noqa: E402
import wire_view                                            # noqa: E402
from stock_controls import close_all, query                 # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SEATS = 8
SHIPS = ("akira", "ambassador", "birdofprey", "cardfreighter", "cardhybrid", "galaxy", "galor",
         "keldon", "kessokheavy", "kessoklight", "marauder", "nebula", "shuttle", "sovereign",
         "vorcha", "warbird")


class Deck:
    """Deals the ships so that each comes as often as any other."""
    def __init__(self, chance):
        self.chance, self.left, self.dealt = chance, [], collections.Counter()

    def deal(self, count):
        hand = []
        for _ in range(count):
            if not self.left:
                self.left = self.chance.sample(SHIPS, len(SHIPS))
            hand.append(self.left.pop())
        self.dealt.update(hand)
        return hand


def memory(pid):
    """(bytes of memory in use, open handles or files) of a process, None if unknown."""
    if os.name != "nt":
        try:
            with open(f"/proc/{pid}/statm") as f:
                pages = int(f.read().split()[1])
            return pages * os.sysconf("SC_PAGE_SIZE"), len(os.listdir(f"/proc/{pid}/fd"))
        except OSError:
            r = subprocess.run(["ps", "-o", "rss=", "-p", str(pid)], capture_output=True,
                               text=True, check=False)
            return (int(r.stdout) * 1024, None) if r.stdout.strip() else (None, None)
    from ctypes import wintypes

    class Counters(ctypes.Structure):
        _fields_ = [("cb", wintypes.DWORD), ("faults", wintypes.DWORD)] + [
            (n, ctypes.c_size_t) for n in
            ("peak_set", "set", "peak_paged", "paged", "peak_nonpaged", "nonpaged",
             "pagefile", "peak_pagefile", "private")]
    kernel, psapi = ctypes.WinDLL("kernel32"), ctypes.WinDLL("psapi")
    kernel.OpenProcess.restype = wintypes.HANDLE
    handle = kernel.OpenProcess(0x0410, False, pid)
    if not handle:
        return None, None
    try:
        c, n = Counters(), wintypes.DWORD()
        c.cb = ctypes.sizeof(c)
        psapi.GetProcessMemoryInfo(wintypes.HANDLE(handle), ctypes.byref(c), c.cb)
        kernel.GetProcessHandleCount(wintypes.HANDLE(handle), ctypes.byref(n))
        return c.private, n.value
    finally:
        kernel.CloseHandle(wintypes.HANDLE(handle))


LONGEST_STAY = 86400 - 600      # a bot plays a day at most, and one to be cut off has 600 s more


def players(port):
    reply = query(port)
    found = re.search(r"\\numplayers\\(\d+)", reply or "")
    return int(found.group(1)) if found else None


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--bin", default=os.path.join(ROOT, "build"))
    ap.add_argument("--out", required=True)
    ap.add_argument("--port", type=int, default=22961)
    ap.add_argument("--seconds", type=int, default=180)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--round", type=int, default=1, metavar="MINUTES", help="of each round")
    ap.add_argument("--stay", type=int, nargs=2, default=(8, 45), metavar=("LEAST", "MOST"),
                    help="seconds a group plays before it leaves")
    ap.add_argument("--lose", type=float, default=0.03, help="of packets, on the bad link")
    a = ap.parse_args()
    if not 3 <= a.stay[0] <= a.stay[1] <= LONGEST_STAY:
        ap.error(f"--stay: from 3 (a bot flies after 1.5) to {LONGEST_STAY} seconds, the least first")
    if not 1 <= a.round <= 254:
        ap.error("--round: from 1 to 254 minutes")
    os.makedirs(a.out)
    path = lambda name: os.path.join(a.out, name)
    exe = lambda name: os.path.abspath(os.path.join(
        a.bin, name + (".exe" if os.name == "nt" else "")))
    data = os.path.join(ROOT, "data", "vanilla-1.1")
    answers = os.path.join(ROOT, "manifests", "vanilla-1.1-answers.txt")
    chance = random.Random(a.seed)
    deck = Deck(chance)

    children = []

    def program(name, out, *options):
        with open(path(out), "w", encoding="utf-8") as f:
            children.append(subprocess.Popen([exe(name), *options], cwd=ROOT, stdout=f,
                                             stderr=subprocess.STDOUT,
                                             stdin=subprocess.DEVNULL))
            return children[-1]

    def bots(tag, port, *options):
        return program("openbc-bot", tag + ".out", "--join", f"127.0.0.1:{port}",
                       "--data", data, "--answers", answers, "--name", tag, *options)

    server = program("openbc-server", "server.out", "-p", str(a.port), "--no-master",
                     "--bind", "127.0.0.1", "--max", str(SEATS + 1), "--data", data,
                     "--manifest", os.path.join(ROOT, "manifests", "vanilla-1.1.json"),
                     "--time-limit", str(a.round), "--restart-after", "5", "--tick-report",
                     "--log-file", path("server.log"))
    groups, samples, started, killed, asked, wave = [], [], time.time(), 0, 0, 0
    link_port, late = a.port + 500, None
    try:
        with slow_link.Link(link_port, a.port, 10, 120, lose=a.lose, seed=a.seed) as link:
            time.sleep(1)
            sampled = 0.0
            while time.time() - started < a.seconds:
                now = time.time()
                groups = [g for g in groups if g[0].poll() is None]
                taken = sum(g[1] for g in groups)
                if taken < SEATS:
                    count = chance.randint(1, min(3, SEATS - taken))
                    stay = chance.randint(*a.stay)
                    dies = chance.random() < 0.2
                    bad = wave % 2 == 1
                    place = f"{chance.randint(-40, 40)},{chance.randint(-40, 40)},0"
                    proc = bots(f"W{wave}-", link_port if bad else a.port,
                                "--count", str(count), "--from", f"127.0.{wave % 200}.2",
                                "--ship", ",".join(deck.deal(count)),
                                "--behavior", chance.choice(("circle", "attack", "ram",
                                                             "attack", "attack")),
                                "--pos", place, "--spacing", "15", "--respawn", "5",
                                "--duration", str(600 + stay if dies else stay))
                    groups.append((proc, count, now + stay if dies else None))
                    asked += count
                    wave += 1
                for proc, _, die_at in groups:
                    if die_at and now >= die_at and proc.poll() is None:
                        proc.kill()                 # no goodbye: the line is dead
                        killed += 1
                if now - sampled >= 5:
                    sampled = now
                    samples.append((round(now - started), *memory(server.pid),
                                    players(a.port)))
                time.sleep(chance.uniform(0.5, 3.0))
            for proc, _, _ in groups:               # everybody leaves, or is cut off
                proc.kill()
            time.sleep(70)                          # longer than the server waits
            left = players(a.port)
            samples.append((round(time.time() - started), *memory(server.pid), left))
            tap = slow_link.Link(a.port + 501, a.port, 0, 0, record=path("wire.tsv"))
            with tap:
                newcomer = bots("Last", a.port + 501, "--from", "127.0.0.2",
                                "--duration", "6", "--behavior", "idle", "--weapons", "none")
                newcomer.wait(30)
        told = collections.Counter(
            "%02X" % body[0] for _, way, _, _, body in wire_view.messages(path("wire.tsv"))
            if way == "S>C" and body)
        with open(path("Last.out"), encoding="utf-8", errors="replace") as f:
            joined = newcomer.returncode == 0 and "Last: in game" in f.read()
        late = {"joined": joined, "ships created": told["02"] + told["03"],
                "messages": sum(told.values())}
        alive = server.poll() is None
    finally:
        # The server too, and whatever failed; all are killed before any is waited for.
        stopped = close_all([c.kill for c in children] +
                            [lambda c=c: c.wait(30) for c in children],
                            every=True)
        if stopped:
            raise stopped
    with open(path("server.log"), encoding="utf-8", errors="replace") as f:
        log = f.read().splitlines()
    # Another server on this PC may hold the port the game's LAN search asks on.
    log = [line for line in log if "bind() failed on port 6500" not in line]
    worry = collections.Counter(
        re.sub(r"\d+", "N", line.split("] ", 2)[-1]) for line in log
        if "[ERROR]" in line or "[WARN " in line)
    report = {
        "seconds": a.seconds, "round": a.round, "seed": a.seed, "lose": a.lose, "bots asked for": asked,
        "groups": wave, "ships": dict(deck.dealt), "lines cut": killed, "packets passed": link.passed,
        "packets lost": link.lost, "server alive": alive,
        "players listed at the end": left, "newcomer was told": late,
        "timed out": sum("timed out" in line for line in log),
        "next rounds": sum("Next round" in line for line in log),
        "errors": sum("[ERROR]" in line for line in log),
        "warnings and errors": dict(worry.most_common(20)),
        "memory, handles, players by second": samples,
    }
    with open(path("report.json"), "w", encoding="utf-8") as f:
        json.dump(report, f, indent=1)
    print(json.dumps(report, indent=1))
    bad = (not alive or left != 0 or report["errors"] or not late["joined"]
           or late["ships created"])
    print("FAIL" if bad else "PASS")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
