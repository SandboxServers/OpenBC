#!/usr/bin/env python3
"""What campaign.py counts from a run's logs: python tests/test_campaign.py"""
import argparse
import collections
import contextlib
import io
import base64
import json
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import threading  # noqa: E402

import campaign_events  # noqa: E402
import campaign_session  # noqa: E402
import compare_drawn  # noqa: E402
import compare_tracks  # noqa: E402
import long_run  # noqa: E402
import long_run_check  # noqa: E402
import stock_fight  # noqa: E402
import stock_lab  # noqa: E402
from campaign import (IN_A_ROW, Campaign, free, originals, rotation, rows, stats,  # noqa: E402
                      summary, take)


def line(t, *fields):
    return "\t".join(["1", str(t), *fields]) + "\n"


def added_up():
    head = "start\tpair\tscene\tspeed\tcode\t" + "\t".join(
        f"{s}_{k}" for s in ("stock", "ours")
        for k in ("rc", "within", "player_s", "joins", "world_s", "folder"))

    def pair(speed, ours_within):
        return "\t".join(["1", "p", "ram", speed, "c", "0", "", "1800", "2", "3.0", "here",
                          "0", ours_within, "3600", "2", "", "there"])
    with tempfile.TemporaryDirectory() as folder:
        path = os.path.join(folder, "campaign.tsv")
        with open(path, "w", encoding="utf-8") as f:
            f.write("\n".join([head, pair("1", ""), "# a day", pair("4", "False")]) + "\n")
        table = rows(path)
        os.mkdir(os.path.join(folder, "here"))
        found = originals(table, "ram", 1, "c", folder)
    said = summary(table)
    return (len(table) == 2 and found == [os.path.join(folder, "here")]
            and "c\t1\tstock\t1\t0\t0.50\t2\t0\t0\t0\t3\t6" in said
            and "c\t4\tours\t0\t1\t0.00\t0\t0\t0\t0\t0\t-" in said)


def not_looked_at():
    row = {"code": "c", "speed": "1"}
    for server in ("stock", "ours"):
        row.update({f"{server}_rc": "0", f"{server}_player_s": "3600",
                    f"{server}_world_s": "0", f"{server}_quantities": "blind:shields"})
    return any(line.startswith("c\t1\tours") and line.endswith("\t-")
               for line in summary([row]))


def seen_but_not_all_looked_at():
    row = {"code": "c", "speed": "1", "stock_rc": "1", "ours_rc": "0", "ours_player_s": "3600",
           "ours_world_s": "14.0", "ours_quantities": "place:14.0 blind:systems"}
    return any(line.startswith("c\t1\tours") and line.endswith("\t14\t-")
               for line in summary([row]))


def midnight():
    with tempfile.TemporaryDirectory() as folder:
        c = Campaign.__new__(Campaign)
        c.lock, c.table = threading.Lock(), os.path.join(folder, "campaign.tsv")
        c.day, c.day_bytes = "2000-01-01", 5
        t = threading.Thread(target=c.used, args=(7,), daemon=True)
        t.start()
        t.join(5)
        return not t.is_alive() and c.day_bytes == 7


def empty_list():
    with tempfile.TemporaryDirectory() as folder:
        return next(rotation(folder)) is None


def broken_record():
    with tempfile.TemporaryDirectory() as folder:
        for name in ("steps.json", "run.json"):
            with open(os.path.join(folder, name), "w", encoding="utf-8") as f:
                f.write("{")
        verdict, said = compare_drawn.grade([folder], folder + os.sep + ".")
        return verdict == compare_drawn.stock_controls.NO_COMPARISON and "cannot" in said


def one_campaign_a_lab():
    with tempfile.TemporaryDirectory() as root:
        for lab in (1, 2):
            os.makedirs(os.path.join(root, f"stock-lab{lab}", "client"))
        first = take(root, ["1"])
        try:
            take(root, ["2", "1"])
            refused = False
        except RuntimeError:
            refused = True
        take(root, ["2"])[0].close()        # and it kept nothing of the second's
        first[0].close()
        return refused


def a_taken_lab_waits():
    with tempfile.TemporaryDirectory() as lab:
        os.makedirs(os.path.join(lab, "client"))
        game = stock_lab.hold(os.path.join(lab, "client"))
        busy = free(lab)
        game.close()
        return not busy and free(lab)


def unfinished_pairs_stop_it():
    with tempfile.TemporaryDirectory() as folder:
        c = Campaign.__new__(Campaign)
        c.lock, c.table = threading.Lock(), os.path.join(folder, "campaign.tsv")
        c.a = type("A", (), {"shared": folder, "out": folder})()
        c.pairs, c.unfinished, c.halted, c.last = 0, 0, None, ""
        for i in range(IN_A_ROW - 1):
            c.ended(str(i), False)
        c.ended("good", True)
        for i in range(IN_A_ROW - 1):
            c.ended(str(i), False)
        early = c.halted
        c.ended("last", False)
        with open(os.path.join(folder, "campaign.state"), encoding="utf-8") as f:
            said = json.load(f)
        return early is None and bool(c.stopping()) and said["stopped"] == c.halted


def refused_left_out():
    with tempfile.TemporaryDirectory() as folder:
        path = os.path.join(folder, "campaign.tsv")
        with open(path, "w", encoding="utf-8") as f:
            f.write("start\tpair\n1\ta\n1\tb\n# refused\ta\n")
        return [r["pair"] for r in rows(path)] == ["b"]


def a_stop_ends_the_wait_without_flying():
    """Stopped while a lab is taken: nothing is flown over the games there."""
    import campaign as module

    class Args:
        farm, labs_root = None, "nowhere"

    who = Campaign.__new__(Campaign)
    who.a, who.stopping = Args(), lambda: "campaign.stop is there"
    flew = []
    real = module.free, module.subprocess.run
    module.free = lambda lab: False
    module.subprocess.run = lambda *a, **k: flew.append(a)
    try:
        who.fly(3, "ram", 1, "ours", "c1-ram")
        return False
    except RuntimeError as refusal:
        return "not flown" in str(refusal) and not flew
    finally:
        module.free, module.subprocess.run = real


def farm_needs_no_labs():
    """With --farm a flight's lab is its worker's: no lab of this PC is looked at."""
    import campaign as module

    class Args:
        farm, labs_root, shared = "state", "nowhere", "nowhere"

    flown, stops = [], iter([False, True])
    who = Campaign.__new__(Campaign)
    who.a, who.lock = Args(), threading.Lock()
    who.stopping = lambda: next(stops)
    who.room = lambda: True
    who.pair = lambda lab, scene: flown.append((lab, scene))
    real = module.free, module.time.sleep
    module.free, module.time.sleep = lambda lab: False, lambda _: None
    try:
        who.work(3, iter(["ram"]))
    finally:
        module.free, module.time.sleep = real
    return flown == [(3, "ram")]


def failed_start_gives_back_its_slot():
    """A long run's watcher whose game does not start leaves no fight slot taken."""
    with tempfile.TemporaryDirectory() as folder:
        with open(os.path.join(folder, "fightslots.py"), "w", encoding="utf-8") as f:
            f.write("held = []\n\ndef take(undrawn=False):\n    held.append(1)\n"
                    "    return 1\n\ndef give(slot):\n    held.remove(slot)\n")

        def fails(*_, **__):
            raise OSError("no game")

        kept, before, stock_lab.client = dict(os.environ), stock_lab.client, fails
        sys.modules.pop("fightslots", None)
        try:
            long_run.Watcher(argparse.Namespace(slots=folder, port=1, watch=folder, bin=folder,
                                                original=None),
                             lambda name: os.path.join(folder, name))
        except OSError:
            return sys.modules["fightslots"].held == []
        finally:
            stock_lab.client = before
            os.environ.clear()
            os.environ.update(kept)
            sys.path.remove(folder)
            sys.modules.pop("fightslots", None)
        return False


def breaking_off_is_at_full_speed():
    """An order to hold sends the full speed, whatever else might have been done."""
    class Chance:
        def __init__(self, what):
            self.what = what

        def choices(self, *_):
            return ["hold"]

        def random(self):
            return self.what

        def choice(self, of):
            return of[0]

        def randrange(self, start, stop=None, step=1):
            return start

        def randint(self, start, stop):
            return start

    class Game:
        acts = 0

        def order(self, **orders):
            self.given = orders

    watcher = long_run.Watcher.__new__(long_run.Watcher)
    watcher.game = Game()
    sent = []
    for cloaked, towing in ((False, 0), (True, 0)):
        for what in (0.05, 0.15, 0.3, 0.47, 0.9):
            watcher.cloaked, watcher.towing = cloaked, towing
            watcher.command(Chance(what), [])
            sent.append(watcher.game.given["act"].split(" ", 1)[1])
    if set(sent) != {"fly 100"}:
        return False
    # A tractor beam once wanted is pressed again, on whoever is nearest, then let go.
    class Attacks(Chance):
        def choices(self, of, weights):
            return ["attack"]

    watcher.cloaked, watcher.towing = False, 0
    watcher.command(Attacks(0.15), [])
    deeds = [watcher.game.given["act"]]
    for _ in range(long_run.TOW):
        watcher.command(Attacks(0.9), [])
        given = watcher.game.given
        if (given["do"], given["target"]) != ("attack", "nearest"):
            return False
        deeds.append(given["act"])
    deeds = [d.split(" ", 1)[1] for d in deeds]
    if deeds != ["tow 1"] * long_run.TOW + ["tow 0"] or watcher.towing:
        return False
    # In a siege the starbase stays the target, also when the tow is ordered from outside.
    watcher.siege, watcher.towing = True, long_run.TOW
    for _ in range(long_run.TOW):
        watcher.command(Attacks(0.9), [])
        if watcher.game.given["target"] != "Starbase":
            return False
    return True


def a_server_nobody_can_watch_is_not_called_frozen():
    long_ago, now = 0.0, stock_fight.FROZEN + 1.0
    return (stock_fight.stalled(True, now, long_ago)
            and not stock_fight.stalled(True, stock_fight.FROZEN, long_ago)
            and not stock_fight.stalled(False, 3600.0, long_ago))


def only_a_shut_in_machine_runs_without_the_launcher():
    """A route out, or routes that cannot be read, and the answer is no."""
    head = "Iface\tDestination\tGateway\n"
    with tempfile.TemporaryDirectory() as folder:
        def put(name, text):
            with open(os.path.join(folder, name), "w", encoding="ascii") as f:
                f.write(text)
            return os.path.join(folder, name)

        none, out = put("none", head), put("out", head + "eth0\t00000000\t0100000A\n")
        lo, far = put("lo", "0" * 32 + " 00 lo\n"), put("far", "0" * 32 + " 00 eth0\n")
        shut = stock_fight.shut_in
        return (shut(none, lo) and not shut(out, lo) and not shut(none, far)
                and not shut(os.path.join(folder, "missing"), lo))


def every_stay_has_a_name_of_its_own():
    """A captain and the second client come back under their names and ship numbers."""
    begun = {1: [1000, 5000], "second": [2000, 6000]}
    name = long_run_check.stay_name
    return (name("Cap1", 1500, begun) != name("Cap1", 5500, begun)
            and name("Second", 2500, begun) != name("Second", 6500, begun)
            and name("Second1", 6500, begun) == name("Second", 6500, begun)
            and name("Watcher", 6500, begun) == "Watcher"
            and name("Second", 6500, {}) == "Second")


def a_leavers_ship_blowing_up_is_no_death():
    def row(t, *fields):
        return "\t".join(["1", str(t), *fields])

    def ship(t, name, number, dead):
        return row(t, "ship", name, number, "2", *["0"] * 7, "*", dead, "0 1 0")

    count = campaign_events.Count()
    count.client([
        row(10, "players", "2:Cap1,3:Cap2"),
        row(10, "size", "Cap1", "100", "2.0"), row(10, "size", "Cap2", "200", "2.0"),
        ship(10, "Cap1", "100", "0"), ship(10, "Cap2", "200", "0"),
        ship(20, "Cap1", "100", "1"),                   # shot down
        row(22, "players", "3:Cap2"),                   # Cap1 leaves
        row(30, "players", "3:Cap2,4:Cap1"),
        row(30, "size", "Cap1", "101", "5.0"), ship(31, "Cap1", "101", "0"),
        row(40, "players", "3:Cap2"),
        ship(40, "Cap1", "101", "1"),                   # the leaver's ship, not a death
    ])
    n = count.n
    return (n["deaths"], n["new_class"], n["seat_reused"], n["join_burning"]) == (1, 1, 1, 0)


def a_burning_wreck_is_no_damage():
    """The track tells a wreck's rows: they are no hit and no hull lost by the living."""
    def row(kind, hull, detail):
        return "\t".join(("1", "server", kind, "0x3FFFFFFF", "Cap0", "Akira", "0", "0", "0",
                          "0", hull, "-", "-", detail))
    told = [row("spawn", "100", "-"), row("ship", "80", "-"), row("death", "10", "-"),
            row("ship", "5", "wreck"), row("ship", "0", "wreck")]
    tally = long_run.Tally()
    tally.hour = collections.Counter()
    for one in told:
        tally.track(one + "\n")
    heads = ("wall_ms source kind ship_id name class x y z speed hull shields subsystems "
             "detail").split()
    kept = compare_tracks.by_ship([dict(zip(heads, one.split("\t"))) for one in told])
    return (tally.ships["Akira"]["hull lost, percent of one"] == 20
            and [r["kind"] for r in kept["0x3FFFFFFF"]] == ["ship", "death"])


def a_slow_repair_is_seen():
    def row(t, *fields):
        return "\t".join(["1", str(100 + t), *fields])

    count = campaign_events.Count()
    count.client([row(0, "ship", "Cap1", "100", "2", *["0"] * 7, "*", "0", "0 1 0"),
                  row(0, "gear", "Cap1", "tractor=1/1 target=Cap2")]
                 + [row(t, "parts", "100", "1", f"*|{40 + 0.3 * t:.2f},*|") for t in range(9)]
                 + [row(9, "gear", "Cap1", "tractor=1/0")])
    ok = count.n["repairs"] == 1 and count.n["tow_repair"] == 1
    # up to whole ("*") is a repair too, and a look may come in several rows
    count = campaign_events.Count()
    count.client([row(0, "ship", "Cap1", "100", "2", *["0"] * 7, "*", "0", "0 1 0")]
                 + [row(t, "parts", "100", last, text) for t, value in ((0, "98.00"), (1, "*"))
                    for last, text in (("0", "*,*|"), ("0", f"{value}|"), ("1", "*|"))])
    return ok and count.n["repairs"] == 1


def a_new_tow_target_and_an_early_score_are_seen():
    def row(t, *fields):
        return "\t".join(["1", str(t), *fields])

    count = campaign_events.Count()
    count.client([row(0, "ship", "Cap1", "100", "2", *["0"] * 7, "*", "0", "0 1 0"),
                  row(0, "ship", "Cap3", "300", "4", *["0"] * 7, "*", "0", "0 1 0"),
                  row(1, "gear", "Cap3", "tractor=1/1 target=Cap2"),
                  row(2, "gear", "Cap3", "tractor=1/1 target=Cap1"),
                  row(3, "parts", "100", "1", "50.00|"), row(4, "parts", "100", "1", "60.00|"),
                  row(5, "gear", "Cap3", "tractor=1/0")])
    tow = count.n["tow_repair"]
    count = campaign_events.Count()     # the score comes back a line before the player does
    count.client([row(0, "players", "2:Cap1,3:Cap2"), row(1, "players", "2:Cap1"),
                  row(9, "scores", "3:1 3:0 3:5 "), row(9, "players", "2:Cap1,3:Cap2")])
    return tow == 1 and count.n["score_back"] == 1


def a_battery_is_run_empty_under_the_cloak():
    class Game:
        acts, said, deeds = 0, None, []

        def last(self, kind):
            return self.said

        def order(self, **orders):
            deed = orders["act"].split(" ", 1)[1]
            self.deeds.append(deed)
            self.said = ["0", "0", "act", deed,
                         "75000 784" if len(self.deeds) == 14 else "75000 16471"
                         if deed == "battery" else "done"]

    class Chance:
        what = 0.99

        def random(self):
            return self.what

        def choice(self, of):
            return of[0]

        def choices(self, of, weights):
            return ["attack"]

        def randrange(self, start, stop=None, step=1):
            return start

        def randint(self, start, stop):
            return start

    watcher = long_run.Watcher.__new__(long_run.Watcher)
    watcher.game, watcher.cloaked, watcher.towing = Game(), False, 0
    for _ in range(14):
        watcher.command(Chance(), [])
        Chance.what = 0.9                   # an ordinary order from then on
    watcher.command(Chance(), [])           # it has seen the battery empty
    count = campaign_events.Count()
    count.second(["\t".join(["1", "1", "act", "cloak 1", "done"]),
                  "\t".join(["2", "2", "act", "battery", "75000 0"])])
    deeds = watcher.game.deeds
    return ("cloak 1" in deeds and deeds[13] == "battery" and not watcher.soak
            and count.n["emptied"] == 1)


def a_report_that_cannot_be_copied_still_gives_the_seat_back():
    given = []
    watcher = long_run.Watcher.__new__(long_run.Watcher)
    watcher.game = argparse.Namespace(__exit__=lambda *_: None)
    watcher.slot = (argparse.Namespace(give=given.append), 3)

    def refused():
        raise PermissionError("the report is locked")

    watcher.keep_report = refused
    try:
        watcher.leave()
    except PermissionError:
        pass
    return given == [3] and watcher.slot is None


def a_siege_captain_fires_all_it_has_and_no_limit_is_minus_one():
    a = argparse.Namespace(siege=True, seed=1, finish=False)
    attacker = long_run.captain_flying(a, 0, 1)
    fourth = long_run.captain_flying(a, 3, 1)          # nobody defends in a siege
    a.siege = False
    return (attacker[-2:] == ("--weapons", "full") and "Starbase" in attacker
            and "Starbase" in fourth and long_run.captain_flying(a, 3, 1)[0] == "--mind"
            and (long_run.round_limit(0), long_run.round_limit(10)) == ("-1", "10"))


SHIPS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data",
                     "vanilla-1.1", "ships")


def filled_cells(packed):
    """The filled cells of a layer of hull.json: see packed() in tools/nif.py."""
    cell, run, shift, filled = 0, 0, 0, False
    for byte in base64.b64decode(packed + "=" * (-len(packed) % 4)):
        run |= (byte & 127) << shift
        shift += 7
        if byte < 128:
            if filled:
                yield from range(cell, cell + run)
            cell, run, shift, filled = cell + run, 0, 0, not filled


def station_reach():
    """How far the corner of a filled cell of the starbase's hull is from its origin."""
    import math
    with open(os.path.join(SHIPS, "fedstarbase", "hull.json"), encoding="utf-8") as f:
        hull = json.load(f)
    low, cells = hull["low"], hull["cells"]
    size = [(hull["high"][i] - low[i]) / cells[i] for i in range(3)]
    far = 0.0
    for z, packed in enumerate(hull["runs"]):
        for cell in filled_cells(packed):
            at = (cell % cells[0], cell // cells[0], z)
            far = max(far, math.hypot(*(max(abs(low[i] + at[i] * size[i]),
                                            abs(low[i] + (at[i] + 1) * size[i]))
                                        for i in range(3))))
    return far


def widest_ship():
    widest = 0.0
    for name in os.listdir(SHIPS):
        with open(os.path.join(SHIPS, name, "ship.json"), encoding="utf-8") as f:
            ship = json.load(f)
        if ship.get("flyable", True):        # not the starbase and the stations
            widest = max(widest, ship.get("radius", 0.0))
    return widest


def captains_start_clear_of_the_starbase():
    """Beyond all of the station's hull and a ship's radius, apart from each other, wherever
    it stands, and about the newest place a client has said."""
    import math
    import random
    chance, clear = random.Random(3), station_reach() + widest_ship()
    if long_run.STATION_CLEAR < clear + 5:
        return False
    for siege in (False, True):
        for _ in range(50):
            station = tuple(chance.uniform(-390, 390) for _ in range(3))
            places = [long_run.station_start(station, i, siege, chance) for i in range(8)]
            if any(math.dist(station, p) < clear for p in places):
                return False
            if not siege and any(math.dist(p, q) < 30 for i, p in enumerate(places)
                                 for q in places[i + 1:]):
                return False
    with tempfile.TemporaryDirectory() as folder:
        log = os.path.join(folder, "watcher.log")
        with open(log, "w", encoding="utf-8") as f:
            for at in ("100", "-200"):      # it stands elsewhere after a restart
                f.write("\t".join(["1", "1", "ship", "Starbase", "5", "3", at, "0", "0",
                                   "0"]) + "\n")
        return long_run.base_seen(log) == (-200.0, 0.0, 0.0)


def a_break_in_the_wait_for_a_held_watcher_still_closes():
    """Ctrl+C while a hung watcher is kept ends the wait; all is closed all the same."""
    closed = []

    class Held:
        def leave(self):
            closed.append("held")

    def interrupt(_):
        raise KeyboardInterrupt

    sleep, long_run.time.sleep = long_run.time.sleep, interrupt
    try:
        long_run.end_run(Held(), long_run.time.time() + 60, "no such file",
                         [lambda: closed.append("server")])
    except KeyboardInterrupt:
        return closed == ["held", "server"]
    finally:
        long_run.time.sleep = sleep
    return False


def a_change_of_sides_is_seen():
    def row(t, *fields):
        return "\t".join(["1", str(t), *fields])

    def scores(t, teams):
        return row(t, "scores", " ".join(["2:0", "2:0", "2:0", teams]))

    count = campaign_events.Count()
    count.client([row(1, "players", "2:Second"), scores(1, "2:0"), row(2, "players", "1:Unknown"),
                  row(30, "players", "3:Second"), scores(31, "2:0,3:1"), scores(32, "2:0,3:1")])
    return count.n["team_changes"] == 1


def a_seat_that_never_got_in_is_seen():
    class Done:
        def poll(self):
            return 1

    with tempfile.TemporaryDirectory() as folder:
        said = os.path.join(folder, "seat.out")
        with open(said, "w", encoding="ascii") as f:
            f.write("Cap8: refused\n")
        refused = long_run.in_game(Done(), said)
        with open(said, "a", encoding="ascii") as f:
            f.write("Cap8: in game\n")
        return not refused and long_run.in_game(Done(), said)


def a_cut_score_line_is_read_from_its_tables():
    def row(t, *fields):
        return "\t".join(["1", str(t), *fields])

    def scores(t, team):
        return [row(t, "table", "0", "2:0,"), row(t, "table", "1", "2:0,"),
                row(t, "table", "2", "2:0,"), row(t, "table", "3", "1:0,"),
                row(t, "table", "3", team + ","), row(t, "scores", "2:0 2:0 2")]

    count = campaign_events.Count()
    count.client([row(1, "players", "2:Second"), *scores(1, "2:0"), *scores(2, "2:1")])
    return count.n["team_changes"] == 1


def every_kind_of_session_comes_up_and_pairs():
    host = "somebody"
    seen, pairs = set(), {}
    for session in range(72):
        hours, server = campaign_session.plan(host, session)
        mission, seed = campaign_session.kind(host, session)
        seen.add((hours, server, mission))
        pairs.setdefault((seed, mission, hours), []).append(server)
    games = [campaign_session.kind(host, s)[0] for s in range(72)]
    return (len(seen) == 2 * 4 and {h for h, *_ in seen} == {3}
            and all(sorted(p) == ["original", "ours", "ours"] for p in pairs.values())
            and [games.count(f"Mission{n}") for n in (1, 2, 3, 5)] == [45, 9, 9, 9])


def half_the_sessions_captains_finish():
    """About half of a host's sessions, on both servers, and the captains are told so."""
    said = collections.Counter()
    for session in range(72):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            campaign_session.main(["--host", "somebody", "--session", str(session), "--plan"])
        facts = json.loads(out.getvalue())
        said[facts["server"], facts["captains finish"]] += 1
    a = long_run.parser().parse_args(["--bin", "b", "--out", "o", "--finish"])
    return (len(said) == 4 and 24 <= said["ours", True] + said["original", True] <= 48
            and long_run.captain_flying(a, 1, 2)[-1] == "--finish")


def half_of_ours_have_the_servers_captains():
    said = collections.Counter()
    for session in range(72):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            campaign_session.main(["--host", "somebody", "--session", str(session), "--plan"])
        facts = json.loads(out.getvalue())
        said[facts["server"], facts["server captains"] > 0] += 1
    named = collections.Counter()
    for session in range(72):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            campaign_session.main(["--host", "somebody", "--session", str(session), "--plan"])
        facts = json.loads(out.getvalue())
        named[facts["server"], facts["named shots after"]] += 1
        if bool(facts["server captains"]) != facts["seating"].startswith("server captains"):
            return False
    if named["original", 2000] or not 16 <= named["ours", 2000] <= 32:
        return False
    a = long_run.parser().parse_args(["--bin", "b", "--out", "o", "--server-captains", "4"])
    return (not said["original", True] and 16 <= said["ours", True] <= 32
            and a.server_captains == 4)


def the_draws_hang_on_nothing_else():
    """Every one of the eight ways to fall comes up among one host's sessions."""
    for host in ("somebody", "alpha", "shed", "attic"):
        seen = {tuple(campaign_session.coin(what, host, s)
                      for what in ("finish", "captains", "named")) for s in range(72)}
        if len(seen) != 8:
            return False
    return True


def a_watcher_turned_away_comes_again_three_times():
    with tempfile.TemporaryDirectory() as out:
        said = {"told": ["3", "1.0", "told", "Disconnected: Too many players."]}
        watcher = long_run.Watcher.__new__(long_run.Watcher)
        watcher.log = os.path.join(out, "watcher2.log")
        watcher.game = argparse.Namespace(last=lambda kind: said.get(kind))
        full = watcher.refused()
        table = os.path.join(out, "refused.tsv")
        due = [long_run.turned_away(table, watcher, n, 100.0) for n in range(4)]
        got = campaign_session.refused(out)
        said["told"] = ["4", "2.0", "told", "Disconnected."]
        return (full and not watcher.refused() and due == [150.0] * 3 + [float("inf")]
                and [x["in a row"] for x in got] == ["1", "2", "3", "4"]
                and campaign_session.lost(out) == [])


def a_lost_games_last_word_is_kept():
    with tempfile.TemporaryDirectory() as out:
        said = [["1", "100.5", "message", "7"]]
        player = argparse.Namespace(
            log=os.path.join(out, "watcher.log"),
            game=argparse.Namespace(last=lambda kind: said[-1] if said else None))
        table = os.path.join(out, "lost.tsv")
        word = long_run.note_lost(table, "watcher", player)
        said.clear()
        long_run.note_lost(table, "second", player)
        got = campaign_session.lost(out)
        return (word == "100.5" and [(x["who"], x["log"], x["last word"]) for x in got] ==
                [("watcher", "watcher.log", "100.5"), ("second", "watcher.log", "-")]
                and float(got[0]["noticed"]) > 0)


def shots_shown_are_counted_a_client():
    with tempfile.TemporaryDirectory() as out:
        with open(os.path.join(out, "watcher.log"), "w", encoding="latin-1") as f:
            f.write(line(1, "message", "25") + line(2, "message", "26") +
                    line(3, "message", "26") + line(4, "message", "7") + line(5, "message", "2"))
        return campaign_session.shots(out) == {
            "watcher.log": {"torpedoes": 1, "torpedoes as objects": 1, "beams": 2}}


def main():
    with tempfile.TemporaryDirectory() as folder:
        def write(name, text):
            with open(os.path.join(folder, name), "w", encoding="latin-1") as f:
                f.write(text)
        write("alpha.log", line(10, "state", "flying") + line(10, "ship", "Alpha", "7") +
              line(11, "players", "2:Alpha,3:Beta") + line(12, "players", "2:Alpha") +
              line(13, "players", "2:Alpha,4:Beta") + line(14, "players", "2:Alpha") +
              line(70, "ship", "Beta", "9"))
        write("beta.log", line(20, "state", "flying") + line(20, "ship", "Beta", "9") +
              line(50, "ship", "Beta", "9"))
        write("beta2.log", line(30, "state", "started"))    # never got in
        write("server.log", line(0, "ship", "Gamma", "1"))  # not a player
        write("steps.json", json.dumps([{"what": "leave Beta"}, {"what": "hold"}]))
        got = stats(folder)
        # Beta goes twice and is told to once: a crowd of others excuses nothing
        write("steps.json", json.dumps([{"what": "leave Beta"}, {"what": "crowd 2 120"}]))
        others = stats(folder)["dropped"]
        write("steps.json", json.dumps(
            [{"what": "leave Beta"},
             {"what": "crowd 1 120 galaxy 0,0,0 0 Beta 127.0.0.3"}]))
        crowded = stats(folder)["dropped"]
    want = {"player_s": 90, "joins": 3, "failed": 1, "ships": 2, "dropped": 1}
    assert others == 1 and crowded == 0, (others, crowded)
    print("ok  " if got == want else f"FAIL {got}", "players, joins, ships and drops")
    table = added_up()
    print("ok  " if table else "FAIL", "the table is added up, and its runs of the original found")
    more = [("unchecked quantities are no agreement", not_looked_at()),
            ("what differed counts, whatever was not looked at", seen_but_not_all_looked_at()),
            ("midnight does not stand it still", midnight()),
            ("an empty scene list yields nothing", empty_list()),
            ("a broken record is no comparison", broken_record()),
            ("one campaign to a lab", one_campaign_a_lab()),
            ("a lab with a game running is waited for", a_taken_lab_waits()),
            ("pairs that do not finish stop it", unfinished_pairs_stop_it()),
            ("refused pairs are left out", refused_left_out()),
            ("with --farm no lab of this PC is looked at", farm_needs_no_labs()),
            ("a stop while a lab is taken flies nothing", a_stop_ends_the_wait_without_flying()),
            ("a client that fails to start gives its fight slot back",
             failed_start_gives_back_its_slot()),
            ("breaking off is at full speed", breaking_off_is_at_full_speed()),
            ("no launcher only where nothing gets out",
             only_a_shut_in_machine_runs_without_the_launcher()),
            ("every stay has a name of its own", every_stay_has_a_name_of_its_own()),
            ("no freeze watch without the launcher",
             a_server_nobody_can_watch_is_not_called_frozen()),
            ("a leaver's ship is no death", a_leavers_ship_blowing_up_is_no_death()),
            ("a burning wreck is no damage", a_burning_wreck_is_no_damage()),
            ("a slow repair is seen", a_slow_repair_is_seen()),
            ("a new tow target and an early score are seen",
             a_new_tow_target_and_an_early_score_are_seen()),
            ("a battery is run empty", a_battery_is_run_empty_under_the_cloak()),
            ("captains start clear of the starbase",
             captains_start_clear_of_the_starbase()),
            ("a change of sides is seen", a_change_of_sides_is_seen()),
            ("a break in the wait for a held watcher closes all",
             a_break_in_the_wait_for_a_held_watcher_still_closes()),
            ("a siege fires all it has, and no limit is -1",
             a_siege_captain_fires_all_it_has_and_no_limit_is_minus_one()),
            ("a report that cannot be copied still gives the seat back",
             a_report_that_cannot_be_copied_still_gives_the_seat_back()),
            ("a seat that never got in", a_seat_that_never_got_in_is_seen()),
            ("a cut score line is read from its tables", a_cut_score_line_is_read_from_its_tables()),
            ("every kind of session comes up", every_kind_of_session_comes_up_and_pairs()),
            ("half the sessions' captains finish", half_the_sessions_captains_finish()),
            ("half of ours have the server's captains", half_of_ours_have_the_servers_captains()),
            ("a lost game's last word is kept", a_lost_games_last_word_is_kept()),
            ("a watcher turned away comes again three times",
             a_watcher_turned_away_comes_again_three_times()),
            ("the draws hang on nothing else", the_draws_hang_on_nothing_else()),
            ("shots shown are counted", shots_shown_are_counted_a_client())]
    for name, ok in more:
        print("ok  " if ok else "FAIL", name)
    passed = (got == want) + table + sum(ok for _, ok in more)
    print(f"{passed}/{2 + len(more)} passed")
    return 0 if passed == 2 + len(more) else 1


if __name__ == "__main__":
    sys.exit(main())
