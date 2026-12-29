"""Why did that happen: the server's own decisions, from the telemetry store, in words.

A flight told with telemetry says why each weapon would or would not fire, why a hit did
nothing, why a ship went and who was turned away. This only reads them out; it decides
nothing. The store is the one tools/telemetry writes; its login stays outside the project
(OPENBC_TELEMETRY_STORE names the file).
"""
import json
import math
import os
import re
import urllib.parse
import urllib.request

STORE = os.environ.get("OPENBC_TELEMETRY_STORE", "B:/openbc/telemetry/reader.json")
EVENTS = ("fire.decision", "phaser.damage", "ship.lost", "player.refused", "repair.queue")
NAME = re.compile(r"[A-Za-z0-9._ -]{1,100}")
MOST = 3000


class _NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *args):      # the password goes to the store and nowhere else
        return None


def ask(sql, **values):
    """Rows of the store's answer. Values go in as the store's own parameters ({x:String}),
    never into the question's text."""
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
        health = f", at {num(n['health'])} of {num(n['max_health'])}" \
            if "health" in n and "max_health" in n else ""
        return f"Repair list: {s.get('system', 'a system')} {s.get('why', '')}{teams}{health}."
    return event


def label(event, n, s):
    """What rows that say the same have in common, to count them."""
    if event == "fire.decision":
        return f"{s.get('weapon', 'a weapon')}: {'may fire' if n.get('may') else s.get('why', '?')}"
    if event == "phaser.damage":
        return f"phaser damage: {s.get('why', '?')}"
    if event == "repair.queue":
        return f"repair list: {s.get('system', 'a system')} {s.get('why', '')}".rstrip()
    return sentence(event, n, s)


def runs(query=ask):
    return query("SELECT run, toString(min(ts)) AS began, count() AS rows FROM openbc.events "
                 "GROUP BY run ORDER BY min(ts) DESC LIMIT 40")


def explain(run, query=ask):
    """The decisions of a flight's server: each row in words, oldest first, and how often
    each thing was said. A phaser's damage that did land is counted and not listed."""
    if not NAME.fullmatch(run):
        return None
    rows = query("SELECT event, game_time, slot, n, s FROM openbc.events WHERE run = "
                 "{run:String} AND source = 'server' AND event IN ('"
                 + "','".join(EVENTS) + "') ORDER BY ts, seq LIMIT " + str(MOST), run=run)
    said, counts = [], {}
    for row in rows:
        text = sentence(row["event"], row["n"], row["s"])
        landed = row["event"] == "phaser.damage" and row["s"].get("why") == "reached"
        key = label(row["event"], row["n"], row["s"])
        counts[key] = counts.get(key, 0) + 1
        if not landed:
            said.append({"time": row["game_time"], "player": row["slot"], "event": row["event"],
                         "text": text})
    return {"run": run, "rows": said, "cut": len(rows) >= MOST,
            "counts": sorted(counts.items(), key=lambda x: -x[1])}
