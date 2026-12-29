"""Count which of the campaign's events a session really had (campaign-design.md: each
must be seen in the records, else 0).

    python tools/campaign_events.py SESSION [SESSION ...]

SESSION is a session's folder or its records.zip.  Everything is read from the logs of
the client that stayed (watcher*.log), so both servers are judged alike.  A dash: these
records cannot show it.
"""
import glob
import io
import os
import re
import sys
import zipfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from long_run import run_out  # noqa: E402

BACK = 60       # seconds: a join this soon after a leave may get the seat just used
BURN = 9        # seconds a destroyed ship is still exploding
AT_ONCE = 1     # seconds apart for two deaths to count as at the same moment
EVENTS = (("deaths", "1 deaths"), ("new_class", "2 respawn in another class"),
          ("cloaks", "3 cloaks"), ("emptied", "3 cloaks run until the battery was empty"),
          ("repairs", "4 systems repaired"), ("tow_repair", "5 tractor during repair"),
          ("leave_shooting", "6 left with torpedoes just fired"),
          ("seat_reused", "7 joins soon after a leave"),
          ("together", "8 deaths at the same moment"),
          ("join_burning", "9 joins during an explosion"),
          ("restarts", "10 round restarts lived through"),
          ("score_back", "11 score given back"),
          ("team_changes", "11 team changes, in team games"),
          ("base_dead", "12 starbase destroyed, in Mission5"))


class Count:
    def __init__(self):
        self.n = {key: 0 for key, _ in EVENTS}
        self.n["leave_shooting"] = None

    def client(self, lines):
        """One stay of the client that watches, from its joining to its end."""
        n = self.n
        partial = {}        # ship id -> the rows so far of one look at it
        dead = {}           # ship id -> is it
        lost = {}           # name -> (ship id, size) of the ship it was destroyed in
        names = {}          # ship id -> name
        low, sizes = {}, {}     # (ship, piece) -> the worst each part was since it last rose
        cloaked = set()     # who has its cloak on
        towing = {}         # name -> [target, a repair seen meanwhile]
        repaired = {}       # name -> when last
        players, known = None, {}
        left, died = [], None
        fought = False
        fresh = []          # (player number, when) of names that came back
        shown = None, []    # when the scores last changed, and what they were
        side = {}           # name -> the team it was last on
        whole = {}          # which score table -> its text, from "table" lines
        for line in lines:
            p = line.rstrip("\n").split("\t")
            if len(p) < 4:
                continue
            try:
                t = float(p[1])
            except ValueError:
                continue
            kind = p[2]
            if kind == "players":
                now = dict(x.split(":", 1) for x in p[3].split(",") if ":" in x)
                if players is not None:
                    for number, name in now.items():
                        if number in players or name == "Unknown":
                            continue
                        n["seat_reused"] += any(t - when <= BACK for when in left)
                        n["join_burning"] += died is not None and t - died <= BURN
                        if name in known:
                            # the pilot writes the scores before the players: maybe just did
                            if shown[0] is not None and t - shown[0] <= 1 and any(
                                    table.get(number, "0") != "0" for table in shown[1][:2]):
                                n["score_back"] += 1
                            else:
                                fresh.append((number, t))
                    left += [t for number in players if number not in now]
                    for number, name in players.items():
                        if number not in now:       # its cloak ends unsaid
                            cloaked.discard(name)
                players = now
                known.update((name, number) for number, name in now.items())
            elif kind in ("size", "radius") and len(p) > 5:
                sizes[p[4]] = p[5]
            elif kind == "ship" and len(p) > 15:
                name, ship, is_dead = p[3], p[4], p[14] == "1"
                if " - " in name:       # a piece of a wreck
                    continue
                names[ship] = name
                size = sizes.get(ship)
                # A leaver's ship blows up too, and looks no different: not a death.
                if name == "Starbase":          # nobody's, so it is in no list
                    n["base_dead"] += is_dead and not dead.get(ship)
                elif is_dead and not dead.get(ship) and (
                        players is None or name in players.values()):
                    n["deaths"] += 1
                    n["together"] += died is not None and t - died <= AT_ONCE
                    died = t
                    lost[name] = (ship, size)
                    cloaked.discard(name)
                elif not is_dead and name in lost and ship != lost[name][0] and size:
                    n["new_class"] += lost.pop(name)[1] not in (None, size)
                dead[ship] = is_dead
            elif kind == "parts" and len(p) > 5:
                ship, piece = p[3], "all"
                partial[ship] = partial.get(ship, "") + p[5]
                if p[4] != "1":     # one look comes in several rows; the last says 1
                    continue
                new = [100.0 if x == "*" else float(x)      # "*": whole
                       for x in re.split(r"[|,]", partial.pop(ship)) if x]
                was = low.get((ship, piece))
                name = names.get(ship)
                if was is None or len(was) != len(new) or dead.get(ship):
                    low[(ship, piece)] = new
                    continue
                # Repair is slow: measured from the worst, not from one look to the next.
                up = [0 < w and v >= w + 1 for w, v in zip(was, new)]
                low[(ship, piece)] = [v if rose or v < w else w
                                      for w, v, rose in zip(was, new, up)]
                if name and any(up):
                    if t - repaired.get(name, 0) > 10:
                        n["repairs"] += 1
                    repaired[name] = t
                    for who, tow in towing.items():
                        tow[1] = tow[1] or name in (who, tow[0])
            elif kind == "gear" and len(p) > 4:
                name = p[3]
                gear = dict(x.split("=", 1) for x in p[4].split(" ") if "=" in x)
                if "1" in gear.get("cloak", "0000")[1:3]:     # asking is not enough
                    n["cloaks"] += name not in cloaked
                    cloaked.add(name)
                else:
                    cloaked.discard(name)
                if gear.get("tractor", "/0").endswith("/1"):
                    towing.setdefault(name, [None, False])[0] = gear.get("target")
                elif name in towing:
                    n["tow_repair"] += towing.pop(name)[1]
            elif kind == "table" and len(p) > 4:    # a long "scores" line, whole
                whole[int(p[3])] = whole.get(int(p[3]), "") + p[4]
            elif kind == "scores":
                texts = ([whole[i] for i in sorted(whole)] if whole
                         else p[3].split(" "))
                whole = {}
                tables = [dict(x.split(":") for x in table.split(",") if ":" in x)
                          for table in texts]
                shown = t, tables
                some = any(v != "0" for table in tables[:2] for v in table.values())
                for number, team in (tables[3] if len(tables) > 3 else {}).items():
                    name = (players or {}).get(number)
                    if name and name != "Unknown":
                        n["team_changes"] += side.get(name, team) != team
                        side[name] = team
                if fought and not some:
                    n["restarts"] += 1
                fought = some
                for number, when in list(fresh):
                    if t - when <= 5 and any(table.get(number, "0") != "0"
                                             for table in tables[:2]):
                        n["score_back"] += 1
                        fresh.remove((number, when))
        n["tow_repair"] += sum(tow[1] for tow in towing.values())

    def second(self, lines):
        """The coming and going client's own log: only it says what its battery holds."""
        cloaked = False
        for line in lines:
            p = line.rstrip("\n").split("\t")
            if len(p) < 5:
                continue
            if p[2] == "act" and p[3].startswith("cloak "):
                cloaked = p[3] == "cloak 1" and p[4] == "done"
            elif p[2] == "act" and p[3] == "battery" and cloaked and run_out(p[4]):
                self.n["emptied"] += 1
                cloaked = False

    def server(self, lines):
        """Our server's log: who left just after firing a torpedo."""
        self.n["leave_shooting"] = self.n["leave_shooting"] or 0
        seats, fired = {}, {}
        for line in lines:
            m = re.match(r"\[(\d+):(\d+):([\d.]+)\]", line)
            if not m:
                continue
            t = int(m[1]) * 3600 + int(m[2]) * 60 + float(m[3])
            who = re.search(r"slot=(\d+) player name: (\S+)", line)
            shot = re.search(r"\[combat\] (\S+) fired torpedo", line)
            gone = re.search(r"Player removed: .*\(slot (\d+)\)", line)
            if who:
                seats[who[1]] = who[2]
            elif shot:
                fired[shot[1]] = t
            elif gone:
                name = seats.pop(gone[1], None)
                self.n["leave_shooting"] += name in fired and t - fired.pop(name) <= 3


def logs(session):
    """(name, its lines) of the watcher's logs and the server's, in order."""
    wanted = re.compile(r"(watcher\d*|second\d*|server)\.log$")
    if os.path.isdir(session) and os.path.exists(os.path.join(session, "records.zip")):
        session = os.path.join(session, "records.zip")
    if os.path.isdir(session):
        for path in sorted(glob.glob(os.path.join(session, "*.log"))):
            if wanted.match(os.path.basename(path)):
                with open(path, encoding="utf-8", errors="replace") as f:
                    yield os.path.basename(path), f
        return
    with zipfile.ZipFile(session) as z:
        for name in sorted(z.namelist()):
            if wanted.match(os.path.basename(name)):
                with z.open(name) as f:
                    yield os.path.basename(name), io.TextIOWrapper(f, "utf-8", "replace")


def count(session):
    total = Count()
    for name, lines in logs(session):
        if name.startswith("second"):
            total.second(lines)
            continue
        if name != "server.log":
            total.client(lines)
            continue
        first = lines.readline()
        if first.startswith("["):       # ours; the original's server.log is a client's
            total.server(lines)
    return total.n


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    all_of = [(os.path.basename(s.rstrip("/\\")), count(s)) for s in sys.argv[1:]]
    width = max(len(text) for _, text in EVENTS)
    for name, n in all_of:
        print(name)
        for key, text in EVENTS:
            print(f"  {text:<{width}} {'-' if n[key] is None else n[key]}")


if __name__ == "__main__":
    main()
