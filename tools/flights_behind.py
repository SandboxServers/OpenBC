#!/usr/bin/env python3
"""Which flights the records rest on, for the telemetry store to keep whole.

    python tools/flights_behind.py ROOT [ROOT...] --queue queue.json --out list.csv [--case ID]

ROOT holds recordings. Without --case: every closed check's runs and proofs (the original's
baselines are named in the same lines) and every open check's runs that found a difference.
--case ID: only that check's, to run whenever a check is closed.
A name in a record that matches no folder under a ROOT is printed, not dropped silently.
"""

import argparse
import collections
import csv
import json
import os
import pathlib
import re

import validation

DOCS = pathlib.Path(__file__).resolve().parents[1] / "docs" / "validation"
FLIGHT_FILES = {"run.json", "steps.json", "alpha.log", "server.log"}


def folders(roots):
    """Every recording folder under the roots, by name. Junctions are walked once."""
    found, seen = collections.defaultdict(list), set()
    for root in roots:
        for path, below, files in os.walk(root):
            real = os.path.realpath(path)
            if real in seen:
                below[:] = []
                continue
            seen.add(real)
            early = (re.search(r"-(stock|ours)$", path)      # the first lab runs' folders
                     and any(n.endswith(".log") for n in files))
            if path != root and (early or FLIGHT_FILES & set(files)):  # a root's own stray log
                found[os.path.basename(path).lower()].append(path)
                below[:] = []
    return found


def named(text, found):
    """The flight folders a record's text names, and the names it gives that are none."""
    hits, missed = set(), set()
    before = None
    text = re.sub(r"([\w.\[\]-]+?)-(stock|ours)(-client)? and -(stock|ours)(-client)?",
                  r"\1-\2\3 \1-\4\5", text)        # "x-stock-client and -ours-client"
    text = re.sub(r"([A-Za-z]+)(?:(\d+)\.\.(\d+)|\[(\d+)-(\d+)\])(-[\w-]+)",
                  lambda m: " ".join(f"{m[1]}{i}{m[6]}"         # "rfm1..3-x", "TE[1-6]-x"
                                     for i in range(int(m[2] or m[4]), int(m[3] or m[5]) + 1)),
                  text)
    for token in re.findall(r"[A-Za-z0-9_.*/\\:-]+", text):
        word = token.replace("\\", "/").rstrip(".:/").rsplit("/", 1)[-1].lower()
        if word.startswith("-") and before:             # "x-stock-client and -ours-client"
            word = re.sub(r"-(stock|ours)(-client)?$", "", before) + word
        if not re.search(r"-(stock|ours)\b|-\*", word):
            continue
        before = word
        shape = re.escape(word).replace(r"\*", "[^/]*") + "(-client)?$"
        match = [name for name in ([word] if word in found else found) if re.match(shape, name)]
        if match:
            hits.update(match)
        else:
            missed.add(word)
    return hits, missed


def audited(text, found):
    """The same for the listings an audit's line names (".../packets-audit.txt")."""
    hits, missed = set(), set()
    for listing in re.findall(r"(?:[A-Za-z]:)?/[^ ,;)]+?audit[^ ,;)]*\.txt", text):
        if os.path.exists(listing):
            with open(listing, encoding="utf-8", errors="replace") as f:
                more = named(f.read(), found)
            hits |= more[0]
            missed |= more[1]
        else:
            missed.add(listing)
    return hits, missed


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("roots", nargs="+")
    ap.add_argument("--queue", help="the farm's queue.json, for job numbers")
    ap.add_argument("--out", required=True)
    ap.add_argument("--case")
    args = ap.parse_args()

    def table(name):
        with open(DOCS / name, encoding="utf-8", newline="") as f:
            return list(csv.DictReader(f))

    status = {c["id"]: c["status"] for c in table("checks.csv")}
    texts = []                                                  # (why, case, text)
    for r in table("runs.csv"):
        closed = status.get(r["case_id"]) in validation.CLOSED
        if closed or r["status"] == "Different" or args.case:
            why = "closed check" if closed else "open difference"
            texts.append((why, r["case_id"], r["evidence"] + " " + r["run_id"]))
    for c in table("closures.csv"):
        texts.append(("proof of a closed check", c["id"], c["proof"]))
    if args.case:
        texts = [t for t in texts if t[1] == args.case]

    found = folders(args.roots)
    jobs = {}
    if args.queue:
        for ident, job in json.load(open(args.queue, encoding="utf-8")).items():
            if job.get("name"):
                jobs.setdefault(job["name"].lower(), []).append(ident)

    rows, lost = {}, collections.defaultdict(set)
    for why, case, text in texts:
        hits, missed = named(text, found)
        more = audited(text, found)
        hits |= more[0]
        missed |= more[1]
        lost[case] |= missed
        if not hits and not missed:
            lost[case].add("(a line naming no flight folder)")
        for name in hits:
            for path in found[name]:
                row = rows.setdefault(path, {"cases": set(), "why": set()})
                row["cases"].add(case)
                row["why"].add(why)

    with open(args.out, "w", encoding="utf-8", newline="") as f:
        out = csv.writer(f)
        out.writerow(["folder", "jobs", "telemetry_file", "why", "cases", "path"])
        for path, row in sorted(rows.items()):
            name = os.path.basename(path)
            out.writerow([name, " ".join(jobs.get(name.lower(), [])),
                          "yes" if any(pathlib.Path(path).glob("telemetry-*")) else "no",
                          "; ".join(sorted(row["why"])), " ".join(sorted(row["cases"])), path])
    print(f"{len(rows)} flight folders -> {args.out}")
    for case in sorted(lost):
        if lost[case]:
            print(f"not found, {case}: {' '.join(sorted(lost[case])[:6])}")


if __name__ == "__main__":
    main()
