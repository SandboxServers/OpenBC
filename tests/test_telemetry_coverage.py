#!/usr/bin/env python3
"""Hold docs/telemetry to the code: every event told is listed and every listed event is
told; every source file has a row in the coverage table that is true."""

import os
import re
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")

# Where an event's name stands in C: TEL("x", ...), a helper given one, or a name chosen
# between two on the spot.
NAMED = (r'\bTEL\(\s*(?:\w+\s*\?\s*)?"([a-z][a-z_.]+)"(?:\s*:\s*"([a-z][a-z_.]+)")?',
         r'\b(?:bc_tel_message|tell_message|bc_stel_queued)\(\s*(?:[^;"]*\?\s*)?'
         r'"([a-z][a-z_.]+)"(?:\s*:\s*"([a-z][a-z_.]+)")?',
         r'\bbc_tel_emit\(\s*"([a-z][a-z_.]+)"',
         r'\bput_row_start\([^;]*?"([a-z][a-z_.]+)"\)')


def read(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return f.read()


def sources():
    for path, _, names in os.walk(os.path.join(ROOT, "src")):
        for name in names:
            full = os.path.relpath(os.path.join(path, name), ROOT).replace(os.sep, "/")
            if name.endswith(".c") and not full.startswith("src/toml/"):
                yield full


def events_in(text):
    # comments of both kinds say nothing; texts in quotes stay as they are
    text = re.sub(r"""("(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*')|/\*.*?\*/|//[^\n]*""",
                  lambda m: m[1] or "", text, flags=re.S)
    return {name for pattern in NAMED for found in re.finditer(pattern, text)
            for name in found.groups() if name}


def listed_events(page):
    return set(re.findall(r"^\| `([a-z_.]+)` \|", page, re.M))


def rows(page):
    return dict(re.findall(r"^\| (src/\S+\.c) \| (told|todo|none) \|", page, re.M))


def problems(code, events_page, coverage_page):
    """code: {path: text}. What the two pages get wrong about it."""
    wrong = []
    told = {path: events_in(text) for path, text in code.items()}
    every = set().union(*told.values()) if told else set()
    listed = listed_events(events_page)
    wrong += [f"told but not listed: {x}" for x in sorted(every - listed)]
    wrong += [f"listed but not told: {x}" for x in sorted(listed - every)]
    table = rows(coverage_page)
    wrong += [f"no row: {x}" for x in sorted(set(code) - set(table))]
    wrong += [f"row for no file: {x}" for x in sorted(set(table) - set(code))]
    for path, state in sorted(table.items()):
        if path not in code:
            continue
        # log.c tells through the hook it is given, wire.c under the name it is given
        tells = bool(told[path]) or "g_hook(" in code[path] or "TEL(event" in code[path]
        if tells != (state == "told"):
            wrong.append(f"{path} is marked {state} and tells {'something' if tells else 'nothing'}")
    return wrong


def main():
    code = {path: read(path) for path in sources()}
    events = read("docs", "telemetry", "events.md")
    coverage = read("docs", "telemetry", "coverage.md")
    checks = []

    real = problems(code, events, coverage)
    checks.append(("the pages are true", not real, "\n".join(real)))
    # The same check with something taken away from each side has to say so.
    some = "src/server/server_send.c"
    less = dict(code)
    less[some] = "/* TEL(\"msg.giveup\", 1) */"
    checks.append(("a file that stops telling is noticed",
                   any(some in x for x in problems(less, events, coverage)), ""))
    checks.append(("an event off the list is noticed",
                   any("tick" in x for x in problems(
                       code, events.replace("| `tick` |", "| `tock` |"), coverage)), ""))
    checks.append(("a file without a row is noticed",
                   "no row: src/x.c" in problems(dict(code, **{"src/x.c": ""}), events, coverage),
                   ""))

    for name, ok, why in checks:
        print(f"  {'ok  ' if ok else 'FAIL'} {name}")
        if not ok and why:
            print(why)
    print(f"{sum(ok for _, ok, _ in checks)}/{len(checks)} passed")
    return 0 if all(ok for _, ok, _ in checks) else 1


if __name__ == "__main__":
    sys.exit(main())
