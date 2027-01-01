#!/usr/bin/env python3
"""A server from its start: what it says of itself, its port, and a round's stages.

    python tools/stock_host.py LAB [--third LAB3] --launcher openbc-play.exe --bin build-win \\
        --server ours|stock --scene defaults|ports|states --out DIR [--port PORT]
    python tools/stock_host.py --compare STOCK_DIR OURS_DIR

defaults starts the server with nothing set (no clients, no operator) and watches for
--seconds: the browser's answers at the start and at the end, the processor time it
takes, and what it tells the master server of this PC (the original only: ours runs with
--no-master). ports starts it on a given port, ends it and starts it again at once, and
starts it with that port taken. states asks the browser and lets a newcomer try while
the first player chooses a ship, flies, fills the server, after the second's respawn, at the
round's end (--limit minutes), after the restart and when all have left. Everything goes to host.json.
--compare holds the answers and who got in against each other. Loopback only.
"""

import argparse
import json
import os
import re
import socket
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import stock_lab                                            # noqa: E402
from stock_queries import QUESTIONS, Listener, ask, master, unnumbered  # noqa: E402
from stock_world import ROOT, SOVEREIGN, VORCHA, Table      # noqa: E402

DEFAULT_PORT = 22101


def status(port):
    """The answer to "status" without the question's number, "" when none came."""
    return "".join(unnumbered(ask(port, "\\status\\")))


def fields(answer):
    words = answer.split("\\")[1:]
    return {k: v for k, v in zip(words[::2], words[1::2])
            if k not in ("queryid", "final")}


def cpu_seconds(folder):
    """Processor time so far of the programs running from this folder, or None."""
    script = ("$p = Get-Process | Where-Object { $_.Path -and $_.Path.StartsWith('%s', "
              "'OrdinalIgnoreCase') }; if ($p) { ($p | Measure-Object CPU -Sum).Sum }"
              % os.path.abspath(folder).replace("'", "''"))
    out = subprocess.run(["pwsh", "-NoProfile", "-Command", script],
                         capture_output=True, text=True, check=False).stdout.strip()
    return float(out.replace(",", ".")) if out else None


class Host(Table):
    """A server alone, started and ended as often as a scene wants."""

    def up(self, seats=0, limit=-1, defaults=False, wait=60):
        """Start it and say whether it answered the browser."""
        a = self.a
        unset = defaults and a.port == DEFAULT_PORT     # then no port is given to either
        if unset and a.server == "stock":
            os.environ.pop("OPENBC_GAME_PORT", None)
        if a.server == "stock":
            orders = {"seats": seats} if seats else {}
            if limit > 0:
                orders["time"] = limit
            self.dedi = self.start(stock_lab.dedi(
                a.lab, self.path(f"server{len(self.games)}.log"), a.launcher, self.system,
                **orders))
        else:
            words = ((["--system", str(a.system)] if a.system_named else []) if defaults else
                     ["--system", str(self.system), "-m",
                      "Multiplayer.Episode.Mission1.Mission1", "-n", "My Game"])
            words += ["--max", str(seats + 1)] if seats else []
            # A round has to stay over, as on the original, whose operator restarts it.
            words += (["--time-limit", str(limit), "--restart-after", "0"]
                      if limit > 0 else [])
            self.server = subprocess.Popen(
                [os.path.abspath(os.path.join(a.bin, "openbc-server.exe")),
                 *([] if unset else ["-p", str(a.port)]),
                 "--no-master", "--bind", "127.0.0.1",
                 "--data", os.path.abspath(os.path.join(a.bin, "data", "vanilla-1.1")),
                 "--manifest", os.path.join(ROOT, "manifests", "vanilla-1.1.json"),
                 *words, "--log-file", self.path("server.log"), "-v"],
                cwd=ROOT, env=dict(os.environ, __COMPAT_LAYER="RunAsInvoker"),
                stdin=subprocess.DEVNULL, stdout=open(self.path("server.out"), "a"),
                stderr=subprocess.STDOUT,
                creationflags=subprocess.CREATE_NEW_PROCESS_GROUP)
        end = time.time() + wait
        while time.time() < end:
            if status(a.port):
                return True
            if self.server and self.server.poll() is not None:
                return False
            time.sleep(0.5)
        return False

    def down(self):
        if self.server:
            self.server.kill()
            self.server.wait()
            self.server = None
        if self.dedi:
            self.dedi.__exit__()
            self.games.remove(self.dedi)
            self.dedi = None

    def __enter__(self):
        return self                 # the scene starts the server itself

    def folder(self):
        a = self.a
        return os.path.join(a.lab, "dedi") if a.server == "stock" else a.bin


def defaults(host, a):
    found = host.found
    began = time.time()
    heard = Listener(master(a.port, began) if a.server == "stock" else
                     lambda me: None)
    heard.start()
    found["answered"] = host.up(defaults=True)
    found["seconds to answer"] = round(time.time() - began, 1)
    found["at the start"] = fields(status(a.port))
    before, at = cpu_seconds(host.folder()), time.time()
    host.watch(a.seconds)
    after = cpu_seconds(host.folder())
    if before is not None and after is not None:
        found["processor, percent of one"] = round(
            100 * (after - before) / (time.time() - at), 1)
    found["at the end"] = fields(status(a.port))
    found["told the master"] = heard.stop()


def answers(port):
    """Every question of the server browser, each with what came back."""
    return {name: unnumbered(ask(port, question)) for name, question in QUESTIONS.items()}


def alike(answered, restarted):
    """The answers without what differs for a known reason: the most players (see
    differences), and after a restart the state of the game (DIFF-04)."""
    words = r"maxplayers|gamemode" if restarted else r"maxplayers"
    return {name: [re.sub(rf"\\({words})\\[^\\]*", r"\\\1\\-", a) for a in got]
            for name, got in (answered.items() if isinstance(answered, dict) else ())}


def udp_ports(folder):
    """The UDP ports held by the programs running from this folder."""
    script = ("$ids = (Get-Process | Where-Object { $_.Path -and $_.Path.StartsWith('%s', "
              "'OrdinalIgnoreCase') }).Id; if ($ids) { (Get-NetUDPEndpoint | Where-Object "
              "{ $ids -contains $_.OwningProcess }).LocalPort }"
              % os.path.abspath(folder).replace("'", "''"))
    out = subprocess.run(["pwsh", "-NoProfile", "-Command", script],
                         capture_output=True, text=True, check=False).stdout.split()
    return sorted({int(p) for p in out})


def ports(host, a):
    found = host.found
    found["answered"] = host.up()
    found["held"] = udp_ports(host.folder())
    host.down()
    found["answers after it ended"] = bool(status(a.port))
    began = time.time()
    found["answered when started again at once"] = host.up()
    found["seconds to answer again"] = round(time.time() - began, 1)
    host.down()
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as taken:
        # The very address both servers take in the lab; for theirs alone.
        if hasattr(socket, "SO_EXCLUSIVEADDRUSE"):
            taken.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
        for wait in range(100):     # the game just ended may still hold it
            try:
                taken.bind(("127.0.0.1", a.port))
                break
            except OSError:
                if wait == 99:
                    raise
                time.sleep(0.2)
        found["answered with the port taken"] = host.up(wait=30)
        found["held with the port taken"] = udp_ports(host.folder())
        found["still running"] = (
            host.server.poll() is None if a.server == "ours" else
            host.dedi.process.poll() is None)
        if a.server == "ours" and not found["still running"]:
            found["exit code"] = host.server.returncode
        host.watch(3)
        host.down()


def states(host, a):
    found = host.found

    def client(name, own, copy, ship, at):
        return host.start(stock_lab.client(
            a.lab, host.path(f"{name}.log"), a.launcher, "127.0.0.1", name, copy,
            ship=ship, at=at, do="hold", team=0), own)

    def note(state):
        found[state] = fields(status(a.port))
        if state in ("choosing", "round over", "restarted"):
            found[f"{state}: questions"] = answers(a.port)

    def newcomer(state):
        """Whether one who comes now gets as far as the choice of a ship or further."""
        game = host.start(stock_lab.client(
            a.third, host.path(f"New-{state.split()[0]}.log"), a.launcher, "127.0.0.1",
            "New", "client", ship=0, at="0 -40 0", do="hold", team=0), "127.0.0.4")
        began = time.time()
        got = game.wait(lambda f: f[2] == "state" and
                        f[3].startswith(("choosing", "flying", "round over")), 30,
                        clock=time.time)
        game.poll()
        found[f"{state}: a newcomer"] = {
            "got in": bool(got),
            "seconds": round(time.time() - began, 1) if got else None,
            "told": [f[3] for f in game.lines if f[2] == "told"][-2:]}
        game.__exit__()
        host.games.remove(game)
        host.watch(20)              # the original holds a place for a while

    if not host.up(seats=2, limit=a.limit):
        raise SystemExit("the server did not start")
    note("empty")
    alpha = client("Alpha", "127.0.0.1", "client", 0, "0 0 0")
    if not alpha.state("choosing", 60):
        raise SystemExit("Alpha did not get in")
    host.watch(3)
    note("choosing")
    alpha.order(ship=VORCHA)
    if not alpha.state("flying", 30):
        raise SystemExit("Alpha got no ship")
    flying = time.time()
    host.watch(3)
    note("flying")
    beta = client("Beta", "127.0.0.2", "client2", SOVEREIGN, "0 40 0")
    found["Beta flies"] = bool(beta.state("flying", 60))
    host.watch(3)
    note("full")
    seen = len(beta.lines)          # its ship dies and it takes another
    beta.act("selfdestruct")
    found["Beta flies again"] = bool(beta.wait(
        lambda f: f[2] == "state" and f[3].startswith("flying") and f in beta.lines[seen:],
        60, clock=time.time))
    host.watch(3)
    note("respawned")
    newcomer("full")
    ended = alpha.state("round over", max(10.0, flying + 60 * a.limit + 60 - time.time()))
    found["the round ended"] = bool(ended)
    host.watch(5)
    note("round over")
    beta.__exit__()                 # make room, and see who may come now
    host.games.remove(beta)
    host.watch(30)
    note("round over, one gone")
    newcomer("round over")
    (alpha if a.server == "ours" else host.dedi).act("restart")
    host.watch(8)
    note("restarted")
    newcomer("restarted")
    alpha.act("quit", 3)
    host.watch(8)
    alpha.__exit__()
    host.games.remove(alpha)
    host.watch(20)
    note("all gone")


def altered(host, a):
    """One stock ship, and one of which a figure is changed once it flies. The change
    needs a pilot with the order "alter" (branch work/pilot-next)."""
    found = host.found

    def client(name, own, copy, ship, at, **orders):
        return host.start(stock_lab.client(
            a.lab, host.path(f"{name}.log"), a.launcher, "127.0.0.1", name, copy,
            ship=ship, at=at, do="hold", team=0, **orders), own)

    if not host.up():
        raise SystemExit("the server did not start")
    first, second = a.ships or (VORCHA, SOVEREIGN)
    alpha = client("Alpha", "127.0.0.1", "client", first, "0 0 0")
    if not alpha.state("flying", 90):
        raise SystemExit("Alpha did not fly")
    change = {"alter": a.alter} if a.alter else {}
    beta = client("Beta", "127.0.0.2", "client2", second, "0 40 0", **change)
    found["Beta flies"] = bool(beta.state("flying", 90))
    host.watch(30)
    beta.poll()
    alpha.poll()
    found["Beta changed"] = next((f[3] for f in beta.lines if f[2] == "altered"), "")
    found["Beta told"] = [f[3] for f in beta.lines
                          if f[2] in ("told", "dialog", "link")]
    found["players after"] = fields(status(a.port)).get("numplayers")
    found["Alpha told"] = [f[3] for f in alpha.lines if f[2] == "told"][1:]


SCENES = {"defaults": defaults, "ports": ports, "states": states, "altered": altered}
# What the two servers are held to; the rest of a record is for reading.
HELD = {"defaults": ("answered", "at the start", "at the end"),
        "altered": ("Beta flies", "Beta changed", "Beta told", "Beta put out",
                    "players after",
                    "Alpha told"),
        "ports": ("answered", "answers after it ended",
                  "answered when started again at once", "answered with the port taken"),
        "states": ("empty", "choosing", "choosing: questions", "flying", "Beta flies", "full",
                   "Beta flies again", "respawned",
                   "full: a newcomer", "the round ended", "round over",
                   "round over: questions", "restarted: questions",
                   "round over, one gone", "round over: a newcomer", "restarted",
                   "restarted: a newcomer", "all gone")}


def differences(stock, ours):
    """What differs or is missing on either side."""
    scene = stock.get("scene")
    if scene != ours.get("scene") or scene not in HELD:
        return [f"not two runs of one scene: {scene} and {ours.get('scene')}"]
    lines = []
    if scene == "altered":
        # A pilot without the order flies two stock ships, alike on both servers.
        lines += [f"{who}: nothing was changed" for who, run in
                  (("original", stock), ("ours", ours)) if not run.get("Beta changed")]
    # two silent servers would be alike: a comparison needs that each one answered
    needs = {"defaults": ("answered", "at the start", "at the end"), "ports": ("answered",)}
    for side, run in (("original", stock), ("our", ours)):
        lines += [f"{what}: nothing read on the {side} side" for what in needs.get(scene, ())
                  if not run.get(what)]
    for what in HELD[scene]:
        want, got = stock.get(what), ours.get(what)
        if want is None or got is None:
            lines.append(f"{what}: missing on the "
                         f"{'original' if want is None else 'our'} side")
            continue
        if what.endswith(": a newcomer"):       # the times are never the same
            want, got = ({k: v for k, v in x.items() if k != "seconds"}
                         for x in (want, got))
        if what.endswith(": questions"):
            # Every question has to be there and answered by something, "not a query"
            # apart, or two silent servers would be alike.
            silent = [name for name in QUESTIONS if name != "not a query"
                      and not (want.get(name) and got.get(name))]
            if silent:
                lines.append(f"{what}: no answer on one side to {', '.join(silent)}")
                continue
            want, got = (alike(x, what.startswith("restarted")) for x in (want, got))
        elif scene == "states" and isinstance(want, dict) and isinstance(got, dict):
            # The original's browser reads the most players from a variable of its menus,
            # which the seats set here do not touch.
            want, got = ({k: v for k, v in x.items() if k != "maxplayers"}
                         for x in (want, got))
        if want != got:
            lines.append(f"{what}\n  original {want}\n  ours     {got}")
    return lines


def read(folder):
    with open(os.path.join(folder, "host.json"), encoding="utf-8") as f:
        found = json.load(f)
    if found.get("scene") == "altered":
        # Why the second was put out is in its own log, as the network's state.
        with open(os.path.join(folder, "Beta.log"), encoding="latin-1") as f:
            network = [x.rstrip("\n").split("\t")[3] for x in f if "\tnetwork\t" in x]
        found["Beta put out"] = network[-1] if network else None
        # Whether the pilot saw the file check going by is a matter of when it looked.
        found["Beta told"] = [x for x in found.get("Beta told", [])
                              if not x.startswith("Server found")]
    return found


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("lab", nargs="?")
    ap.add_argument("--compare", nargs=2, metavar=("STOCK", "OURS"))
    ap.add_argument("--third", help="another lab, for the newcomer's copy (states)")
    ap.add_argument("--launcher")
    ap.add_argument("--bin", default="build-win")
    ap.add_argument("--server", choices=("ours", "stock"))
    ap.add_argument("--scene", choices=sorted(SCENES))
    ap.add_argument("--port", type=int, default=DEFAULT_PORT)
    ap.add_argument("--lane", type=int, default=0)
    ap.add_argument("--system", type=int,
                    help="the map, 3 if not named; defaults tells ours only when named")
    ap.add_argument("--seconds", type=float, default=660,
                    help="how long the defaults scene watches")
    ap.add_argument("--alter", choices=("shields", "engine", "battery"),
                    help="what is changed of the second ship (altered)")
    ap.add_argument("--ships", type=int, nargs=2, help="the two ships' kinds (altered)")
    ap.add_argument("--limit", type=int, default=3, help="minutes of the states round")
    ap.add_argument("--out")
    a = ap.parse_args(argv)
    if a.compare:
        lines = differences(*map(read, a.compare))
        print("\n".join(lines) if lines else "the same")
        return 1 if lines else 0
    if not (a.lab and a.launcher and a.server and a.scene and a.out):
        ap.error("LAB, --launcher, --server, --scene and --out are needed")
    if a.scene == "states" and not a.third:
        ap.error("states needs --third LAB")
    if status(a.port):
        raise SystemExit(f"something answers on port {a.port} already")
    a.system_named, a.system = a.system is not None, a.system or 3
    host = Host(a, a.system)
    host.found["scene"] = a.scene
    try:
        SCENES[a.scene](host, a)
    finally:
        host.down()
        for game in host.games[:]:
            game.__exit__()
        with open(os.path.join(a.out, "host.json"), "w", encoding="utf-8") as f:
            json.dump(host.found, f, indent=1)
    return 0


if __name__ == "__main__":
    sys.exit(main())
