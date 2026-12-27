#!/usr/bin/env python3
"""Try everything a player can do in a game, with original clients, and compare.

    python tools/stock_controls.py LAB --launcher openbc-play.exe --bin build-win \\
        --server ours --out ours/
    python tools/stock_controls.py LAB --launcher openbc-play.exe --bin build-win \\
        --server stock --out stock/
    python tools/stock_controls.py --compare stock/ ours/

An original client, Alpha, does one thing after another. The other player, Beta, is
a second original client (--other client) or an OpenBC bot (--other bot). After each
step it is written down what both see of both ships. Run on the original server and
on ours, the two results should be the same. LAB is described in stock_lab.py; the
second client is a third copy of the game in it, client2.
"""

import argparse
import json
import os
import re
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import stock_lab                                            # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PORT = 22101          # the original's own; the launcher can give it another
VORCHA, SOVEREIGN = 7, 5

# What is done, how long to watch, and what about it has to be the same on both
# servers: gear (settings), scores, messages, hurt (which systems and shields fell),
# place (each player's ship is seen where its own game has it), lost (which ships are
# there), round (whether it is over), players (who is in the game).
CONTROLS = [
    ("target Beta", 2, "gear"),
    ("teamchat for our side", 2, "messages"),
    ("chat hello from alpha", 2, "messages"),
    ("power Shield_Generator 125", 2, "gear"),
    ("power Torpedoes 50", 2, "gear"),
    ("power Impulse_Engines 0", 2, "gear"),
    ("power Impulse_Engines 100", 2, "gear"),
    ("phasers 2", 2, "gear"),
    ("phasers 0", 2, "gear"),
    ("phasers 1", 2, "gear"),
    ("ammo 1", 3, "gear"),
    ("ammo 0", 3, "gear"),
    ("alert 0", 3, "gear"),
    ("alert 2", 3, "gear"),
    ("fire primary 1", 5, "gear hurt"),
    ("fire primary 0", 2, "gear"),
    ("aim Sensor_Array", 2, "gear"),
    ("fire secondary 1", 5, "hurt"),
    ("fire secondary 0", 2, "gear"),
    ("tractor 1", 1, "gear"),
    ("fire tertiary 1", 4, "gear"),
    ("fire tertiary 0", 2, "gear"),
    ("cloak 1", 7, "gear"),
    ("fire primary 1", 2, "gear"),
    ("fire primary 0", 1, "gear"),
    ("cloak 0", 7, "gear"),
    ("repair Torpedoes", 2, "gear"),
    ("fire primary 1", 1, ""),
    ("fire primary 0", 1, ""),
    # Last, since a target is lost when it is far away.
    ("fly 100", 4, "place"),
    ("turn 0 0 100", 4, "place"),
    ("turn 100 0 0", 3, "place"),
    ("turn 0 0 0", 2, "place"),
    ("fly 0", 5, "place"),
]

# Ways to lose a ship, and coming back. "until" waits for that ship to be lost.
DEATHS = [
    ("selfdestruct", 20, "scores place lost messages"),
    ("target Beta", 1, "gear"),
    ("do attack until Beta", 20, "scores place lost messages"),
    ("do hold", 1, ""),
    # Who rams dies long before the other does.
    ("do ram until Alpha", 20, "scores place lost messages"),
    ("do ram until Alpha", 20, "scores place lost messages"),
    ("do ram until Alpha", 20, "scores place lost messages"),
]
KILL = [
    ("target Beta", 1, "gear"),
    ("do attack until Beta", 8, "scores lost messages round"),
    ("do hold", 1, ""),
]
# A round that ends by itself, and the next.
# The limit is in ten thousands of points: some six ships.
FRAGS = [
    ("target Beta", 1, "gear"),
    ("fight until the round is over", 3, "round messages"),
    ("do hold", 1, ""),
    ("chat after the round", 2, "messages"),
    ("restart", 15, "scores lost messages round"),
    ("chat in the next round", 2, "messages"),
] + KILL
TIME = [
    ("until the round is over", 3, "round messages"),
    ("restart", 10, "scores lost round"),
    ("until the round is over", 3, "round messages"),
]
TEAMS = [
    ("teamchat for our side", 2, "messages"),
    ("target Beta", 1, "gear"),
    ("fire primary 1", 5, "hurt scores"),
    ("fire primary 0", 1, ""),
    ("do attack until Beta", 20, "scores lost messages"),
    ("do hold", 1, ""),
    ("selfdestruct", 20, "scores lost messages"),
]
# Beta comes when much has happened, leaves, and comes again.
LATE = [
    ("power Shield_Generator 125", 1, "gear"),
    ("phasers 2", 1, "gear"),
    ("selfdestruct", 20, "scores"),
    ("power Torpedoes 50", 1, "gear"),
    ("ammo 1", 3, "gear"),
    ("fly 50", 2, ""),
    ("fly 0", 5, ""),
    ("cloak 1", 7, "gear"),
    ("join Beta", 8, "gear scores place lost players"),
    ("cloak 0", 7, "gear"),
    ("leave Beta", 8, "lost messages players"),
    ("chat to nobody", 2, "messages"),
    ("join Beta", 8, "gear scores place lost players"),
]
# Beta lowers its shields, is shot at, and raises them again.
SHIELDS = [
    ("target Beta", 1, "gear"),
    ("beta alert 0", 3, "gear"),
    ("fire primary 1", 4, "hurt"),
    ("fire primary 0", 3, "gear hurt"),
    ("beta alert 2", 3, "gear hurt"),
    ("fire primary 1", 4, "hurt"),
    ("fire primary 0", 3, "gear hurt"),
    ("beta power Shield_Generator 0", 3, "gear"),
    ("fire secondary 1", 1, ""),
    ("fire secondary 0", 5, "gear hurt"),
]
SCENES = {"shields": SHIELDS, "controls": CONTROLS, "deaths": DEATHS, "frags": FRAGS, "time": TIME,
          "teams": TEAMS, "mates": TEAMS, "late": LATE}
# How the game is set up for a scene, where it is not free for all without limits:
# mission, minutes, kills, Beta's team.
RULES = {"frags": {"frags": 1}, "time": {"time": 1},
         "teams": {"mission": "Mission2", "team": 1},
         "mates": {"mission": "Mission2", "team": 0}}

SYSTEM = 3          # the map, the same on both servers

# The game never sets whether pulse weapons and the cloak tell the others that they
# go on or off, so that is by chance: their places in the Vor'cha's power list.
BY_CHANCE = (4, 8)


def fight(alpha, ended, until):
    """Kill Beta again and again. Between kills Alpha starts afresh as well, or it would
    end up close by with its torpedoes spent, and take minutes to a kill."""
    while time.time() < until:
        after = time.time()
        alpha.order(do="attack", target="Beta")
        event = alpha.wait(lambda f: ended(f) or
                           f[2] == "ship" and f[3] == "Beta" and f[14] == "1" and
                           float(f[1]) > after, until - after)
        if event is None or event[2] == "state":
            return event
        alpha.order(do="hold", target="Beta")
        over = alpha.wait(ended, 3)
        if over:
            return over
        alpha.act("selfdestruct")
        over = alpha.wait(ended, 22)    # the count, the explosion and the next ship
        if over:
            return over
    return None


def run(a):
    os.makedirs(a.out)
    path = lambda name: os.path.join(a.out, name)
    env = dict(os.environ, __COMPAT_LAYER="RunAsInvoker")
    os.environ.pop("OPENBC_GAME_PORT", None)
    if a.port != PORT:
        os.environ["OPENBC_GAME_PORT"] = str(a.port)
    stock_lab.FIRST_WINDOW = 2 * a.lane
    stock_lab.MINIMIZE = a.minimize
    os.environ.pop("OPENBC_CLOCK_KEEP_ALL", None)
    if a.own_clock:
        os.environ["OPENBC_CLOCK_KEEP_ALL"] = "1"
    games, programs = [], []

    def start(game, own="127.0.0.1"):
        # Inside this PC only, or Windows asks about every new copy. An original
        # server takes one player from each address.
        os.environ["OPENBC_GAME_ADDRESS"] = own
        game.doing(f"{a.scene}: starting", server)
        game.together = games
        game.__enter__()
        games.append(game)
        return game

    def program(name, *options):
        exe = os.path.abspath(os.path.join(a.bin, name))
        out = open(path(name + ".out"), "w", encoding="utf-8")
        programs.append(subprocess.Popen([exe, *options], cwd=ROOT, env=env, stdout=out,
                                         stderr=subprocess.STDOUT,
                                         stdin=subprocess.DEVNULL))

    def watch(seconds):
        end = time.time() + seconds
        while time.time() < end:
            for game in games:
                game.poll()
            time.sleep(0.1)

    data = os.path.join(a.bin, "data", "vanilla-1.1")       # a build kept with its data
    if not os.path.isdir(data):
        data = os.path.join(ROOT, "data", "vanilla-1.1")
    data = os.path.abspath(data)
    done = []
    server = "ORIGINAL" if a.server == "stock" else "OPENBC"
    rules = RULES.get(a.scene, {})
    mission, team = rules.get("mission", "Mission1"), rules.get("team", 0)
    limits = {k: v for k, v in rules.items() if k in ("time", "frags")}

    def join_beta():
        if a.other == "client":
            beta = start(stock_lab.client(a.lab, path("beta.log"), a.launcher, "127.0.0.1",
                                          "Beta", "client2", ship=SOVEREIGN, at="0 15 0",
                                          do="hold", team=team), "127.0.0.2")
            if not beta.state("flying", 40):
                raise SystemExit("Beta got no ship")
            return beta
        program("openbc-bot.exe", "--join", f"127.0.0.1:{a.port}", "--data", data,
                "--answers", os.path.join(ROOT, "manifests", "vanilla-1.1-answers.txt"),
                "--from", "127.0.0.2", "--name", "Beta", "--ship", "sovereign",
                "--pos", "0,15,0", "--behavior", "idle", "--weapons", "none",
                "--track", path("beta.tsv"), "--capture", path("messages.txt"), "-v",
                *(["--team", str(team)] if mission != "Mission1" else []))
        return None
    try:
        if a.server == "ours":
            program("openbc-server.exe", "-p", str(a.port), "--no-master",
                    "--bind", "127.0.0.1", "--data", data,
                    "--log-file", path("server.log"), "--track", path("server.tsv"), "-v",
                    "--record", path("sent.tsv"), "--system", str(SYSTEM),
                    "-m", f"Multiplayer.Episode.{mission}.{mission}",
                    *(["--time-limit", str(limits["time"])] if "time" in limits else []),
                    *(["--frag-limit", str(limits["frags"])] if "frags" in limits
                      else []))
            time.sleep(1)
        else:
            dedi = start(stock_lab.dedi(a.lab, path("server.log"), a.launcher, SYSTEM,
                                        mission=mission, **limits))
            if not dedi.state("hosting", 40):
                raise SystemExit("the original server did not start")
        alpha = start(stock_lab.client(a.lab, path("alpha.log"), a.launcher,
                                       name="Alpha", copy=a.copy, ship=VORCHA,
                                       at="0 0 0", do="hold", team=0))
        if not alpha.state("flying", 40):
            raise SystemExit("Alpha got no ship")
        beta = None if a.scene == "late" else join_beta()
        watch(5)
        sides = {"alpha": alpha, **({"beta": beta} if beta else {})}

        for what, seconds, look in SCENES[a.scene]:
            marks = {n: len(g.lines) for n, g in sides.items()}
            for g in games:
                g.doing(f"{a.scene}: {what}", server)
                g.window.update()
            words = what.split()
            if words[0] == "restart":
                # Only the host has a button for it; to ours the first player is that.
                answer = (alpha if a.server == "ours" else dedi).act("restart")
            elif "until the round is over" in what:
                began = time.time()
                ended = lambda f, after=began: (f[2] == "state" and
                                                f[3] == "round over" and
                                                float(f[1]) > after)
                if words[0] == "fight":
                    over = fight(alpha, ended, began + 1200)
                else:
                    over = alpha.wait(ended, 90)
                print(f"after {time.time() - began:.1f} s")
                answer = "over" if over else "never over"
            elif words[0] == "join":
                beta = join_beta()
                sides = {"alpha": alpha, "beta": beta}
                marks["beta"] = 0
                answer = "joined"
            elif words[0] == "leave":
                beta.act("quit", 3)         # killed, it would stay in the game a while
                try:
                    beta.process.wait(20)
                except subprocess.TimeoutExpired:
                    print("Beta did not quit by itself")
                beta.__exit__()
                games.remove(beta)
                sides = {"alpha": alpha}
                answer = "left"
            elif words[0] == "do":
                alpha.order(do=words[1], target="Beta")
                answer = "ordered"
                if len(words) > 2:
                    lost = lambda f, n=words[3], after=time.time(): (
                        f[2] == "ship" and f[3] == n and f[14] == "1" and
                        float(f[1]) > after)
                    answer = "lost" if alpha.wait(lost, 150) else "never lost"
                    alpha.order(do="hold", target="Beta")   # the next ship is left alone
            elif words[0] == "beta":
                answer = beta.act(" ".join(words[1:]))
            else:
                answer = alpha.act(what)
            watch(seconds)
            step = {"what": what, "answer": answer, "look": look}
            for n, g in sides.items():
                new = g.lines[marks[n]:]
                ships = {}
                for name in ("Alpha", "Beta"):
                    gear, ship = g.last("gear", name), g.last("ship", name)
                    ships[name] = {"gear": gear[4] if gear else None,
                                   "hull": ship[12] if ship else None,
                                   "shields": ship[13] if ship else None,
                                   "at": [float(x) for x in ship[6:9]] if ship else None,
                                   "id": ship[4] if ship else None,
                                   "dead": ship[14] if ship else None}
                scores, place = g.last("scores"), g.last("map")
                state, players = g.last("state"), g.last("players")
                step[n] = {"silent": time.time() - float(g.lines[-1][1]) if g.lines else None,
                           "ships": ships, "scores": scores[3] if scores else None,
                           "state": state[3] if state else None,
                           "map": place[3] if place else None,
                           "players": players[3] if players else None,
                           "messages": [f[3:] for f in new if f[2] == "message"],
                           "errors": [f[3] for f in new if f[2] == "error"]}
            done.append(step)
            print(f"{what}: {answer}")
        crashes = sum(g.crashes() for g in games)
        print(f"{crashes} crash reports")
    finally:
        for g in reversed(games):
            g.__exit__()
        for p in programs:
            p.terminate()
            p.wait()
        with open(path("steps.json"), "w", encoding="utf-8") as f:
            json.dump(done, f, indent=1)


# Points of a percentage by which hull and shields may differ after a step.
SLACK = 10.0


def health(step, side):
    """Every ship's hull and shields on a side's screen, in percent."""
    out = {}
    for name, ship in ((step.get(side) or {}).get("ships") or {}).items():
        hull = {"*": "100", "-": None, None: None}.get(ship["hull"], ship["hull"])
        if hull is not None:
            out[f"{name}'s hull"] = float(hull)
        for i, x in enumerate((ship["shields"] or "").split(",")):
            if x:
                out[f"{name}'s shield {i}"] = float(x)
    return out


def seen(step, side):
    """What a side saw after a step, as far as it must not differ."""
    s = step.get(side)
    if not s:
        return {}
    out = {}
    if "gear" in step["look"]:
        for name, ship in s["ships"].items():
            for word in (ship["gear"] or "").split():
                key, _, value = word.partition("=")
                if key == "power" and name == "Alpha" and side != "alpha":
                    value = ",".join(p.lstrip("-") if i in BY_CHANCE else p
                                     for i, p in enumerate(value.split(",")))
                out[f"{name}'s {key}"] = value
    if "scores" in step["look"]:
        out["scores"] = s["scores"]
    if "round" in step["look"]:
        out["round"] = "over" if s["state"] == "round over" else "on"
    if "players" in step["look"]:
        out["players"] = sorted(p.partition(":")[2] for p in s["players"].split(","))
    if "messages" in step["look"]:
        out["messages"] = [m for m in s["messages"] if int(m[0]) >= 44]
    if "lost" in step["look"]:
        out["ships there"] = {n: x["dead"] for n, x in s["ships"].items()}
    if "place" in step["look"] and side == "beta":
        for name, ship in s["ships"].items():
            own = step["alpha"]["ships"][name]
            if ship["at"] and own["at"]:
                gap = sum((p - q) ** 2 for p, q in zip(ship["at"], own["at"])) ** 0.5
                out[f"{name}'s place, same on both screens"] = gap < 3.0
    if "hurt" in step["look"]:
        for name, ship in s["ships"].items():
            levels = [float(x) for x in (ship["shields"] or "").split(",") if x]
            out[f"{name}'s fallen shields"] = [i for i, x in enumerate(levels) if x < 98]
    return out


NUMBER = re.compile(r"-?\d+(?:\.\d+)?")


def usual(values, value, measured, slack=0.0):
    """Whether a value is within what runs of the original gave. A measured number may be as
    far outside their range as that range is wide; anything else, a setting for one, must
    be as in one of them."""
    texts = [str(v) for v in values]
    if str(value) in texts:
        return True
    alike = [t for t in texts if NUMBER.sub("#", t) == NUMBER.sub("#", str(value))]
    if not alike:
        return False
    for i, x in enumerate(NUMBER.findall(str(value))):
        known = [float(NUMBER.findall(t)[i]) for t in alike]
        if not measured and float(x) in known:
            continue
        if not measured:
            return False
        room = max(known) - min(known) + slack
        if not min(known) - room <= float(x) <= max(known) + room:
            return False
    return True


def load(folder):
    with open(os.path.join(folder, "steps.json"), encoding="utf-8") as f:
        text = f.read()
    return json.loads(text) if text.strip() else []


SILENCE = 10.0      # seconds; a pilot writes about every ship once a second


def blind(steps):
    """The first step after which a game had written nothing, or nothing for a while: what
    is known of it then is old. Runs from before this was kept only show the former."""
    for step in steps:
        for side in ("alpha", "beta"):
            s = step.get(side)
            if s and (s["state"] is None or (s.get("silent") or 0.0) > SILENCE):
                return f"{side} wrote nothing at '{step['what']}'"
    return None


def compare(one, two, more=()):
    """Compare two runs. With more runs of the first server, what differs among those does
    not count as a difference."""
    first, second = load(one), load(two)
    others = [load(x) for x in more]
    for steps, name in zip(others, more):
        if [p["what"] for p in steps] != [p["what"] for p in first]:
            print(f"NO COMPARISON: not the same steps in {name}")
            return 1
    if not first or [p["what"] for p in first] != [q["what"] for q in second]:
        print(f"NO COMPARISON: {len(first)} and {len(second)} steps, or not the same ones"
              f" ({one} | {two})")
        return 1
    for steps, name in zip((first, second, *others), (one, two, *more)):
        if blind(steps):
            print(f"NO COMPARISON: {blind(steps)} in {name}")
            return 1
    maps = [{s[x].get("map") for s in steps for x in ("alpha", "beta") if s.get(x)}
            for steps in (first, second, *others)]
    if any(m != maps[0] for m in maps) or len(maps[0] - {None}) > 1:
        print("NO COMPARISON: not the same map: "
              + " | ".join(",".join(sorted(map(str, m))) for m in maps))
        return 1
    if maps[0] == {None}:
        print("CAUTION: these runs did not record their map")
    wrong = scatter = 0
    for n, (p, q) in enumerate(zip(first, second)):
        lines = []
        same_server = [p] + [steps[n] for steps in others]
        noise = []

        def differs(side, key, get, slack=0.0):
            a, b = get(p, side).get(key), get(q, side).get(key)
            line = f"{side} sees {key}: {a} | {b}"
            known = [get(x, side)[key] for x in same_server if key in get(x, side)]
            known_all = len(known) == len(same_server)
            if others and known_all and b is not None and usual(
                    known, b, slack > 0 or key == "scores", slack):
                noise.append(line)
            else:
                lines.append(line)

        for side in ("alpha", "beta"):
            for run, step in (("first", p), ("second", q)):
                for error in (step.get(side) or {}).get("errors", []):
                    lines.append(f"{side}'s pilot failed in the {run}: {error}")
            if bool(p.get(side)) != bool(q.get(side)):
                lines.append(f"{side} was there in one only")
        for answer in sorted({p["answer"], q["answer"]}):
            # Two runs that both came to nothing are not a match.
            if answer not in ("failed", "no answer", "no ship") and \
                    not answer.startswith("never"):
                continue
            lines.append(f"the order was not carried out: {answer}")
        if "hurt" in p["look"]:
            for side in ("alpha", "beta"):
                a, b = health(p, side), health(q, side)
                for k in sorted(set(a) | set(b)):
                    if k not in a or k not in b or abs(a[k] - b[k]) > SLACK:
                        differs(side, k, health, SLACK)
        if p["answer"] != q["answer"]:
            lines.append(f"answer: {p['answer']} | {q['answer']}")
        for side in ("alpha", "beta"):
            a, b = seen(p, side), seen(q, side)
            for k in sorted(set(a) | set(b)):
                if a.get(k) != b.get(k):
                    differs(side, k, seen)
        wrong += bool(lines)
        scatter += bool(noise and not lines)
        print(("DIFFERS " if lines else "scatter " if noise else "same    ") + p["what"])
        for line in lines + ["(scatter) " + x for x in noise]:
            print("          " + line)
    print(f"{len(first)} steps, {wrong} differ"
          + (f", {scatter} within the scatter of {len(others) + 1} runs" if others else "")
          + f" ({one} | {two})")
    return wrong or len(first) != len(second)


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("lab", nargs="?")
    ap.add_argument("--launcher")
    ap.add_argument("--minimize", action="store_true",
                    help="keep the players' windows out of the way too")
    ap.add_argument("--own-clock", action="store_true",
                    help="let the games have Windows' own clocks (needs --launcher)")
    ap.add_argument("--port", type=int, default=PORT,
                    help="for tests side by side: each its own port and its own LAB")
    ap.add_argument("--lane", type=int, default=0, help="where its windows go: 0, 1, 2...")
    ap.add_argument("--bin", default=os.path.join(ROOT, "build"))
    ap.add_argument("--server", choices=("ours", "stock"), default="ours")
    ap.add_argument("--other", choices=("client", "bot"), default="client")
    ap.add_argument("--scene", choices=sorted(SCENES), default="controls")
    ap.add_argument("--copy", default="client", help="the copy of the game Alpha uses")
    ap.add_argument("--out")
    ap.add_argument("--compare", nargs=2, metavar="RESULTS")
    ap.add_argument("--scatter", nargs="+", default=[], metavar="RESULTS",
                    help="more runs on the first server: what differs among them is noise")
    a = ap.parse_args()
    if a.compare:
        return 1 if compare(*a.compare, a.scatter) else 0
    if not a.lab or not a.out:
        ap.error("LAB and --out are needed")
    run(a)
    return 0


if __name__ == "__main__":
    sys.exit(main())
