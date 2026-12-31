"""The fleet's performance and load over time, from the scheduler's folder: a text report
with tables to hand on, and a page for the board on this PC. Machines go by their farm
names only; no addresses, computer names, account names, paths or keys."""

import getpass
import html
import json
import os
import platform
import re
import statistics
import time

import wire

LOAD = ("time", "cpu", "mem_free_mb", "disk_busy", "gpu", "gpu_mhz", "gpu_mem_mhz",
        "fights", "games")
FIGHT = ("ended", "machine", "scene", "server", "speed", "drawn", "rc", "seconds", "beside",
         "halt_ms", "slowest", "pictures")
UNKNOWN = "not known"   # of a try recorded before its own end and exit code were
_runs = {}      # run.json by folder: a recording does not change


def seconds_of(text):
    """24h, 90m, 7d or plain seconds."""
    match = re.fullmatch(r"(\d+)([smhd]?)", text)
    if not match:
        raise ValueError(f"not a time: {text}")
    return int(match[1]) * {"": 1, "s": 1, "m": 60, "h": 3600, "d": 86400}[match[2]]


def scrubber(machines):
    """What takes addresses, names and paths out of a line."""
    names = {platform.node(), getpass.getuser(),
             os.path.basename(os.path.expanduser("~"))}
    names |= {str((m.get("info") or {}).get("computer") or "") for m in machines.values()}
    names = sorted((x for x in names if len(x) > 2 and x not in machines), key=len,
                   reverse=True)

    def scrub(text):
        text = re.sub(r"[A-Za-z]:\\+[^\s'\"]*|(?<![\w.])/(?:[\w.\-]+/)+[\w.\-]*"
                      r"|\b[A-Za-z]:/[^\s'\"]*", "<path>", str(text))
        text = re.sub(r"\b\d{1,3}(\.\d{1,3}){3}\b(:\d+)?", "<address>", text)
        text = re.sub(r"\S+@\S+", "<account>", text)
        for name in names:
            text = re.sub(re.escape(name), "<name>", text, flags=re.I)
        return re.sub(r"[\t\r\n]+", " ", text)
    return scrub


def number(value):
    return value if isinstance(value, (int, float)) and not isinstance(value, bool) else None


def setup(record):
    """A job that was never flown for how it was handed in, as when its scene had changed:
    nothing against a machine, a build or the game."""
    return record.get("state") == "failed" and not record.get("folders") \
        and str(record.get("note", "")).startswith(("Refused:", "refused:"))


def pairs(queue, since, now):
    """What the farm brought: pairs of a fight on both servers, both flown to the end, and
    how many tries it took."""
    done, sides, out = [], {}, {"setup": 0}
    for record in queue.values():
        job = record["job"]
        if job.get("runner") == "campaign" or (record.get("ended") or 0) < since:
            continue
        out["setup"] += setup(record)
        if record.get("state") != "done":
            continue
        done.append(record)
        key = re.sub(r"-(stock|ours)(?=-|$)", "", record["name"])
        sides.setdefault((record.get("owner"), record.get("out"), key), set()).add(
            job.get("server"))
    out["pairs"] = sum(len(x) > 1 for x in sides.values())
    out["an hour"] = round(out["pairs"] * 3600 / (now - since), 1) if now > since else 0
    out["done"] = len(done)
    out["first"] = sum(len(r.get("folders", [])) == 1 for r in done)
    out["again"] = sum(max(0, len(r.get("folders", [])) - 1) for r in done)
    return out


def fights_of(queue, since):
    """One row for every recorded try that ended since then."""
    rows, order = [], []
    for record in queue.values():
        if (record.get("ended") or 0) < since or record["job"].get("runner") == "campaign":
            continue
        job = record["job"]
        for folder in record.get("folders", []):
            if folder not in _runs:
                about = wire.read_json(os.path.join(folder, "run.json"), {})
                _runs[folder] = about if isinstance(about, dict) else {}
            about = _runs[folder]
            if (number(about.get("ended")) or record["ended"]) < since:
                continue
            halts, slowest, pictures = (
                [x for x in (about.get(key) or {}).values() if number(x) is not None]
                for key in ("halt ms", "slowest", "pictures"))
            began = number(about.get("began"))
            order.append((number(about.get("ended")) or record["ended"], len(rows)))
            rows.append({
                "ended": number(about.get("ended")) or UNKNOWN, "machine": about.get("machine") or record["worker"],
                "scene": job.get("scene"), "server": job.get("server"),
                "speed": job.get("speed"), "drawn": int(bool(job.get("draw"))),
                "rc": about.get("rc", UNKNOWN),
                "seconds": about["ended"] - began
                if began and number(about.get("ended")) else None,
                "beside": number(about.get("fights beside")),
                "halt_ms": max(halts) if halts else None,
                "slowest": min(slowest) if slowest else None,
                "pictures": min(pictures) if pictures else None})
    return [rows[n] for _, n in sorted(order)]


SESSION = ("host", "session", "state", "hours", "server", "flown h", "joins", "deaths",
           "findings", "build", "why", "last findings")


def sessions_of(queue, now, since, scrub):
    """A line for each campaign session that runs or ended in the time asked for."""
    lines = []
    for record in queue.values():
        job = record["job"]
        if job.get("runner") != "campaign" or (record.get("ended") or now) < now - since:
            continue
        live = record.get("live") or {}
        state = "running" if record["state"] == "leased" else \
            "done" if record["state"] == "done" else "broken off"
        lines.append((record.get("worker") or record.get("pin"), job.get("session"), state,
                      live.get("hours", ""), live.get("server", ""),
                      round(live.get("flown", 0) / 3600, 2), live.get("joins", ""),
                      live.get("deaths", ""), live.get("findings", ""),
                      scrub(job.get("build", "")), scrub(record.get("note", "")),
                      scrub(" | ".join(live.get("last", [])))))
    return sorted(lines, key=lambda x: (x[0], x[1]))


def session_sums(lines):
    """(host, hours, server, sessions, broken off, hours flown, findings)."""
    sums = {}
    for line in lines:
        row = sums.setdefault((line[0], line[3], line[4]), [0, 0, 0.0, 0])
        row[0] += 1
        row[1] += line[2] == "broken off"
        row[2] += line[5]
        row[3] += line[8] or 0
    return [(*key, v[0], v[1], round(v[2], 2), v[3]) for key, v in sorted(sums.items(), key=str)]


SUMS = ("host", "length h", "server", "sessions", "broken off", "hours flown", "findings")


def load_of(state, name, since):
    rows = []
    for file in ("load.1.tsv", "load.tsv"):
        try:
            with open(os.path.join(state, "machines", name, file), encoding="utf-8") as f:
                for line in f:
                    words = line.rstrip("\n").split("\t")
                    if len(words) == len(LOAD) and words[0].isdigit() and \
                            int(words[0]) >= since:
                        rows.append(dict(zip(LOAD, words)))
        except OSError:
            pass
    return rows


def figures(rows, key):
    out = []
    for row in rows:
        try:
            out.append(float(row[key]))
        except ValueError:
            pass
    return out


def gather(state, since, now=None):
    now = now or time.time()
    machines = wire.read_json(os.path.join(state, "machines.json"), {})
    queue = wire.read_json(os.path.join(state, "queue.json"), {})
    scrub = scrubber(machines)
    fights = fights_of(queue, now - since)
    out = {}
    for name, machine in sorted(machines.items()):
        mine = [r for r in queue.values() if r.get("worker") == name
                and (r.get("ended") or 0) >= now - since and r.get("note") != "cancelled"
                and r["job"].get("runner") != "campaign"]
        info = machine.get("info") or {}
        out[name] = {
            "system": scrub(info.get("system") or "?"), "cpus": info.get("cpus"),
            "paused": scrub(info.get("paused") or ""),
            "held": info.get("held gb") or 0,
            "ago": int(now - (machine.get("heard") or 0)),
            "flying": sum(r["state"] == "leased" and r.get("worker") == name
                          for r in queue.values()),
            "done": sum(r["state"] == "done" for r in mine),
            "failed": sum(r["state"] == "failed" and not setup(r) for r in mine),
            "trusted": sorted(k for k, v in (machine.get("qualified") or {}).items() if v),
            "notes": sorted({scrub(f"rc={r.get('rc')} {r.get('note') or ''}")[:160]
                             for r in mine if r["state"] == "failed" and not setup(r)}),
            "load": load_of(state, name, now - since)}
    return {"now": now, "since": since, "machines": out, "fights": fights,
            "sessions": sessions_of(queue, now, since, scrub),
            "yield": pairs(queue, now - since, now)}


def halt_table(data):
    """(machine, fights at once, tries, median, 9 of 10, worst halt ms, failed) lines."""
    groups = {}
    for row in data["fights"]:
        if row["beside"] is not None:
            groups.setdefault((row["machine"], row["beside"] + 1), []).append(row)
    lines = []
    for (machine, at_once), rows in sorted(groups.items()):
        halts = sorted(r["halt_ms"] for r in rows if r["halt_ms"] is not None)
        lines.append((machine, at_once, len(rows),
                      int(statistics.median(halts)) if halts else "",
                      halts[int(0.9 * (len(halts) - 1))] if halts else "",
                      halts[-1] if halts else "", sum(r["rc"] not in (0, UNKNOWN) for r in rows)))
    return lines


def summary(rows):
    """What the load readings of a stretch come to, in words."""
    said = []
    for key, label, worst in (("cpu", "processor %", max), ("mem_free_mb", "memory free MB", min),
                              ("disk_busy", "disk busy %", max), ("gpu", "graphics %", max)):
        values = figures(rows, key)
        if values:
            said.append(f"{label} {statistics.mean(values):.0f} "
                        f"({'most' if worst is max else 'least'} {worst(values):.0f})")
    air = [sum(int(x.rpartition(":")[2]) for x in row["fights"].split()) for row in rows]
    if any(air):
        said.insert(0, f"fights in the air {statistics.mean(air):.1f} (most {max(air)})")
    return ", ".join(said) or "no readings"


HALTS = ("machine", "fights at once", "tries", "median halt ms", "9 of 10 under",
         "worst", "failed")


def usable(data):
    y = data["yield"]
    return (f"Usable pairs: {y['pairs']}, {y['an hour']} an hour. Fights done: {y['done']}, "
            f"{y['first']} at the first try, {y['again']} further tries; not flown for how "
            f"they were handed in: {y['setup']}.")


def text(data):
    hours = data["since"] / 3600
    out = [f"Fleet report, the last {hours:g} h, written "
           f"{time.strftime('%Y-%m-%d %H:%M', time.localtime(data['now']))}", "", usable(data), ""]
    for name, m in data["machines"].items():
        out += [f"{name}: {m['system']}, {m['cpus']} threads"
                + (f", holds {m['held']} GB of telemetry" if m.get("held") else ""),
                f"  fights: {m['done']} done, {m['failed']} failed, {m['flying']} flying now;"
                f" trusted: {', '.join(m['trusted']) or 'not yet'}",
                f"  load: {summary(m['load'])}"]
        out += [f"  failed with {x}" for x in m["notes"][:8]]
    out += ["", "Halts against fights at once (on one worker; a machine's drawn worker is",
            "listed by itself). Only tries that recorded how many flew beside them:", ""]
    out += ["\t".join(str(x) for x in line) for line in [HALTS, *halt_table(data)]]
    out += ["", "Campaign sessions:", ""]
    out += ["\t".join(str(x) for x in line) for line in [SESSION, *data["sessions"]]]
    out += ["", "Sums:", ""]
    out += ["\t".join(str(x) for x in line)
            for line in [SUMS, *session_sums(data["sessions"])]]
    return "\n".join(out) + "\n"


def write(state, folder, since):
    """The text file and the tables. Gives back their paths."""
    data = gather(state, since)
    os.makedirs(folder, exist_ok=True)
    tables = {
        "fights.tsv": [FIGHT] + [[row[k] for k in FIGHT] for row in data["fights"]],
        "halts.tsv": [HALTS, *halt_table(data)],
        "sessions.tsv": [SESSION, *data["sessions"]],
        "load.tsv": [("machine",) + LOAD] + [
            [name] + [row[k] for k in LOAD]
            for name, m in data["machines"].items() for row in m["load"]]}
    paths = [os.path.join(folder, "report.txt")]
    with open(paths[0], "w", encoding="utf-8") as f:
        f.write(text(data))
    for name, rows in tables.items():
        paths.append(os.path.join(folder, name))
        with open(paths[-1], "w", encoding="utf-8") as f:
            f.writelines("\t".join("" if x is None else str(x) for x in row) + "\n"
                         for row in rows)
    return paths


def alarm_line(state):
    try:
        with open(os.path.join(state, "ALARM.txt"), encoding="utf-8") as f:
            return "<h2 style=color:#d33>ALARM: " + html.escape(f.read().strip()) + "</h2>"
    except OSError:
        return ""


def page(state, since=6 * 3600):
    """The fleet as one page: now, the last hours, and halts against fights at once."""
    data = gather(state, since)

    def table(head, rows):
        cells = "".join("<tr>" + "".join(f"<td>{html.escape(str(x))}" for x in row)
                        for row in rows)
        return "<table><tr>" + "".join(f"<th>{html.escape(x)}" for x in head) + cells \
            + "</table>"

    now = []
    for name, m in data["machines"].items():
        last = m["load"][-1:] if m["load"] and \
            data["now"] - int(m["load"][-1]["time"]) < 180 else []
        now.append((name, "not heard" if m["ago"] > 90 else m["paused"] or "ready",
                    m["flying"], summary(last) if last else "",
                    last[0]["fights"] if last else "", m["done"], m["failed"],
                    summary(m["load"])))
    head = ("machine", "state", "flying", "load now", "fights now", "done", "failed",
            f"load, last {since // 3600} h")
    return ("<!doctype html><meta charset=utf-8><meta http-equiv=refresh content=30>"
            "<title>Fleet</title><style>body{font:14px system-ui;margin:24px;"
            "color-scheme:light dark}table{border-collapse:collapse;margin-bottom:24px}"
            "td,th{border:1px solid #8886;padding:4px 8px;text-align:left}</style>"
            + alarm_line(state)
            + f"<h2>Fleet</h2><p><a href=/>Board</a> · written "
            f"{time.strftime('%H:%M:%S', time.localtime(data['now']))}</p>"
            f"<p>Last {since // 3600} h. {html.escape(usable(data))}</p>"
            + table(head, now) + "<h2>Campaign</h2>"
            + table(SESSION, [x for x in data["sessions"] if x[2] == "running"])
            + table(SUMS, session_sums(data["sessions"])) + f"<h2>Halts against fights at once, last {since // 3600} h</h2>"
            + table(HALTS, halt_table(data)))


if __name__ == "__main__":
    raise SystemExit("run it as: farm.py report --state S")
