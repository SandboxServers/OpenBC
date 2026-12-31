#!/usr/bin/env python3
"""Each kind of message in paired recordings, field by field, the original's against ours.

    python tools/message_compare.py ROOT... --out REPORT.md [--code 03 --code 36 ...]

ROOT is searched for runs made with --tap. Two runs are a pair when their folders differ
only in -stock- and -ours-. For every step of a pair and every kind of message it compares
who sent it, who got it (the sender's own echo included), reliably or not, and every
field, with object and player numbers put as who they belong to. Fields that are
measurements (places, times, headings) are not compared here; counts are.

The same comparison of the original's runs with each other, for scenes flown more than
once, says how much differs by itself: a kind is only suspect where ours differs more
often than that.
"""
import argparse
import collections
import datetime
import glob
import hashlib
import inspect
import itertools
import json
import multiprocessing
import os
import pickle
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import wire_view                                            # noqa: E402

FIRST_SHIP, SHIPS_APART = 0x3FFFFFFF, 0x40000
NAMES = {
    0x02: "ObjectCreate", 0x03: "ObjCreateTeam", 0x04: "BootPlayer", 0x06: "PythonEvent",
    0x07: "StartFiring", 0x08: "StopFiring", 0x09: "StopFiringAtTarget", 0x0A: "SubsysStatus",
    0x0B: "AddToRepairList", 0x0C: "ClientEvent", 0x0D: "PythonEvent2", 0x0E: "StartCloak",
    0x0F: "StopCloak", 0x10: "StartWarp", 0x11: "RepairPriority", 0x12: "PhaserLevel",
    0x13: "HostMsg", 0x14: "DestroyObject", 0x15: "CollisionEffect",
    0x16: "UICollisionSetting", 0x19: "TorpedoFire", 0x1A: "BeamFire", 0x1B: "TorpTypeChange",
    0x1C: "StateUpdate", 0x1D: "ObjNotFound", 0x1E: "RequestObject", 0x1F: "EnterSet",
    0x29: "Explosion", 0x2A: "NewPlayerInGame", 0x2C: "Chat", 0x2D: "TeamChat",
    0x35: "MissionInit", 0x36: "ScoreChange", 0x37: "Score", 0x38: "EndGame",
    0x39: "Restart", 0x3F: "ScoreInit", 0x40: "TeamScore", 0x41: "TeamChoice"}
ENVELOPE = (0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12,
            0x1B)


class Who:
    """Whose an object or a player number is, learnt from the ships a run makes."""

    def __init__(self):
        self.ships, self.players = {}, {0: "-"}

    def learn(self, body):
        at = 2 if body[0] == 0x02 else 3
        if len(body) < at + 45 or struct.unpack_from("<i", body, at)[0] != 0x8008:
            return
        ship = struct.unpack_from("<i", body, at + 4)[0]
        name_at = at + 9 + 35
        name = body[name_at + 1:name_at + 1 + body[name_at]].decode("latin-1")
        self.ships[ship] = name
        if body[0] == 0x03:
            self.players[body[2]] = name

    def obj(self, number):
        if number in (0, -1):
            return str(number)
        for part in range(0x100):               # a system's number is its ship's and a part
            name = self.ships.get(number - part)
            if name is not None:
                return f"{name}'s ship" + (f" part {part}" if part else "")
        slot = (number - FIRST_SHIP) // SHIPS_APART
        owner = next((n for s, n in self.ships.items()
                      if (s - FIRST_SHIP) // SHIPS_APART == slot), f"seat {slot}")
        return f"an object of {owner}"

    def player(self, number):
        return self.players.get(number, f"player {number}")


def fields(body, who):
    """What a message says, as text, without the measurements."""
    code = body[0]
    i32 = lambda at: struct.unpack_from("<i", body, at)[0]      # noqa: E731
    if code in (0x02, 0x03):
        at = 2 if code == 0x02 else 3
        kind, number = i32(at), i32(at + 4)
        head = f"class {kind:#x} {who.obj(number)} species {body[at + 8]}"
        if code == 0x03:
            head = f"seat {body[1]} {head}"
        if kind != 0x8008:
            return head
        name_at = at + 9 + 35
        set_at = name_at + 1 + body[name_at]
        systems = set_at + 1 + body[set_at]
        return (f"{head} name {body[name_at + 1:set_at].decode('latin-1')} in "
                f"{body[set_at + 1:systems].decode('latin-1')} systems {body[systems:].hex()}")
    if code in ENVELOPE and len(body) >= 17:
        kind, event = i32(1), i32(5) & 0xFFFFFFFF
        text = f"class {kind:#x} event {event:#x} from {who.obj(i32(9))} to {who.obj(i32(13))}"
        rest = body[17:]
        if kind == 0x010C and len(rest) >= 4:
            return f"{text} about {who.obj(i32(17))}"
        if kind == 0x8129 and len(rest) >= 4:
            return f"{text} by {who.player(i32(17))}"
        if kind == 0x8128 and len(rest) >= 4:
            return f"{text} at {who.obj(i32(17))}"
        return f"{text} {rest.hex()}".rstrip()
    if code in (0x14, 0x1D, 0x1E) and len(body) >= 5:
        return who.obj(i32(1))
    if code == 0x29 and len(body) >= 5:
        return f"{who.obj(i32(1))} ({len(body)} bytes)"
    if code == 0x1C and len(body) >= 10:
        return f"{who.obj(i32(1))}"
    if code == 0x35:
        timed = body[3] != 255
        return (f"players {body[1]} system {body[2]} minutes {body[3]} "
                f"limit {body[8 if timed else 4]}")
    if code in (0x37, 0x3F) and len(body) >= 17:
        team = f" team {body[17]}" if code == 0x3F and len(body) > 17 else ""
        return f"{who.player(i32(1))} kills {i32(5)} deaths {i32(9)} score {i32(13)}{team}"
    if code == 0x40 and len(body) >= 10:
        return f"team {body[1]} kills {i32(2)} score {i32(6)}"
    if code == 0x36 and len(body) >= 5:
        killer, at = i32(1), 5
        text = f"killer {who.player(killer)}"
        if killer:
            text += f" kills {i32(at)} score {i32(at + 4)}"
            at += 8
        text += f" victim {who.player(i32(at))} deaths {i32(at + 4)}"
        for n in range(body[at + 8]):
            extra = at + 9 + 8 * n
            text += f", {who.player(i32(extra))} {i32(extra + 4)}"
        return text
    if code == 0x41 and len(body) >= 6:
        return f"{who.player(i32(1))} team {body[5]}"
    if code in (0x19, 0x1A, 0x15):
        return f"{len(body)} bytes"
    return body[1:].hex()


Said = collections.namedtuple("Said", "way player reliable text")

# The checks of docs/validation/checks.csv that a kind of message answers.
CHECKS = {0x02: "CREATE_OBJECT", 0x03: "CREATE_PLAYER_OBJECT", 0x06: "HOST_EVENT",
          0x09: "STOP_FIRING_AT_TARGET", 0x0A: "SUBSYSTEM_STATE_CHANGED",
          0x0D: "CHANGED_TARGET", 0x10: "START_WARP", 0x13: "SELF_DESTRUCT_REQUEST",
          0x14: "DELETE_OBJECT_FROM_GAME", 0x15: "CLIENT_COLLISION", 0x16: "COLLISION_ENABLED",
          0x1C: "SHIP_UPDATE", 0x1E: "SEND_OBJECT", 0x1F: "VERIFY_EXITED_WARP",
          0x29: "DAMAGE_VOLUME", 0x2A: "CLIENT_READY"}


def check_ids(code):
    sent = f"TX-0x{code:02X}" if code < 0x2C or code >= 0x36 else ""
    got = f"RX-{CHECKS[code]}" if code in CHECKS else ""
    return " ".join(x for x in (sent, got) if x)


ORDER = -1      # not a kind of message: where each player's first of each kind came


def read(run):
    """[(step, {code: Counter of Said})] of one run."""
    with open(os.path.join(run, "steps.json"), encoding="utf-8") as f:
        steps = json.load(f)
    messages = [m for m in wire_view.messages(os.path.join(run, "wire.tsv")) if m[4]]
    addresses = sorted({m[2] for m in messages}, key=lambda a: int(a.rsplit(".", 1)[1]))
    names = dict(zip(addresses, ("Alpha", "Beta", "Gamma")))
    who = Who()
    for m in messages:
        if m[4][0] in (0x02, 0x03):
            who.learn(m[4])
    out = []
    for step in steps:
        seen = collections.defaultdict(collections.Counter)
        for when, way, player, reliable, body in messages:
            if step["began"] <= when < step["ended"]:
                if body[0] == 0x06 and body[5:9] == bytes.fromhex("15008000"):
                    continue    # ours alone, on purpose: the combat music begins again (DIFF-17)
                if way == "S>C" and body[0] != 0x1C:
                    first = Said(way, names.get(player, "another"), True, str(body[0]))
                    if first not in seen[ORDER]:
                        seen[ORDER][first] = len(seen[ORDER]) + 1
                try:
                    text = fields(body, who)
                except (IndexError, struct.error):
                    text = "unreadable " + body.hex()
                seen[body[0]][Said(way, names.get(player, "another"), reliable, text)] += 1
        out.append((step["what"], seen))
    return out


def turned_round(a, b):
    """{(receiver, kind, kind): (steps with both on both sides, steps where the one that
    came first is the other)}."""
    result = {}
    for (_, one), (_, two) in zip(a, b):
        x, y = one.get(ORDER, {}), two.get(ORDER, {})
        for first, second in itertools.combinations(
                sorted(set(x) & set(y), key=lambda s: (s.player, int(s.text))), 2):
            if first.player != second.player:
                continue
            row = result.setdefault((first.player, int(first.text), int(second.text)), [0, 0])
            row[0] += 1
            row[1] += (x[first] < x[second]) != (y[first] < y[second])
    return result


def compare(a, b):
    """{code: (steps seen in, steps whose kinds differ, steps whose counts differ,
    an example)} of two runs of one scene."""
    result = {}

    def near(run, at, code):
        """What was said in a step or one beside it: a message on the edge of a step
        falls now on this side of it, now on that."""
        return set().union(*(run[i][1].get(code, {}) for i in (at - 1, at, at + 1)
                             if 0 <= i < len(run)))

    for at, ((what, one), (_, two)) in enumerate(zip(a, b)):
        for code in (set(one) | set(two)) - {ORDER}:
            x, y = one.get(code, {}), two.get(code, {})
            row = result.setdefault(code, [0, 0, 0, None])
            row[0] += 1
            only_a, only_b = set(x) - near(b, at, code), set(y) - near(a, at, code)
            if only_a or only_b:
                row[1] += 1
                if row[3] is None:
                    row[3] = (what, sorted(only_a)[:2], sorted(only_b)[:2])
            elif x != y:
                row[2] += 1
    return result


def find(roots):
    """{scene: {server: [run folders]}} of the runs with packets."""
    scenes = collections.defaultdict(lambda: collections.defaultdict(list))
    for root in roots:
        for wire in glob.glob(os.path.join(root, "**", "wire.tsv"), recursive=True):
            run = os.path.dirname(wire).replace("\\", "/")
            try:
                with open(run + "/run.json", encoding="utf-8") as f:
                    about = json.load(f)
                if os.path.exists(run + "/steps.json"):
                    scenes[about["scene"]][about["server"]].append(run)
            except (OSError, ValueError, KeyError):
                continue
    return scenes


def pairs(servers):
    ours = {r.rsplit("/", 1)[1]: r for r in servers.get("ours", ())}
    for stock in sorted(servers.get("stock", ())):
        other = ours.get(stock.rsplit("/", 1)[1].replace("-stock-", "-ours-"))
        if other:
            yield stock, other


def total(into, result, run):
    for code, (seen, kinds, counts, example) in result.items():
        row = into.setdefault(code, [0, 0, 0, 0, None])
        row[0] += 1
        row[1] += seen
        row[2] += kinds
        row[3] += counts
        if example and row[4] is None:
            row[4] = (run,) + example


def order_report(against, control, out):
    out.write("\n## Order within a step\n\nWhich of two kinds of message a player got first. "
              "Listed where ours turns it round in more than a quarter of at least four steps, "
              "and more often than the original does against itself.\n\n"
              "| got by | these two | ours | the original with itself |\n|---|---|---|---|\n")
    found = 0
    for key, (steps, turned) in sorted(against.items()):
        base = control.get(key, [0, 0])
        share = turned / steps
        if steps < 4 or share <= 0.25 or (base[0] and share <= base[1] / base[0] + 0.1):
            continue
        found += 1
        out.write(f"| {key[0]} | {NAMES.get(key[1], hex(key[1]))}, {NAMES.get(key[2], hex(key[2]))} "
                  f"| {turned}/{steps} | {base[1]}/{base[0]} |\n")
    if not found:
        out.write("| - | none | | |\n")


def report(against, control, out, codes):
    def rate(row):
        return f"{row[2]}/{row[1]} ({100 * row[2] / row[1]:.0f}%)" if row and row[1] else "-"
    out.write("# Messages, the original's recordings against ours\n\n"
              "A step 'differs' when something was sent, or got, on one side that the other "
              "had not at all, in that step or beside it (sender, receiver, reliability or a field)."
              "\n\n"
              "| code | name | checks | pairs | steps differing, ours | the original with "
              "itself | only counts differ, ours |\n|---|---|---|---|---|---|---|\n")
    wanted = codes or sorted(set(NAMES) - {0x1C, 0x2C, 0x2D})
    for code in wanted:
        row, base = against.get(code), control.get(code)
        if not row:
            out.write(f"| 0x{code:02X} | {NAMES.get(code, '?')} | {check_ids(code)} | never seen "
                      "| | | |\n")
            continue
        out.write(f"| 0x{code:02X} | {NAMES.get(code, '?')} | {check_ids(code)} | {row[0]} | "
                  f"{rate(row)} | {rate(base)} | {row[3]} |\n")
    out.write("\n## A first difference of each kind\n")
    for code in wanted:
        row = against.get(code)
        if not row or not row[4]:
            continue
        run, step, stock, ours = row[4]
        out.write(f"\n### 0x{code:02X} {NAMES.get(code, '?')}\n\n`{run}`, step `{step}`\n\n")
        for side, said in (("original only", stock), ("ours only", ours)):
            for s in said:
                out.write(f"- {side}: {s.way} {s.player} {'reliable' if s.reliable else 'unreliable'}"
                          f": {s.text[:200]}\n")


def load(job):
    """read() of a run, kept in the cache folder if there is one: decoding is slow, and a
    report that was stopped goes on where it was. A kept one is dropped when the packets
    are newer or the reading of them has changed."""
    run, cache = job
    kept = None
    try:
        if cache:
            version = "".join(inspect.getsource(x) for x in (Who, fields, read)).encode()
            stamp = f"{run} {os.path.getmtime(os.path.join(run, 'wire.tsv'))}"
            kept = os.path.join(cache, hashlib.sha256(version + stamp.encode()).hexdigest()
                                + ".pickle")
            if os.path.exists(kept):
                with open(kept, "rb") as f:
                    return run, [(what, {code: collections.Counter(
                        {Said(*said): n for said, n in counts}) for code, counts in seen})
                        for what, seen in pickle.load(f)]
        steps = read(run)
        if kept:
            plain = [(what, [(code, [(tuple(said), n) for said, n in counts.items()])
                             for code, counts in seen.items()]) for what, seen in steps]
            with open(kept + ".new", "wb") as f:
                pickle.dump(plain, f)
            os.replace(kept + ".new", kept)
        return run, steps
    except (OSError, ValueError, KeyError) as error:
        print(f"{run}: {error}", file=sys.stderr)
        return run, None


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("root", nargs="+")
    ap.add_argument("--out", required=True)
    ap.add_argument("--code", action="append", type=lambda s: int(s, 16), default=[])
    ap.add_argument("--jobs", type=int, default=4, help="recordings decoded at a time")
    ap.add_argument("--most", type=int, default=12, help="pairs of one scene, newest first")
    ap.add_argument("--cache", help="a folder that keeps each recording once decoded")
    ap.add_argument("--since", type=datetime.date.fromisoformat,
                    help="only pairs whose run on our server was made on or after this day: "
                         "older ones say how an older server behaved")
    a = ap.parse_args()
    against, control, count = {}, {}, 0
    order, order_control = {}, {}

    def add(into, more):
        for key, row in more.items():
            old = into.setdefault(key, [0, 0])
            old[0] += row[0]
            old[1] += row[1]
    if a.cache:
        os.makedirs(a.cache, exist_ok=True)
    with multiprocessing.Pool(a.jobs) as pool:
        for scene, servers in sorted(find(a.root).items()):
            chosen = [p for p in pairs(servers) if not a.since or a.since <=
                      datetime.date.fromtimestamp(os.path.getmtime(p[1] + "/wire.tsv"))]
            chosen = sorted(chosen, key=lambda p: os.path.getmtime(p[1] + "/wire.tsv"),
                            reverse=True)[:a.most]
            if not chosen:
                continue
            runs = dict(pool.map(load, [(r, a.cache) for r in
                                        sorted({r for pair in chosen for r in pair})]))
            print(scene, len(chosen), "pairs", flush=True)

            def same_steps(one, two):
                return (runs.get(one) and runs.get(two)
                        and [s for s, _ in runs[one]] == [s for s, _ in runs[two]])
            for stock, ours in chosen:
                if same_steps(stock, ours):
                    total(against, compare(runs[stock], runs[ours]), ours)
                    add(order, turned_round(runs[stock], runs[ours]))
                    count += 1
            stocks = sorted(stock for stock, _ in chosen)
            for one, two in itertools.islice(zip(stocks, stocks[1:]), 6):
                if same_steps(one, two):
                    total(control, compare(runs[one], runs[two]), two)
                    add(order_control, turned_round(runs[one], runs[two]))
    with open(a.out, "w", encoding="utf-8", newline="\n") as f:
        report(against, control, f, a.code)
        order_report(order, order_control, f)
        f.write(f"\n{count} pairs compared.\n")
    print(f"{count} pairs compared, {a.out} written")


if __name__ == "__main__":
    main()
