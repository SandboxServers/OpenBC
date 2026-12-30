#!/usr/bin/env python3
"""Is a scene the same undrawn? Three drawn originals against three undrawn ones.

    python tools/proof_judge.py DRAWN_AND_UNDRAWN_ROOT --book verdicts.tsv
        [--list undrawn-scenes] [--proven proven-scenes] [--skip SCENE ...] [SCENE ...]

Under ROOT the run folders are named p[de]-*-SCENE-stock-client* (drawn) and
pu-*-SCENE-stock-client* (undrawn). The first three of each that count are taken: not
spoiled, flown by a machine that may be believed (stock_controls.untrusted), within the
limits and valid; a drawn one on this PC also under the drawn rule. Each undrawn run is
held against the three drawn ones. PROVEN takes all three MATCHED; a difference another
undrawn run repeats makes the scene NOT PROVEN, anything else leaves it UNDECIDED. The
verdict is added to --book, a scene already there is not judged again, and a PROVEN one
is added to --list and to --proven.

--six is for a scene three of each left UNDECIDED, the one extension there is (29 Dec):
the first six of each that count, judged once, into a book of its own. A value is covered
if at least two drawn runs showed it; PROVEN if every undrawn run matches, NOT PROVEN if
the same difference shows in two or more undrawn runs; anything else stays UNDECIDED for
good and the scene stays drawn. A scene proven on three is not judged again this way.

NOT PROVEN over more than one machine is judged again machine by machine
(stock_controls.on_same_machine), and where one of them has fewer drawn or undrawn runs
than the proof takes and none differs, the book says NEEDS AN ORIGINAL FROM THE SAME
MACHINE. The scene is then unfinished, and judged again when asked. So of the undrawn runs that count, those of the
drawn originals' machine are taken first, by name. A book row whose reason begins with
'superseded' counts no longer: the scene is judged again.

Two lists: --list (undrawn-scenes) says what may be flown undrawn, --proven (proven-scenes,
beside --list unless named) says whose results count in full. A PROVEN row marked
superseded takes its scene off --proven and nothing else, until a new PROVEN puts it back;
--also names further books whose PROVEN rows stand too (the --six book, when judging three).
"""
import argparse
import collections
import contextlib
import glob
import io
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import scenes
import stock_controls as grader

EACH = 3
EXTENDED = 6


def outside_drawn_rule(about, folder):
    """Why a drawn run on this PC does not count, whatever its trust says."""
    if about.get("machine") == "this-pc" and about.get("no_draw") is None \
            and not about.get("speed") and not grader.drawn_baseline(about, folder):
        return "outside the drawn rule (pictures, or a halt)"
    return None


def not_of_the_scene(steps, about):
    """Why the record itself does not count: none, another version's, or invalid."""
    if not steps:
        return "no steps"
    try:
        flown = scenes.find(about["scene"])
    except ValueError as error:
        return str(error)
    return grader.invalid(steps, flown, False)


def counted(root, pattern, scene, each=EACH):
    """The first runs of a kind that count, and why the others do not."""
    good, bad = [], []
    for folder in sorted(glob.glob(os.path.join(root, f"{pattern}-*-{scene}-stock-client*"))):
        steps, about = grader.load(folder)
        if str(about.get("scene", "")).split(" ")[0] != scene:
            continue
        mod = grader.modded(about)
        why = (f"flown with a mod, {mod}" if mod else None) \
            or grader.spoiled(about) or grader.untrusted(about, folder) or grader.outside_limit(about) \
            or outside_drawn_rule(about, folder) or not_of_the_scene(steps, about)
        if why:
            bad.append(f"{os.path.basename(folder)}: {why}")
        else:
            good.append(folder)
    return good[:each], bad


def near(root, scene, drawn, each=EACH):
    """counted() of the undrawn runs, those flown where the drawn ones were ahead of the
    rest. Nothing of a verdict goes into the choice."""
    good, bad = counted(root, "pu", scene, None)
    if drawn:
        there = {grader.flown_on(grader.load(x)[1]) for x in drawn}
        good = sorted(good, key=lambda x: grader.flown_on(grader.load(x)[1]) not in there)
    return good[:each], bad


def judge(drawn, undrawn, repeat=False):
    """With repeat (--six), only a difference itself seen in two undrawn runs disproves:
    one run the grader calls DIFFERENT on its own does not."""
    verdicts, text, seen = [], "", collections.Counter()
    for i in range(len(undrawn)):
        out, found = io.StringIO(), {}
        with contextlib.redirect_stdout(out):
            verdicts.append(grader.compare(drawn[0], undrawn[i], drawn[1:], None, True,
                                           [x for j, x in enumerate(undrawn) if j != i],
                                           found=found))
        text += out.getvalue()
        seen.update((step, reading, way) for (step, reading), way in found.items())
    if repeat:
        twice = sorted((k for k, n in seen.items() if n >= 2), key=str)
        if twice:
            step, reading, way = twice[0]
            return "NOT PROVEN", (f"in {seen[twice[0]]} of {len(undrawn)}: step {step + 1}, "
                                  f"{reading} ({way}); {len(twice)} differences repeat")
    elif grader.DIFFERENT in verdicts:
        first = next((x.strip() for x in text.splitlines()
                      if x.startswith("          ") and "(unclear)" not in x), "")
        return "NOT PROVEN", f"{verdicts.count(grader.DIFFERENT)} of {len(undrawn)}: {first}"
    if grader.NO_COMPARISON in verdicts:
        return "NO COMPARISON", next((x.strip() for x in text.splitlines()
                                      if "NO COMPARISON" in x), "")
    if set(verdicts) != {grader.MATCHED}:
        return "UNDECIDED", " ".join(verdicts)
    return "PROVEN", " ".join(verdicts)


def same_machine(verdict, why, root, scene, drawn, undrawn, repeat):
    """(verdict, why, the drawn runs it rests on) of a NOT PROVEN."""
    each = len(drawn)

    def about(runs):
        return [(f, grader.load(f)[1]) for f in runs]

    def again(theirs, mine):
        if len(theirs) < each or len(mine) < each:
            return None
        return (*judge(theirs[:each], mine, repeat), theirs[:each])

    results = grader.on_same_machine(about(counted(root, "p[de]", scene, None)[0]),
                                     about(undrawn), again, about(drawn))
    if results is None:
        return verdict, why, drawn
    word, rests, lacking = grader.by_machine(results, lambda r: r[0], "NOT PROVEN", "PROVEN")
    if word == grader.ELSEWHERE:
        return word, f"too few on {', '.join(lacking)}; beside others: {why}", drawn
    said = "; ".join(f"on {m}: {r[1]}" for m, r in rests)
    return word, said, [f for _, r in rests for f in r[2]]


def add_to_list(path, scene):
    have = b""
    if os.path.exists(path):
        with open(path, "rb") as f:
            have = f.read()
    if scene.encode() in have.split():
        return
    end = b"\r\n" if b"\r\n" in have else b"\n"
    with open(path, "ab") as f:
        f.write((b"" if have.endswith(b"\n") or not have else end) + scene.encode() + end)


def rows_of(path):
    if not path or not os.path.exists(path):
        return []
    with open(path, encoding="utf-8") as f:
        return [x.rstrip("\r\n").split("\t") for x in f if x.strip()]


def replaced(row):
    return len(row) > 3 and row[3].startswith("superseded")


def unproven(books):
    """Scenes whose proof was superseded and that no book proves anew."""
    rows = [row for book in books for row in rows_of(book) if row[2:3] == ["PROVEN"]]
    standing = {row[0] for row in rows if not replaced(row)}
    return {row[0] for row in rows if replaced(row)} - standing


def take_off_list(path, scenes_):
    with open(path, "rb") as f:
        lines = f.read().splitlines(keepends=True)
    keep = [x for x in lines if x.strip().decode() not in scenes_]
    if keep != lines:
        with open(path + ".new", "wb") as f:
            f.write(b"".join(keep))
        os.replace(path + ".new", path)


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("root")
    ap.add_argument("scenes", nargs="*")
    ap.add_argument("--book", required=True)
    ap.add_argument("--list")
    ap.add_argument("--proven")
    ap.add_argument("--also", nargs="*", default=[])
    ap.add_argument("--six", action="store_true")
    ap.add_argument("--skip", nargs="*", default=[])
    a = ap.parse_args(argv)
    if a.six and not a.scenes:
        ap.error("--six takes the scenes three of each left UNDECIDED, by name")
    each = EXTENDED if a.six else EACH
    done, unsettled = set(), set()
    for row in rows_of(a.book):
        if len(row) > 3 and row[2] == grader.ELSEWHERE:
            unsettled.add((row[0], row[3]))     # unfinished: judged again
        elif not replaced(row):
            done.add(row[0])
    if a.list and not a.proven:
        a.proven = os.path.join(os.path.dirname(a.list), "proven-scenes")
    if a.proven and os.path.exists(a.proven):
        take_off_list(a.proven, unproven([a.book, *a.also]))
    for scene in a.scenes or sorted(scenes.SCENES):
        if scene in done or scene in a.skip:
            continue
        drawn, bad_drawn = counted(a.root, "p[de]", scene, each)
        undrawn, bad_undrawn = near(a.root, scene, drawn, each)
        if len(drawn) < each or len(undrawn) < each:
            if drawn or undrawn or bad_drawn or bad_undrawn:
                print(f"{scene} waiting: {len(drawn)} drawn, {len(undrawn)} undrawn count; "
                      + "; ".join((bad_drawn + bad_undrawn)[:2]))
            continue
        verdict, why = judge(drawn, undrawn, a.six)
        if verdict == "NOT PROVEN":
            verdict, why, drawn = same_machine(verdict, why, a.root, scene, drawn, undrawn, a.six)
        # asked anew: nothing writes the reason into a run's record
        halted = [os.path.basename(x) for x in drawn
                  if "over 500" in str(grader.drawn_baseline(grader.load(x)[1], x))]
        if halted:
            why = why[:200] + "; drawn with a halt over 500 ms: " + " ".join(halted)
        if verdict == grader.ELSEWHERE and (scene, why[:400]) in unsettled:
            print(scene, verdict, "as before")
            continue
        with open(a.book, "a", encoding="utf-8") as f:
            f.write("\t".join([scene, time.strftime("%H:%M"), verdict, why[:400],
                               " ".join(os.path.basename(x) for x in drawn + undrawn)]) + "\n")
        if verdict == "PROVEN":
            for path in (a.list, a.proven):
                if path:
                    add_to_list(path, scene)
        print(scene, verdict, why[:160], flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
