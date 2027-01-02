#!/usr/bin/env python3
"""One fight of bots only: our server and openbc-bot, no game client.

    python tools/bot_fight.py --bin PROGRAMS --out FOLDER --port P --seed N
                              [--count 4] [--ships a,b,c,d] [--seconds 170]

FOLDER gets server.log, bot.log and run.json. The server reads the manifest and the
data of the tree this file is in. Exit code: 0 flown, 1 the bots ended badly, 2 the
server ended before its time.

A ship named mission1, mission2, mission3 or mission5 asks instead for a game of that
mission with --count computer captains of the server's own, as on a public server: no
bot is started here, the captains choose their ships, the data is the one among the
programs and their log is openbc-captains.log.
"""
import argparse
import json
import os
import re
import signal
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mods                                                       # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# The lab keeps its flights whole; a server otherwise stops its telemetry file at 4 GB.
os.environ.setdefault("OPENBC_TELEMETRY_MAX_MB", "0")
SHIPS = "galaxy,warbird,sovereign,vorcha"
SETTLE = 2          # seconds the server has before the bots ask to join
SPARE = 60          # seconds past their duration the bots may take to leave


def mission_of(ships):
    """The mission a fight of the server's own captains is asked for in, else None."""
    found = re.fullmatch(r"mission([1235])", ships)
    return int(found[1]) if found else None


def commands(bins, out, port, seed, count, ships, seconds):
    exe = ".exe" if os.name == "nt" else ""
    server = [os.path.join(bins, "openbc-server" + exe), "--no-master", "--bind", "127.0.0.1",
              "-p", str(port), "-v", "--log-file", os.path.join(out, "server.log"),
              "--manifest", "manifests/vanilla-1.1.json", "--tick-report"]
    bots = [os.path.join(bins, "openbc-bot" + exe), "--join", f"127.0.0.1:{port}",
            "--count", str(count), "--mind", str(seed), "--ship", ships,
            "--duration", str(seconds), "-v"]
    mission = mission_of(ships)
    if mission:
        server[server.index("--manifest") + 1] = os.path.join(ROOT, "manifests",
                                                              "vanilla-1.1.json")
        server += ["--config", os.path.join(out, "server.toml"), "--captains", str(count),
                   "--captain-seed", str(seed), "--data", os.path.join(bins, "data", "vanilla-1.1")]
    # As in tools/stock_controls.py: a file data/telemetry.on among the programs has both
    # tell telemetry into the fight's folder, the programs being the same either way.
    for who, argv in (("server", server), ("bot", bots)):
        sink, _ = telemetry_sink(bins, os.path.join(out, f"telemetry-{who}.jsonl.zst"))
        if sink:
            argv += [*sink, "--telemetry-run", run_name(out),
                     "--telemetry-scene", "bots", "--telemetry-personal"]
    return server, bots


def run_name(out):
    """What a run is called in telemetry. The farm's folders are <job>/try<n>: the second
    alone would be the same everywhere."""
    out = os.path.abspath(out)
    name = os.path.basename(out)
    if name.startswith("try"):
        name = os.path.basename(os.path.dirname(out)) + "/" + name
    return name


def telemetry_sink(bins, file):
    """(options, environment) of a program that is to tell telemetry, ([], {}) if it is
    not. A file data/telemetry.on among the programs switches it on. Empty, the telemetry
    goes to `file`. Otherwise each line names where a settings file may be on the machine
    flying, with the url, user and password of a store: the password is not sent around
    with the programs. The first that can be read counts; with none, `file` it is, and so
    it is in a farm flight that did not ask for the store (OPENBC_TELEMETRY_NO_STORE)."""
    mark = os.path.join(bins, "data", "telemetry.on")
    if not os.path.exists(mark):
        return [], {}
    with open(mark, encoding="utf-8-sig") as f:
        named = f.read().split("\n")
    if os.environ.get("OPENBC_TELEMETRY_NO_STORE"):
        named = []
    for line in filter(None, map(str.strip, named)):
        try:
            with open(os.path.expanduser(line), encoding="utf-8-sig") as f:
                store = json.load(f)
        except (OSError, ValueError):
            continue
        secret = {"OPENBC_TELEMETRY_PASSWORD": store["password"]}
        if file:    # where the rows go while the store does not answer
            secret["OPENBC_TELEMETRY_SPOOL"] = file
        return (["--telemetry", store["url"], "--telemetry-user", store["user"],
                 *mods.tag()], secret)
    return ["--telemetry", "file:" + file, *mods.tag()], {}


class _Flown(Exception):
    """The captains have had their time: there is no bot program to wait for."""


def process_cost(process):
    """(processor seconds, peak memory in MB) of a child on Windows."""
    import ctypes
    from ctypes import wintypes
    handle = wintypes.HANDLE(int(process._handle))

    class Memory(ctypes.Structure):
        _fields_ = [("cb", wintypes.DWORD), ("faults", wintypes.DWORD)] + \
                   [(x, ctypes.c_size_t) for x in "abcdefgh"]

    times = [ctypes.c_uint64() for _ in range(4)]
    ctypes.windll.kernel32.GetProcessTimes(handle, *[ctypes.byref(x) for x in times])
    memory = Memory(cb=ctypes.sizeof(Memory))
    ctypes.windll.psapi.GetProcessMemoryInfo(handle, ctypes.byref(memory), memory.cb)
    return (times[2].value + times[3].value) / 1e7, memory.a / 1e6


SEATS = 8


def captains_flew(log, count):
    """How many of count captains had a ship in the game and were still on the server,
    by its log."""
    seats, flying = {}, set()
    for line in log.splitlines():
        if found := re.search(r"slot=(\d+) player name: (Captain .*)$", line):
            seats[found[1]] = found[2]
        elif found := re.search(r"\[game\] (Captain .*?) spawned object", line):
            flying.add(found[1])
        elif found := re.search(r"disconnected: \S+ \(slot (\d+)\)|"
                                r"Peer slot (\d+) timed out", line):
            flying.discard(seats.pop(found[1] or found[2], None))
    return min(count, len(flying))


def stop(server, patience=15.0):
    """Ask the server to end as from Ctrl+C, so that it takes its captains with it; kill
    it if it does not, or cannot be asked."""
    if server.poll() is None:
        try:
            server.send_signal(signal.CTRL_BREAK_EVENT if os.name == "nt"
                               else signal.SIGTERM)
            server.wait(timeout=patience)
            return
        except (OSError, subprocess.TimeoutExpired):
            pass
        server.kill()
    server.wait()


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
    mission = mission_of(a.ships)
    if mission:
        with open(os.path.join(out, "server.toml"), "w", encoding="ascii") as f:
            f.write(f'[game]\nmap = "Multiplayer.Episode.Mission{mission}.Mission{mission}"\n')
    about = {"scene": "bots", "server": "ours", "seed": a.seed, "count": a.count,
             "ships": a.ships, "seconds": a.seconds}
    with open(os.path.join(out, "server.console.log"), "wb") as said:
        bins = os.path.abspath(a.bin)
        envs = {who: dict(os.environ, **telemetry_sink(
                    bins, os.path.join(out, f"telemetry-{who}.jsonl.zst"))[1])
                for who in ("server", "bot")}
        server = subprocess.Popen(server_argv, cwd=out if mission else ROOT, stdout=said, stderr=subprocess.STDOUT,
                                  stdin=subprocess.DEVNULL, env=envs["server"],
                                  creationflags=getattr(subprocess,
                                                        "CREATE_NEW_PROCESS_GROUP", 0))
        try:
            time.sleep(SETTLE)
            with open(os.path.join(out, "bot.log"), "wb") as log:
                try:
                    if mission:     # the server flies them itself
                        time.sleep(a.seconds)
                        about["bot rc"] = 0
                        # who is still there, before the end takes them all away
                        with open(os.path.join(out, "server.log"), encoding="utf-8",
                                  errors="replace") as so_far:
                            present = captains_flew(so_far.read(), a.count)
                        raise _Flown
                    about["bot rc"] = subprocess.run(
                        bot_argv, cwd=ROOT, stdout=log, stderr=subprocess.STDOUT,
                        stdin=subprocess.DEVNULL, timeout=a.seconds + SPARE, env=envs["bot"],
                        check=False).returncode
                except _Flown:
                    pass
                except subprocess.TimeoutExpired:
                    about["bot rc"] = None
            about["server ended early"] = server.poll()
        finally:
            if os.name == "nt":     # for the cost of anything: two builds, or telemetry
                # read while it lives: Proton tells little of a process that has ended
                cpu, peak = process_cost(server)
                about["server cpu s"], about["server peak mb"] = round(cpu, 2), round(peak, 1)
            stop(server)
    if mission:
        about["bots flew"] = present
    else:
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
