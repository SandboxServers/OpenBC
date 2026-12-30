"""The column screen of docs/validation/runs.csv, and the list of scenes proven undrawn.

    python tools/validation.py screen [--flights DIR]... [--shared DIR]

Run it after joining branches. It brings rows of the form from before the column to the
new form, fills screen from the flights' own records where they can be found and say, and
names the rows it could not fill. It also takes over shared/proven-scenes, the list the
lab's proofs are written to, into docs/validation/proven-undrawn.txt.
"""
import collections
import csv
import fnmatch
import glob
import io
import json
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LAB = os.path.join(ROOT, "..", "OBC-wt-lab", "build-win")
COLUMN = "screen"
MARKS = ("run.json", "wire.tsv", "steps.json", "host.json", "join.json")     # a folder of a flight


def proven_undrawn():
    """The scenes of proven-undrawn.txt, those that read the same drawn and undrawn."""
    with open(os.path.join(ROOT, "docs", "validation", "proven-undrawn.txt"), encoding="utf-8") as f:
        return {line.strip() for line in f if line.strip() and not line.startswith("#")}


def seen_undrawn_only(run, proven):
    """Whether a run was flown undrawn on what is not proven to read the same so: it is
    on record and closes nothing. A run of no scene is proven for nothing."""
    name = (run.get("scene") or "").strip().partition(" ")[0]
    return (run.get("screen") or "").strip() == "undrawn" and name not in proven


def places():
    """Where the lab keeps its flights."""
    return [d for d in (LAB, "B:/openbc") if os.path.isdir(d)]


def shared_folder():
    return os.environ.get("OPENBC_SHARED") or os.path.join(LAB, "shared")


def index(tops):
    """Flight folders by their name."""
    found = collections.defaultdict(list)

    def walk(folder, depth):
        try:
            entries = list(os.scandir(folder))
        except OSError:
            return
        if any(e.name in MARKS for e in entries):
            found[os.path.basename(folder)].append(folder.replace("\\", "/"))
            return
        for e in entries:
            if depth < 5 and e.is_dir(follow_symlinks=False) \
                    and not re.match(r"(bin|stock-lab|telemetry|tmp)", e.name):
                walk(e.path, depth + 1)

    for top in tops:
        walk(os.path.abspath(top), 0)
    return found


def flights_of(evidence, folders):
    """The flight folders a run's evidence names, None where one it names is not found
    or cannot be told from another of the same name."""
    roots = re.findall(r"(?:fights[\w-]*|m0-checks)(?=[/,\s]|$)", evidence)
    found, last, lost, beside = [], None, False, ""
    for part in re.split(r"[\s,;()]+", evidence):
        above, _, name = part.rstrip(".:/").rpartition("/")
        if name.startswith("-") and last:       # "x-stock-client, -ours-client"
            name = re.sub(r"-(stock|ours).*$", "", last) + name
        if not re.search(r"stock|ours|-client", name) or name.endswith(".py") \
                or (not above and name in ("stock", "ours")):      # words of a note
            continue
        last, beside = name, above or beside    # "fights-a/x-stock, x-ours": both in fights-a
        ones = [name]
        if re.search(r"[*?\[]", name):         # "TF[1-6]-towwreck-stock-client"
            ones = sorted(n for n in folders if fnmatch.fnmatchcase(n, name)) or [name]
        for one in ones:
            there = folders.get(one) or folders.get(one + "-client") or []
            # the folder written for it, or beside the one before it, is where it has to
            # be; the folders a record only mentions count where none was written
            if beside:
                best = [f for f in there
                        if ("/" + f.rsplit("/", 1)[0]).endswith("/" + beside)]
            elif roots:
                best = [f for f in there if any(f"/{r}/" in f for r in roots)]
            else:
                best = there
            # one folder under two paths is one; two of one name cannot be told apart
            best = list({os.path.normcase(os.path.realpath(f)): f for f in best}.values())
            if len(best) == 1:
                found += best
            else:
                lost = True
    return found, lost


def screen_of(folder):
    """"drawn", "undrawn" or "" (nothing tells) for one flight."""
    try:
        with open(os.path.join(folder, "run.json"), encoding="utf-8") as f:
            about = json.load(f)
    except (OSError, ValueError):
        about = {}
    if "no_draw" in about:
        return "undrawn" if about["no_draw"] is not None else "drawn"
    # what the games' own frame records say: the third column counts what was drawn
    seen = set()
    for path in glob.glob(os.path.join(glob.escape(folder), "*.frames")):
        if os.path.basename(path).startswith("server"):
            continue
        with open(path, encoding="utf-8", errors="replace") as f:
            drew = sorted(int(c[2].strip()) for c in (line.split("\t") for line in f)
                          if len(c) > 2 and c[2].strip().isdigit())
        if drew:
            seen.add("drawn" if drew[len(drew) // 2] else "undrawn")
    return "undrawn" if "undrawn" in seen else "drawn" if seen else ""


def screen_of_run(evidence, folders):
    """One undrawn flight makes the run undrawn; drawn takes all of them to say so."""
    found, lost = flights_of(evidence, folders)
    seen = {screen_of(f) for f in found}
    if "undrawn" in seen:
        return "undrawn"
    return "drawn" if seen == {"drawn"} and not lost else ""


def records_of(text):
    """The text cut into its records, each with its line end; a quoted field may span lines."""
    found, start, quoted = [], 0, False
    for i, ch in enumerate(text):
        if ch == '"':
            quoted = not quoted
        elif ch == "\n" and not quoted:
            found.append(text[start:i + 1])
            start = i + 1
    return found + ([text[start:]] if text[start:] else [])


def bring(path, folders, since):
    """Bring runs.csv to the new form and fill what can be. Gives back what to say and
    whether it went well; a file with rows of neither form is left as it is."""
    with open(path, "rb") as f:
        records = records_of(f.read().decode("utf-8"))
    cut = [next(csv.reader(io.StringIO(r.lstrip("\ufeff"), newline="")), []) for r in records]
    head = cut[0]
    old = [c for c in head if c != COLUMN]
    if COLUMN in head and head[-1] != COLUMN:
        return [f"{path}: {COLUMN} is not its last column"], False
    wrong = [f"{path}, record {n}: {len(row)} columns, neither {len(old)} nor {len(old) + 1}"
             for n, row in enumerate(cut[1:], 2) if len(row) not in (len(old), len(old) + 1)]
    if wrong:
        return wrong, False
    at = {name: i for i, name in enumerate(old)}
    said, filled, brought = [], 0, 0
    for n, (record, row) in enumerate(zip(records, cut)):
        body = record.rstrip("\r\n")
        end = record[len(body):]
        if n == 0:
            if COLUMN not in head:
                records[n] = f"{body},{COLUMN}{end}"
            continue
        short = len(row) == len(old)
        brought += short
        value = "" if short else row[-1]
        if not value:
            value = screen_of_run(row[at["evidence"]], folders)
            filled += bool(value)
        if short:
            records[n] = f"{body},{value}{end}"
        elif value != row[-1]:
            body = body[:-2] if body.endswith('""') else body      # an empty field, quoted
            assert body.endswith(",")
            records[n] = f"{body}{value}{end}"
        if not value and (short or (row[at["status"]] == "Matched" and row[at["date"]] >= since)):
            said.append(f"not filled: run {row[at['run_id']]} of {row[at['case_id']]} "
                        f"({row[at['evidence']][:100]})")
    with open(path, "wb") as f:
        f.write("".join(records).encode("utf-8"))
    return said + [f"{brought} rows brought to the new form, {filled} filled"], True


def names(path):
    """The scenes of a list, None where there is none."""
    try:
        with open(path, encoding="utf-8") as f:
            return [line.split()[0] for line in f if line.split() and not line.startswith("#")]
    except OSError:
        return None


def take_over(ours, shared):
    """Make our list say what the lab's does; the comment at its top stays."""
    theirs, have = names(os.path.join(shared, "proven-scenes")), names(ours)
    if theirs is None or set(theirs) == set(have):
        return []
    with open(ours, encoding="utf-8") as f:
        top = [line for line in f if line.startswith("#")]
    with open(ours, "w", encoding="utf-8", newline="\n") as f:
        f.write("".join(top) + "".join(name + "\n" for name in theirs))
    return ([f"proven-undrawn.txt: added {n}" for n in theirs if n not in have]
            + [f"proven-undrawn.txt: taken off {n}" for n in have if n not in theirs])
