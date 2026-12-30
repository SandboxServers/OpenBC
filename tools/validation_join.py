"""Join another branch's validation records into this one, during a merge.

    git merge --no-ff --no-commit BRANCH
    python tools/validation_join.py
    python tools/validation.py screen
    python tools/validation.py report
    python tools/validation.py check

A line by line merge does not work on these three files. runs.csv gets new rows at its
end from everybody, and a new column changes every line: kept from both sides, the table
is there twice. So each is merged by what it holds, from the common ancestor, HEAD and
MERGE_HEAD:

    runs.csv     by run (case, number and variant) and column
    checks.csv   by check and column; evidence both sides added to is put together
    scenes.json  scene by scene

What both sides changed differently is named and left for a person, and the command
fails. The pages made from the records are not merged: take either side and run report.
"""
import argparse
import csv
import io
import json
import os
import re
import subprocess
import sys

from validation_screen import records_of

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RUNS = "docs/validation/runs.csv"
CHECKS = "docs/validation/checks.csv"
SCENES = "docs/validation/scenes.json"


def table(text):
    """The head and the rows of a csv file."""
    rows = [next(csv.reader(io.StringIO(r, newline=""))) for r in records_of(text)
            if r.strip()]
    return rows[0], rows[1:]


def written(head, rows):
    out = io.StringIO()
    writer = csv.writer(out, lineterminator="\n")
    writer.writerow(head)
    writer.writerows(rows)
    return out.getvalue()


def join_runs(base, ours, theirs):
    """The merged file and what a person has to decide. A run is its case, its number
    and its variant, and each column of it is held against the common ancestor. A side
    may have columns that the others have not got yet, at the end."""
    tables = [table(t) for t in (base, ours, theirs)]
    head = max((t[0] for t in tables), key=len)
    for other, _ in tables:
        if other != head[:len(other)]:
            raise ValueError(f"{RUNS}: the columns of the sides differ in more than new ones")
    at = [head.index(n) for n in ("case_id", "run_id", "variant")]
    sides, wrong = [], []
    for _, rows in tables:
        of = {}
        for row in rows:
            row = row + [""] * (len(head) - len(row))
            name = tuple(row[i] for i in at)
            if name in of:
                wrong.append(f"{RUNS}: twice on one side: run {' '.join(name)}")
            of[name] = row
        sides.append(of)
    b, o, t = sides
    out = []
    for name in list(o) + [n for n in t if n not in o]:
        was, mine, their = b.get(name), o.get(name), t.get(name)
        said = f"{RUNS}: run {' '.join(name).strip()}"
        if mine is None or their is None:
            there = mine or their
            if was is None:
                out.append(there)               # new on one side
            elif there != was:                  # the other side removed it
                wrong.append(said + (" was changed here and removed there" if mine
                                     else " was removed here and changed there"))
                if mine:
                    out.append(mine)
            continue
        merged = list(mine)
        for c, column in enumerate(head):
            x, y, z = (was[c] if was else ""), mine[c], their[c]
            if y == z or z == x:
                continue
            if y == x:
                merged[c] = z
            else:
                wrong.append(f"{said}, {column}: here {y!r}, there {z!r}")
        out.append(merged)
    return written(head, out), wrong


def join_checks(base, ours, theirs):
    (head, b), (ho, o), (ht, t) = (table(x) for x in (base, ours, theirs))
    if not head == ho == ht:
        raise ValueError(f"{CHECKS}: the columns of the sides differ")
    b, t_of = {r[0]: r for r in b}, {r[0]: r for r in t}
    out = {r[0]: r for r in o}
    order, wrong = [r[0] for r in o], []
    before = None
    for row in t:                                   # in their order: what is new stays put
        i = row[0]
        was, mine = b.get(i), out.get(i)
        if mine is None:
            if was is None:
                out[i] = row
                order.insert(order.index(before) + 1 if before in order else len(order), i)
            elif row != was:
                wrong.append(f"{CHECKS}: {i} was removed here and changed there")
        elif row not in (mine, was):
            if mine == was:
                out[i] = row
            else:
                merged = list(mine)
                for c, column in enumerate(head):
                    x, y, z = (was[c] if was else ""), mine[c], row[c]
                    if y == z or z == x:
                        continue
                    if y == x:
                        merged[c] = z
                    elif column == "evidence" and y.startswith(x) and z.startswith(x):
                        merged[c] = f"{y} {z[len(x):].strip()}".strip()
                    else:
                        wrong.append(f"{CHECKS}: {i}, {column}: both sides changed it")
                out[i] = merged
        before = i
    for i, was in b.items():                        # what they removed
        if i not in t_of and i in out:
            if out[i] == was:
                del out[i]
            else:
                wrong.append(f"{CHECKS}: {i} was changed here and removed there")
    return written(head, [out[i] for i in order if i in out]), wrong


def scenes_of(text):
    """The file's opening, and each scene's own text and value."""
    text = text.replace("\r\n", "\n")
    decoder, space = json.JSONDecoder(), re.compile(r"[\s,]*")
    i = text.index("{") + 1
    opening, scenes = None, {}
    while True:
        i = space.match(text, i).end()
        if text[i] == "}":
            break
        name, j = decoder.raw_decode(text, i)
        j = space.match(text, text.index(":", j) + 1).end()
        value, end = decoder.raw_decode(text, j)
        if opening is None:
            opening = text[:text.rfind("\n", 0, i) + 1]
        scenes[name] = ("  " + text[i:end], value)
        i = end
    return opening or "{\n", scenes


def join_scenes(base, ours, theirs):
    (_, b), (opening, o), (_, t) = (scenes_of(x) for x in (base, ours, theirs))
    out, wrong = dict(o), []
    value = lambda scenes, name: scenes[name][1] if name in scenes else None
    for name in list(t) + [n for n in b if n not in t]:
        was, mine, their = value(b, name), value(o, name), value(t, name)
        if their in (mine, was):
            continue
        if mine != was:
            wrong.append(f"{SCENES}: {name}: both sides changed it")
        elif their is None:
            del out[name]
        else:
            out[name] = t[name]
    return opening + ",\n".join(text for text, _ in out.values()) + "\n}\n", wrong


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--root", default=ROOT, help="the repository (default: this one)")
    root = parser.parse_args().root

    def git(*words):
        done = subprocess.run(["git", "-C", root, *words], capture_output=True)
        if done.returncode:
            sys.exit(f"git {' '.join(words)}: {done.stderr.decode(errors='replace').strip()}")
        return done.stdout.decode("utf-8")

    theirs = git("rev-parse", "--verify", "MERGE_HEAD").strip()
    base = git("merge-base", "HEAD", theirs).strip()
    wrong = []
    for path, join in ((RUNS, join_runs), (CHECKS, join_checks), (SCENES, join_scenes)):
        there, was = git("show", f"{theirs}:{path}"), git("show", f"{base}:{path}")
        if there == was:                            # nothing of theirs: ours stands
            continue
        text, said = join(was, git("show", f"HEAD:{path}"), there)
        with open(os.path.join(root, path), "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        wrong += said
        if not said:
            git("add", path)
        print(f"{path}: joined" + (f", {len(said)} to decide" if said else ""))
    for line in wrong:
        print(line)
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
