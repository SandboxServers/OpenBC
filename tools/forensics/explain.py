"""Why did that happen: the server's own decisions, from the telemetry store, in words.

A flight told with telemetry says why each weapon would or would not fire, why a hit did
nothing, why a ship went and who was turned away. This only reads them out; it decides
nothing. The store is the one tools/telemetry writes; its login stays outside the project
(OPENBC_TELEMETRY_STORE names the file).
"""
import collections
import json
import math
import os
import re
import urllib.parse
import urllib.request

STORE = os.environ.get("OPENBC_TELEMETRY_STORE")     # no default: it is this PC's own
EVENTS = ("fire.decision", "phaser.damage", "ship.lost", "player.refused", "repair.queue")
NAME = re.compile(r"[A-Za-z0-9._ -]{1,100}")
MOST = 20000


class _NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *args):      # the password goes to the store and nowhere else
        return None


def ask(sql, **values):
    """Rows of the store's answer. Values go in as the store's own parameters ({x:String}),
    never into the question's text."""
    if not STORE:
        raise FileNotFoundError("no store is set up")
    with open(STORE, encoding="utf-8-sig") as f:
        store = json.load(f)
    given = {f"param_{k}": v for k, v in values.items()}
    url = store["url"].rstrip("/") + "/?" + urllib.parse.urlencode(given)
    request = urllib.request.Request(
        url, data=(sql + " FORMAT JSONEachRow").encode(),
        headers={"X-ClickHouse-User": store.get("user", "default"),
                 "X-ClickHouse-Key": store.get("password", "")}, method="POST")
    with urllib.request.build_opener(_NoRedirect).open(request, timeout=30) as answer:
        return [json.loads(line) for line in answer.read().decode("utf-8").splitlines()]


def num(value):
    return f"{value:.0f}" if abs(value) >= 10 else f"{value:.1f}"


def off_the_way_it_faces(n):
    """Degrees between a bank's forward direction and the target, both in the ship's frame."""
    target = [n["target_x"], n["target_y"], n["target_z"]]
    forward = [n["forward_x"], n["forward_y"], n["forward_z"]]
    size = math.hypot(*target) * math.hypot(*forward)
    if not size:
        return None
    return math.degrees(math.acos(max(-1.0, min(1.0, sum(a * b for a, b in zip(target, forward))
                                                     / size))))


def sentence(event, n, s):
    """One row in words. What a row does not carry is left out, not guessed."""
    if event == "fire.decision":
        weapon, why = s.get("weapon", "a weapon"), s.get("why", "")
        if n.get("may"):
            return f"{weapon} may fire."
        if why == "outside arc" and "arc_width_min" in n:
            off = off_the_way_it_faces(n)
            arc = [math.degrees(n[k]) for k in ("arc_width_min", "arc_width_max",
                                                "arc_height_min", "arc_height_max")]
            return (f"{weapon} may not fire: the target is outside its arc"
                    + (f", {off:.0f}° off the way it faces" if off is not None else "")
                    + f" (the arc: {arc[0]:.0f}° to {arc[1]:.0f}° sideways, "
                      f"{arc[2]:.0f}° to {arc[3]:.0f}° up and down).")
        if why == "charging" and "least_charge" in n:
            return (f"{weapon} may not fire: still charging, at {num(n['charge'])} of the "
                    f"{num(n['least_charge'])} it needs.")
        if why == "empty":
            return f"{weapon} may not fire: it has run out of charge."
        if why == "out of range" and "max_range" in n:
            return (f"{weapon} may not fire: the target is {num(n['range'])} away, it reaches "
                    f"{num(n['max_range'])}.")
        return f"{weapon} may not fire: {why or 'no reason told'}."
    if event == "phaser.damage":
        if s.get("why") == "reached":
            return f"A phaser's damage of {num(n.get('damage', 0))} reached its target."
        return f"A phaser's damage of {num(n.get('damage', 0))} did not land: {s.get('why')}."
    if event == "ship.lost":
        return (f"The {s.get('class', 'ship')} was lost: {s.get('why', 'no reason told')}"
                + (f"; it burns for {num(n['burns_s'])} s." if "burns_s" in n else "."))
    if event == "player.refused":
        return f"Somebody was not let in: {s.get('why', 'no reason told')}."
    if event == "repair.queue":
        teams = (f", place {n['place'] + 1:.0f} of the list for {n['teams']:.0f} teams"
                 + (", being worked on" if n.get("worked_on") else ", waiting")) \
            if "place" in n else ""
        health = f", at {100 * n['health'] / n['max_health']:.0f} %" \
            if "health" in n and n.get("max_health") else ""
        return f"Repair list: {s.get('system', 'a system')} {s.get('why', '')}{teams}{health}."
    return event


BECAUSE = {"outside arc": "the target was outside their arc", "charging": "they were still "
           "charging", "empty": "they had run out of charge", "out of range": "the target was "
           "out of range"}
KINDS = {"fire.decision": "Shots", "phaser.damage": "Shots", "repair.queue": "Repairs",
         "ship.lost": "Losses", "player.refused": "Refused"}


def runs(query=ask):
    return query("SELECT run, toString(min(ts)) AS began, count() AS rows FROM openbc.events "
                 "GROUP BY run ORDER BY min(ts) DESC LIMIT 40")


def merged(rows):
    """One player's rows of one kind, what says the same as one line: a weapon and its
    reason, a damage that did not land, a system's goings on the repair list."""
    lines, systems, full = {}, {}, {}
    for row in rows:
        event, n, s = row["event"], row["n"], row["s"]
        detail = ""
        if event == "repair.queue":
            index = n.get("index")
            if s.get("system"):
                systems[index] = s["system"]
            if n.get("max_health"):
                full[index] = n["max_health"]
            name = systems.get(index, "a system")
            key = name
            if "health" in n and full.get(index):
                detail = f"last at {num(n['health'])} of {num(full[index])}"
        elif event == "fire.decision":
            key = (s.get("weapon"), bool(n.get("may")), s.get("why"))
        elif event == "phaser.damage":
            key = ("damage", s.get("why"))
        else:
            key = (event, row["time"])
        line = lines.setdefault(key, {"from": row["time"], "times": 0, "added": 0, "left": 0})
        line["to"] = row["time"]
        line["times"] += 1
        line["detail"] = detail or line.get("detail", "")
        if event == "repair.queue":
            line["added"] += s.get("why") == "added"
            line["left"] += s.get("why") == "left the list"
            health = n.get("health")
            now = f", at {100 * health / full[index]:.0f} % at the end" \
                if health is not None and full.get(index) else ""
            line["text"] = (f"{name[0].upper() + name[1:]}: put on the repair list "
                            f"{line['added']} time{'s' * (line['added'] != 1)}, left it "
                            f"{line['left']}{now}.")
        else:
            line["text"] = sentence(event, n, s)
    return [{k: line[k] for k in ("from", "to", "times", "text", "detail")}
            for line in lines.values()]


def stood_out(players):
    """A few sentences to start with: who could not fire and why, and what was lost."""
    out, refusals = [], []
    for player, rows in players.items():
        no = collections.Counter()
        for row in rows:
            if row["event"] == "fire.decision" and not row["n"].get("may"):
                no[row["s"].get("why", "?")] += 1
            elif row["event"] == "ship.lost":
                out.append(f"Player {player}'s {row['s'].get('class', 'ship')} was lost: "
                           f"{row['s'].get('why', 'no reason told')}.")
            elif row["event"] == "player.refused":
                out.append(f"Somebody was not let in: {row['s'].get('why', 'no reason told')}.")
        if no:
            why, _ = no.most_common(1)[0]
            refusals.append((sum(no.values()), player, BECAUSE.get(why, why)))
    first = [f"Player {player}'s weapons turned to “may not fire” {count} times, mostly because "
             f"{why}." for count, player, why in sorted(refusals, reverse=True)[:2]]
    return first + out[:3] + (["There are more losses or refusals below."]
                              if len(out) > 3 else [])


def explain(run, query=ask):
    """The decisions of a flight's server, a player at a time, and what stood out."""
    if not NAME.fullmatch(run):
        return None
    # The repair list tells every place again at each change, and most damage lands:
    # neither is asked for.
    rows = query("SELECT event, game_time AS time, slot, n, s FROM openbc.events WHERE run = "
                 "{run:String} AND source = 'server' AND event IN ('" + "','".join(EVENTS)
                 + "') AND NOT (event = 'repair.queue' AND s['why'] = 'on the list') AND NOT "
                 "(event = 'phaser.damage' AND s['why'] = 'reached') ORDER BY ts, seq LIMIT "
                 + str(MOST), run=run)
    players = {}
    for row in rows:
        players.setdefault(row["slot"], []).append(row)
    out = []
    for player, own in sorted(players.items()):
        kinds = {}
        for row in own:
            kinds.setdefault(KINDS[row["event"]], []).append(row)
        out.append({"player": player, "kinds": [
            {"kind": kind, "lines": merged(of)} for kind, of in sorted(kinds.items())]})
    return {"run": run, "lead": stood_out(players), "players": out,
            "until": rows[-1]["time"] if rows and len(rows) >= MOST else None}
