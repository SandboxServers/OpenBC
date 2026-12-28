#!/usr/bin/env python3
"""The stock parity checks: what is left to prove, and what proves the rest.

    python tools/validation.py report     write STATUS.md and CHECKLIST.md
    python tools/validation.py check      are the records sound, and those pages current?

The records are docs/validation/checks.csv (what to check, and how it stands) and
runs.csv (one line for each experiment). See docs/validation/README.md.

Not everything is proven by paired games. A check that is Proven has a line in closures.csv
saying which way (WAYS) and with what.

A line of runs.csv that is to close a check stands for one pair of runs. It has
  pair        the name of the pair, as in the folders under evidence: sh4-shields
  scene       from its run.json: the inputs, the expected result and the tolerance are in
              scenes.json. Without a scene they are filled in here
  openbc_build, data, pilot, helper, records
              from its run.json as well
  reference_build, client_build
              which original server and client, with run.json's digests of them

A check that showed a difference says how far that has got, see FINDINGS, and with
which build (columns finding and build of checks.csv).
Only pairs that are alike in all of this, see ALIKE, add up to close a check.
"""
import collections
import csv
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import scenes                                               # noqa: E402

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
HOME = os.path.join(ROOT, "docs", "validation")
REFERENCE = ("https://github.com/Belorisa/STBC-DECOMP/blob/"
             "778bb718cd1e3850c5301c3af0ae8d32cd72e02c/src/game/")
STATUSES = ["Open", "In progress", "Matched", "Proven", "Different", "Inconclusive",
            "Excluded", "Deviation"]
CLOSED = {"Matched", "Proven", "Excluded", "Deviation"}
# The other ways to prove a check; paired games make it Matched, a decision a Deviation.
WAYS = {"packets": "What a message holds and who gets it, from captures",
        "test": "A test of our own tools or code that fails when the thing is broken",
        "hand": "Looked at and worked by a person",
        "statistics": "Many runs of something that varies",
        "audit": "An inventory of sources or records"}
MILESTONES = {
    "M0": "Trust the laboratory",
    "M1": "Host compatibility",
    "M2": "World consistency",
    "M3": "Ship simulation",
    "M4": "Combat simulation",
    "M5": "Multiplayer completeness",
    "M6": "Release qualification",
}
# Pairs of runs, of the original and of ours, that a match takes.
REPEATS = 3
# What has to be the same for them: what was run, against what and where.
SETUP = ("inputs", "expected", "tolerance")
ALIKE = ("variant", "openbc_build", "reference_build", "client_version", "client_build",
         "mission",
         "system", "ships", "peers", "network", "scene", "data", "pilot", "helper",
         "records") + SETUP
# What run.json has to hold for a pair with a scene to close a check, see
# stock_controls.RECORDS: 2 has the age of what was seen, 3 the clients' scripts as well.
RECORDS = ("2", "3")
FINDINGS = {"seen": "Seen on a build, not fixed",
            "fixed": "Fix in place, not yet checked against the original",
            "checked": "Fixed, and checked against the original"}
DIGEST = r"\b[0-9a-f]{12}\b"


def load(name):
    with open(os.path.join(HOME, name), encoding="utf-8", newline="") as f:
        return list(csv.DictReader(f))


def field(run, name):
    """Runs from before a column was there have nothing in it."""
    return (run.get(name) or "").strip()


def lacking(run):
    """What a matching run lacks to count towards closing its check, None if nothing."""
    pair = field(run, "pair")
    if not pair:
        return "names no pair of runs"
    if not re.fullmatch(r"[\w.-]+", pair):
        return f"has to stand for one pair, not {pair!r}"
    if pair not in field(run, "evidence"):
        return f"has no evidence from {pair}"
    if not field(run, "scene") and not all(field(run, x) for x in SETUP):
        return "has no scene, nor inputs, expected result and tolerance of its own"
    if field(run, "scene") and field(run, "records") not in RECORDS:
        return "was recorded without the age of what was seen"
    if field(run, "scene") and not all(re.search(DIGEST, field(run, x))
                                       for x in ("reference_build", "client_build")):
        return "does not give the digests of the original server and client"
    return None


def closure_problems(checks, closures, exists):
    """What is wrong with the checks proven another way than by paired games."""
    out = []
    status = {c["id"]: c for c in checks}
    lines = collections.Counter(x["id"] for x in closures)
    out += [f"{i}: closures.csv has {n} lines for it" for i, n in lines.items() if n > 1]
    out += [f"{c['id']}: Proven takes a line in closures.csv"
            for c in checks if c["status"] == "Proven" and c["id"] not in lines]
    for x in closures:
        c, way, proof = status.get(x["id"]), field(x, "way"), field(x, "proof")
        if not c or c["status"] != "Proven":
            out.append(f"{x['id']}: has a line in closures.csv and is not Proven")
            continue
        if way not in WAYS or not proof:
            out.append(f"{x['id']}: needs a way of {', '.join(WAYS)} and its proof")
        files = re.findall(r"\btests/[\w./-]*\w", proof)
        if way == "test" and not (files and all(
                exists(os.path.join(ROOT, f)) for f in files)):
            out.append(f"{x['id']}: proven by a test it has to name, one that is there")
        if field(c, "finding") in ("seen", "fixed"):
            out.append(f"{x['id']}: a difference not held against the original cannot be "
                       "Proven")
    return out


def problems(checks, runs, exists=os.path.exists, closures=()):
    """What is wrong with the records, one line each."""
    out = []
    ids = collections.Counter(c["id"] for c in checks)
    out += [f"{i}: there are {n} checks with this ID" for i, n in ids.items() if n > 1]
    seen = collections.Counter(r["run_id"] + " " + r["case_id"] + " " + r["variant"]
                               for r in runs)
    out += [f"run {k}: recorded {n} times" for k, n in seen.items() if n > 1]
    matched = collections.defaultdict(lambda: collections.defaultdict(set))
    differed = collections.defaultdict(set)
    for r in runs:
        name = f"run {r['run_id']} of {r['case_id']}"
        if r["case_id"] not in ids:
            out.append(f"{name}: no such check")
        if r["status"] not in STATUSES:
            out.append(f"{name}: unknown status {r['status']!r}")
        if not r["evidence"].strip() or not r["openbc_build"].strip():
            out.append(f"{name}: needs its evidence and the build it was made with")
        if not r["mission"].strip() or not r["system"].strip():
            out.append(f"{name}: needs its mission and map")
        elif "," in r["system"] and r["status"] in ("Matched", "Different"):
            out.append(f"{name}: compares different maps ({r['system']})")
        if field(r, "scene"):
            try:
                setup = scenes.find(field(r, "scene"))["setup"]
                if (r["mission"], r["system"]) != (setup["mission"], str(setup["map"])):
                    out.append(f"{name}: its scene is {setup['mission']} on map "
                               f"{setup['map']}, not {r['mission']} on {r['system']}")
            except ValueError as error:
                out.append(f"{name}: {error}")
            if any(field(r, x) for x in SETUP):
                out.append(f"{name}: its scene says the inputs, expected result and "
                           "tolerance; leave them out")
        alike = tuple(field(r, x) for x in ALIKE)
        if r["status"] == "Matched" and not lacking(r):
            matched[r["case_id"]][alike].add(field(r, "pair"))
        if r["status"] == "Different":
            differed[r["case_id"]].add(alike)
    for c in checks:
        if c["status"] not in STATUSES:
            out.append(f"{c['id']}: unknown status {c['status']!r}")
        if c["milestone"] not in MILESTONES:
            out.append(f"{c['id']}: unknown milestone {c['milestone']!r}")
        finding, build = field(c, "finding"), field(c, "build")
        if finding and finding not in FINDINGS:
            out.append(f"{c['id']}: unknown finding {finding!r}")
        if bool(finding) != bool(build):
            out.append(f"{c['id']}: a finding and its build come together")
        if c["status"] == "Different" and finding != "seen":
            out.append(f"{c['id']}: Different is a finding seen; once fixed it is In progress")
        if finding == "seen" and c["status"] == "Matched":
            out.append(f"{c['id']}: a difference not fixed cannot be Matched")
        if finding == "fixed" and c["status"] == "Matched":
            out.append(f"{c['id']}: a fix not held against the original cannot be Matched")
        if c["hook"] and not exists(os.path.join(ROOT, c["hook"])):
            out.append(f"{c['id']}: {c['hook']} is gone")
        if c["status"] != "Open" and not c["evidence"].strip():
            out.append(f"{c['id']}: {c['status']} needs evidence")
        # A pair that differed counts against the others like it.
        most = max((len(pairs) for alike, pairs in matched[c["id"]].items()
                    if alike not in differed[c["id"]]
                    and (finding != "checked"
                         or alike[ALIKE.index("openbc_build")].split()[:1] == [build])),
                   default=0)
        if c["status"] == "Matched" and most < REPEATS:
            out.append(f"{c['id']}: Matched takes {REPEATS} matching pairs of one variant, "
                       f"build and setup and none that differs, there are {most}")
    return out + closure_problems(checks, closures, exists)


def cell(text):
    return text.replace("|", "\\|").replace("\n", " ")


def count_table(checks, key, names):
    lines = ["| | Checks | " + " | ".join(STATUSES) + " |",
             "|---|" + "---:|" * (len(STATUSES) + 1)]
    for name, title in names:
        n = collections.Counter(c["status"] for c in checks if c[key] == name)
        lines.append(f"| {title} | {sum(n.values())} | "
                     + " | ".join(str(n[s] or "") for s in STATUSES) + " |")
    n = collections.Counter(c["status"] for c in checks)
    lines.append(f"| **All** | **{len(checks)}** | "
                 + " | ".join(f"**{n[s]}**" if n[s] else "" for s in STATUSES) + " |")
    return lines


def status_page(checks, runs, closures=()):
    lines = ["# Stock parity: where it stands", "",
             "Written by `python tools/validation.py report`. Do not edit; change "
             "[checks.csv](checks.csv) or [runs.csv](runs.csv).", "",
             f"**{sum(c['status'] in CLOSED for c in checks)} of {len(checks)} checks are "
             f"closed.** {len(runs)} runs are on record.", "", "## By milestone", ""]
    lines += count_table(checks, "milestone",
                         [(m, f"{m} {t}") for m, t in MILESTONES.items()])
    for finding, title in FINDINGS.items():
        some = [c for c in checks if field(c, "finding") == finding]
        if some:
            lines += ["", f"## {title}", "", "| Check | | Build | What is known | Issue |",
                      "|---|---|---|---|---|"]
            lines += [f"| {c['id']} | {cell(c['action'])} | {cell(c['build'])} | "
                      f"{cell(c['evidence'])} | {'#' + c['issue'] if c['issue'] else ''} |"
                      for c in some]
    if closures:
        action = {c["id"]: c["action"] for c in checks}
        lines += ["", "## Proven", "", "| Check | | Way | With what |", "|---|---|---|---|"]
        lines += [f"| {x['id']} | {cell(action.get(x['id'], ''))} | {cell(x['way'])} | "
                  f"{cell(x['proof'])} |" for x in closures]
    for status, title in (("Inconclusive", "Could not be settled yet"),
                          ("In progress", "Under way"), ("Matched", "Matched"),
                          ("Deviation", "Different on purpose"), ("Excluded", "Excluded")):
        some = [c for c in checks
                if c["status"] == status and not field(c, "finding")]
        if not some:
            continue
        lines += ["", f"## {title}", "", "| Check | | What is known | Issue |",
                  "|---|---|---|---|"]
        lines += [f"| {c['id']} | {cell(c['action'])} | {cell(c['evidence'])} | "
                  f"{'#' + c['issue'] if c['issue'] else ''} |" for c in some]
    lines += ["", "## Latest runs", "", "| Run | Check | Date | Build | Result | |",
              "|---|---|---|---|---|---|"]
    lines += [f"| {r['run_id']} | {r['case_id']} | {r['date']} | {r['openbc_build']} | "
              f"{r['status']} | {cell(r['actual'])} |" for r in runs[-20:]]
    return "\n".join(lines) + "\n"


def checklist_page(checks):
    lines = ["# Stock parity: every check", "",
             "Written by `python tools/validation.py report`. Do not edit; change "
             "[checks.csv](checks.csv)."]
    group = None
    for c in checks:
        if c["group"] != group:
            group = c["group"]
            lines += ["", f"## {group}", "", "| Check | Do | Expect | Start from | Status |",
                      "|---|---|---|---|---|"]
        start = [f"[{c['source']}]({REFERENCE}{c['ref']})"] if c["ref"] else []
        if c["hook"]:
            start.append(f"[{os.path.basename(c['hook'])}](../../{c['hook']})")
        lines.append(f"| {c['id']} | {cell(c['action'])} | {cell(c['grade'])} | "
                     f"{', '.join(start)} | {c['status']} |")
    return "\n".join(lines) + "\n"


def main():
    if len(sys.argv) != 2 or sys.argv[1] not in ("report", "check"):
        sys.exit(__doc__)
    checks, runs = load("checks.csv"), load("runs.csv")
    closures = load("closures.csv")
    wrong = problems(checks, runs, closures=closures)
    pages = {"STATUS.md": status_page(checks, runs, closures), "CHECKLIST.md": checklist_page(checks)}
    for name, text in pages.items():
        path = os.path.join(HOME, name)
        if sys.argv[1] == "report":
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
            continue
        try:
            with open(path, encoding="utf-8") as f:
                current = f.read() == text
        except OSError:
            current = False
        if not current:
            wrong.append(f"{name} is out of date: run tools/validation.py report")
    for line in wrong:
        print(line)
    cannot = collections.defaultdict(list)     # one line for each reason, not for each run
    for r in runs:
        if r["status"] == "Matched" and lacking(r):
            cannot[lacking(r)].append(f"{r['run_id']} of {r['case_id']}")
    for why, some in cannot.items():
        print(f"note: {len(some)} matching runs cannot close their check, as one {why}: "
              f"{some[0]} ... {some[-1]}")
    print(f"{len(checks)} checks, {len(runs)} runs, {len(wrong)} problems")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
