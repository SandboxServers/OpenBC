#!/usr/bin/env python3
"""The stock parity checks: what is left to prove, and what proves the rest.

    python tools/validation.py report     write STATUS.md, CHECKLIST.md and the pages of the checks
    python tools/validation.py standing   first ask what still holds (the lab PC), then write them
    python tools/validation.py check      are the records sound, and those pages current?
    python tools/validation.py screen     after joining branches: fill the column screen of runs.csv
    python tools/validation.py stale REF  which rules rest on source that has changed
    python tools/validation.py digest REF Class::Function[;...]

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
import functools
import glob
import hashlib
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import scenes                                               # noqa: E402

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
import validation_pages                                     # noqa: E402
import validation_screen  # noqa: E402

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
# Whether a run's games drew their screens, column screen of runs.csv: "" where no game
# had one or nothing tells. From SCREEN_FROM a matching run has to say; "none" is for one
# whose games had no screen at all.
SCREENS = ("", "drawn", "undrawn", "none")
SCREEN_FROM = "2026-12-30"
FINDINGS = {"seen": "Seen on a build, not fixed",
            "fixed": "Fix in place, not yet checked against the original",
            "checked": "Fixed, and checked against the original"}
DIGEST = r"\b[0-9a-f]{12}\b"
# The rules of the original, one file a stream in docs/validation/rules, see README.md.
RULE_COLUMNS = ["id", "priority", "source", "digest", "rule", "check", "there", "ours",
                "decides", "proof", "flown", "runs", "agrees", "register", "note"]
RULE_VALUES = {"priority": ("", "high"),
               "there": ("yes", "partly", "no", "not-ours"),
               "decides": ("", "same", "differs", "unread"),
               "flown": ("no", "original", "ours", "both"),
               "agrees": ("", "yes", "no", "unclear")}


def load(name):
    with open(os.path.join(HOME, name), encoding="utf-8", newline="") as f:
        return list(csv.DictReader(f))


def misshapen(name, rows):
    """Lines with more or fewer columns than the table's first line: a comma in a text
    that is not quoted."""
    return [f"{name} line {n}: {'more' if None in row else 'fewer'} columns than the first line has"
            for n, row in enumerate(rows, 2) if None in row or None in row.values()]


proven_undrawn = validation_screen.proven_undrawn
seen_undrawn_only = validation_screen.seen_undrawn_only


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


# What a reader who does not know the project cannot use: file and folder names
JARGON = re.compile(r"\.(py|c|h|cpp|md|csv|tsv|json|log|exe|txt|cfg|ini)\b|\\|fights-|\w/\w+\.")
SUMMARY_LENGTH = 200


def summary_problems(check, ids):
    """What is wrong with a check's summary: the plain words a person reads first."""
    name, summary = check["id"], field(check, "summary").strip()
    if not summary:
        return [] if check["status"] == "Open" else [f"{name}: {check['status']} needs a summary"]
    out = []
    if len(summary) > SUMMARY_LENGTH:
        out.append(f"{name}: a summary is at most {SUMMARY_LENGTH} letters")
    if JARGON.search(summary) or any(re.search(rf"\b{re.escape(i)}\b", summary) for i in ids):
        out.append(f"{name}: a summary names no check, file or folder")
    return out


# Runs from this day on say which commit of ours they were flown with
COMMIT_FROM = "2026-12-29"


def release_problems(releases, checks):
    """releases.csv: one row for each check of a release, written by validation_pages.py."""
    wrong, seen, commits = [], set(), {}
    ids = {c["id"] for c in checks}
    for r in releases:
        where = f"releases.csv {r.get('release')} {r.get('check')}"
        if None in r or any(v is None for v in r.values()) or set(r) != set(validation_pages.COLUMNS):
            wrong.append(f"{where}: its columns are not {', '.join(validation_pages.COLUMNS)}")
            continue
        if (r["release"], r["check"]) in seen:
            wrong.append(f"{where}: twice")
        seen.add((r["release"], r["check"]))
        if r["check"] not in ids:
            wrong.append(f"{where}: no such check")
        # the status of the release, not of today: a check may be reopened later
        if r["status"] not in validation_pages.CLOSED:
            wrong.append(f"{where}: {r['status']!r} is not a closed status")
        if not re.fullmatch(r"[0-9a-f]{12}", r["claim"]):
            wrong.append(f"{where}: claim {r['claim']!r} is not the 12 hex digits validation_pages writes")
        if r["standing"] != "holds":
            wrong.append(f"{where}: standing is {r['standing']!r}, not holds")
        if not re.fullmatch(r"[0-9a-f]{12}", r["commit"]):
            wrong.append(f"{where}: commit {r['commit']!r} is not 12 hex digits")
        elif commits.setdefault(r["release"], r["commit"]) != r["commit"]:
            wrong.append(f"{where}: a release has one commit")
        if not re.fullmatch(r"\d{4}-\d{2}-\d{2}", r["date"]):
            wrong.append(f"{where}: date {r['date']!r} is not YYYY-MM-DD")
        if r["status"] == "Matched" and not r["recorded_proof"].strip():
            wrong.append(f"{where}: a matched check names its recorded proof")
    return wrong


def git(*words):
    try:
        return subprocess.run(["git", "-C", ROOT, *words], capture_output=True, text=True)
    except OSError:
        return None


@functools.lru_cache(maxsize=None)
def is_commit(word):
    """Is this a commit here that others can have: in what is checked out, or on a
    branch of origin? A copy without git or without its history cannot say, and takes
    the word for it."""
    shallow = git("rev-parse", "--is-shallow-repository")
    if not shallow or shallow.returncode or shallow.stdout.strip() != "false":
        return True
    if git("cat-file", "-e", word + "^{commit}").returncode != 0:
        return False
    if git("merge-base", "--is-ancestor", word, "HEAD").returncode == 0:
        return True
    if not git("for-each-ref", "--count=1", "refs/remotes/origin").stdout.strip():
        return True                             # no branches of origin to hold it against
    return bool(git("for-each-ref", "--count=1", "--contains", word,
                    "refs/remotes/origin").stdout.strip())


def names_no_commit(run, commit):
    """Does a run that has to name our commit fail to? One of the original alone says
    "none" for our build."""
    build = field(run, "openbc_build").strip()
    return (field(run, "date") >= COMMIT_FROM and not build.startswith("none")
            and not any(commit(w) for w in re.findall(r"\b[0-9a-f]{7,40}\b", build)))


def problems(checks, runs, exists=os.path.exists, closures=(), commit=is_commit,
             proven=None):
    """What is wrong with the records, one line each."""
    out = []
    ids = collections.Counter(c["id"] for c in checks)
    out += [f"{i}: there are {n} checks with this ID" for i, n in ids.items() if n > 1]
    seen = collections.Counter(r["run_id"] + " " + r["case_id"] + " " + r["variant"]
                               for r in runs)
    out += [f"run {k}: recorded {n} times" for k, n in seen.items() if n > 1]
    matched = collections.defaultdict(lambda: collections.defaultdict(set))
    differed = collections.defaultdict(set)
    proven = proven_undrawn() if proven is None else proven
    unproven = collections.defaultdict(set)     # pairs that match, seen undrawn only
    for r in runs:
        name = f"run {r['run_id']} of {r['case_id']}"
        if r["case_id"] not in ids:
            out.append(f"{name}: no such check")
        if r["status"] not in STATUSES:
            out.append(f"{name}: unknown status {r['status']!r}")
        if not r["evidence"].strip() or not r["openbc_build"].strip():
            out.append(f"{name}: needs its evidence and the build it was made with")
        if names_no_commit(r, commit):
            out.append(f"{name}: its openbc_build names no commit of ours")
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
        if field(r, "screen") not in SCREENS:
            out.append(f"{name}: its screen is {', '.join(SCREENS[1:])} or left out")
        elif r["status"] == "Matched" and not field(r, "screen") and field(r, "date") >= SCREEN_FROM:
            out.append(f"{name}: says whether it was flown with a drawn screen (column screen)")
        if r["status"] == "Matched" and not lacking(r):
            if seen_undrawn_only(r, proven):
                unproven[r["case_id"]].add(field(r, "pair"))
            else:
                matched[r["case_id"]][alike].add(field(r, "pair"))
        if r["status"] == "Different":
            differed[r["case_id"]].add(alike)
    twice = collections.Counter((r["case_id"], r["run_id"], field(r, "variant")) for r in runs)
    out += [f"run {run} of {case}: is in runs.csv {n} times (a join of two forms of the table?)"
            for (case, run, _), n in twice.items() if n > 1]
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
        out += summary_problems(c, {other["id"] for other in checks})
        # A pair that differed counts against the others like it.
        most = max((len(pairs) for alike, pairs in matched[c["id"]].items()
                    if alike not in differed[c["id"]]
                    and (finding != "checked"
                         or alike[ALIKE.index("openbc_build")].split()[:1] == [build])),
                   default=0)
        if c["status"] == "Matched" and most < REPEATS:
            out.append(f"{c['id']}: Matched takes {REPEATS} matching pairs of one variant, "
                       f"build and setup and none that differs, there are {most}"
                       + (f"; {len(unproven[c['id']])} more flew undrawn on what is not proven "
                          "the same undrawn (proven-undrawn.txt)" if unproven[c["id"]] else ""))
    return out + closure_problems(checks, closures, exists)


def rule_files():
    """(stream, first line, columns, rows) for each file of rules."""
    out = []
    for path in sorted(glob.glob(os.path.join(HOME, "rules", "*.csv"))):
        with open(path, encoding="utf-8", newline="") as f:
            first = f.readline().strip()
            reader = csv.DictReader(f)
            rows = list(reader)
        out.append((os.path.basename(path)[:-4], first, reader.fieldnames, rows))
    return out


def difference_problems(text):
    """deliberate-differences.md: a difference's number stands once, in one table."""
    seen = collections.Counter(re.findall(r"^\| *(DIFF-\d+) *\|", text, re.MULTILINE))
    return [f"deliberate-differences.md: {name} is used {n} times"
            for name, n in sorted(seen.items()) if n > 1]


def rule_problems(files, checks, runs, closures=(), root=ROOT):
    """What is wrong with the rules, one line each. The reference is not needed."""
    out = []
    check_ids = {c["id"] for c in checks}
    ran = collections.defaultdict(set)          # what a name in "runs" shows was flown
    for r in runs:
        ran[r["run_id"]] |= {side for side, column in (("original", "reference_build"),
                                                      ("ours", "openbc_build"))
                             if field(r, column)}
    for x in closures:                          # a check proven from recordings of both
        ran[x["id"]] |= {"original", "ours"}
    seen = collections.Counter(r.get("id") for _, _, _, rows in files for r in rows)
    out += [f"rule {i}: there are {n} with this id" for i, n in seen.items() if n > 1]
    for stream, first, columns, rows in files:
        if not re.fullmatch(r"# reference: [0-9a-f]{7,40}", first):
            out.append(f"rules/{stream}.csv: the first line is '# reference: COMMIT'")
        if columns != RULE_COLUMNS:
            out.append(f"rules/{stream}.csv: its columns are {','.join(RULE_COLUMNS)}")
            continue
        for r in rows:
            out += [f"rule {r['id']}: {what}"
                    for what in one_rule(stream, r, check_ids, ran, root)]
    return out


def one_rule(stream, r, check_ids, ran, root):
    if None in r or None in r.values():
        yield "has too many or too few fields"
        return
    if not r["id"].startswith(stream + "-"):
        yield f"an id in this file starts with {stream}-"
    for column, allowed in RULE_VALUES.items():
        if r[column] not in allowed:
            yield f"{column} is one of {', '.join(x or 'empty' for x in allowed)}"
    for column in ("source", "rule"):
        if not r[column].strip():
            yield f"says no {column}"
    if not re.fullmatch(DIGEST, r["digest"]):
        yield "has no digest of its source, see 'validation.py digest'"
    yield from (f"there is no check {c}" for c in r["check"].split() if c not in check_ids)
    there, decides = r["there"], r["decides"]
    if there == "not-ours":
        if not r["note"].strip():
            yield "not-ours takes a note: what shows that the client decides it"
    elif not decides:
        yield "says nothing of how ours decides"
    if there in ("yes", "partly"):
        name, _, function = r["ours"].partition(":")
        path = os.path.join(root, name)
        if not function or not os.path.isfile(path):
            yield "names our file:function"
        else:
            with open(path, encoding="utf-8", errors="replace") as f:
                if function not in f.read():
                    yield f"{name} has no {function}"
    if decides == "same":
        if there == "no":
            yield "what is not there does not decide the same"
        named = re.findall(r"\btests/[\w./-]*\w", r["proof"])
        if not (named or r["proof"].startswith("compared:")):
            yield "same takes a proof: a test, or 'compared: ...'"
        yield from (f"there is no {t}" for t in named
                    if not os.path.exists(os.path.join(root, t)))
    if r["register"] and decides != "differs":
        yield "a difference on purpose has decides=differs"
    names, flown = r["runs"].split(), r["flown"]
    yield from (f"there is no run or proven check {n}" for n in names if n not in ran)
    sides = set().union(*(ran.get(n, set()) for n in names))
    wanted = {"original": {"original"}, "ours": {"ours"},
              "both": {"original", "ours"}}.get(flown, set())
    if wanted - sides:
        yield f"flown={flown}, but its runs do not show that"
    if r["agrees"] in ("yes", "no") and (flown != "both" or not names):
        yield "agrees takes flown=both and the runs it rests on"


def rule_section(files):
    rows = [r for _, _, _, some in files for r in some]
    if not rows:
        return []
    lines = ["", "## Rules of the original", "",
             "From [rules/](rules). The counts say what has been read and compared, not "
             "how much is left.", "",
             "| Stream | Rules | Not there | Decides differently | Unread | Same | "
             "Flown on both | Agreed |", "|---|" + "---:|" * 7]
    for stream, _, _, some in files:
        n = [len(some), sum(r["there"] == "no" for r in some),
             sum(r["decides"] == "differs" for r in some),
             sum(r["decides"] == "unread" for r in some),
             sum(r["decides"] == "same" for r in some),
             sum(r["flown"] == "both" for r in some),
             sum(r["agrees"] == "yes" for r in some)]
        lines.append(f"| {stream} | " + " | ".join(str(x or "") for x in n) + " |")
    open_ = [r for r in rows if r["priority"] == "high" and not r["register"]
             and (r["there"] == "no" or r["decides"] in ("differs", "unread"))]
    if open_:
        lines += ["", "### High priority, not settled", "",
                  "| Rule | | There | Decides |", "|---|---|---|---|"]
        lines += [f"| {r['id']} | {cell(r['rule'])} | {r['there']} | {r['decides']} |"
                  for r in open_]
    return lines


LITERAL = r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\''


def plain(text):
    """Source without its comments. What stands in quotes stays as it is."""
    return re.sub(r'//[^\n]*|/\*.*?\*/|' + LITERAL,
                  lambda m: m[0] if m[0][0] in "\"'" else " ", text, flags=re.S)


def block(text, start):
    """From start to the brace that closes the first one after it, none in quotes counted."""
    depth, at = 1, text.index("{", start) + 1
    for m in re.compile(LITERAL + "|[{}]").finditer(text, at):
        depth += {"{": 1, "}": -1}.get(m[0], 0)
        if not depth:
            return text[start:m.end()]
    return text[start:]


def definitions(reference, name):
    """The texts of a Class::Function (every overload), a Class::constant or a macro."""
    cls, _, member = name.partition("::")
    if not member:                                  # #define NAME, in any file
        found = []
        for path in sorted(glob.glob(os.path.join(reference, "*.[ch]*"))):
            with open(path, encoding="latin-1") as f:
                found += re.findall(r"^[ \t]*#[ \t]*define[ \t]+" + re.escape(name) +
                                    r"\b(?:[^\n]*\\\n)*[^\n]*", plain(f.read()), re.M)
        return found
    files = [os.path.join(reference, cls + e) for e in (".cpp", ".h")]
    files = [f for f in files if os.path.isfile(f)] or sorted(
        glob.glob(os.path.join(reference, "*.cpp")))
    found = []
    for path in files:
        with open(path, encoding="latin-1") as f:
            text = plain(f.read())
        full = re.escape(cls) + "::" + re.escape(member)
        for m in re.finditer(r"^\w[^\n;=(]*?\b" + full + r"\s*\([^;{]*\)[^;{]*\{|"
                             r"^\w[^\n;()]*?\b" + full + r"\s*=[^;]*;", text, re.M):
            found.append(block(text, m.start()) if m[0].endswith("{") else m[0])
        if not found and path.endswith(".h"):       # written inside its class
            m = re.search(r"\bclass\s+" + re.escape(cls) + r"\b[^;{]*\{", text)
            if m:
                inside = block(text, m.start())
                for f in re.finditer(r"\b" + re.escape(member) +
                                     r"\s*\([^;{)]*\)\s*(?:const\s*)?\{", inside):
                    found.append(block(inside, f.start()))
    return found


def source_digest(reference, source):
    """A mark for the text of a rule's source, None if a part of it is not found."""
    texts = []
    for name in source.split(";"):
        some = definitions(reference, name.strip())
        if not some:
            return None
        texts += some
    # White space counts only inside quotes.
    squeezed = "".join(part if i % 2 else re.sub(r"\s+", " ", part)
                       for i, part in enumerate(re.split(f"({LITERAL})", " ".join(texts)))).strip()
    return hashlib.sha256(squeezed.encode("latin-1")).hexdigest()[:12]


def stale(files, reference):
    out = []
    for _, _, _, rows in files:
        for r in rows:
            now = source_digest(reference, r["source"])
            if now != r["digest"]:
                out.append(f"rule {r['id']}: {r['source']} " +
                           ("is not found" if now is None else "has changed"))
    return out


def name_problems(folder, names=None):
    """The repository is public and says nothing of whose computers fly: where the records
    use a test machine's real name, and what to write instead. The list, a line each of
    real name, tab, neutral name, is kept outside the repository; without it nothing is
    looked for."""
    names = names or os.environ.get("OPENBC_NAMES") or os.path.join(
        validation_screen.shared_folder(), "machine-names.tsv")
    try:
        with open(names, encoding="utf-8") as f:
            known = [line.split("\t") for line in f.read().splitlines() if "\t" in line]
    except OSError:
        return []
    out = []
    for top, _, files in os.walk(folder):
        for name in sorted(files):
            path = os.path.join(top, name)
            with open(path, encoding="utf-8", errors="replace") as f:
                text = f.read()
            out += [f"{os.path.relpath(path, folder)}: a test machine's real name, write {neutral}"
                    for real, neutral in known
                    if re.search(rf"\b{re.escape(real)}\b", text, re.IGNORECASE)]
    return out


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


def pilot_waiting(checks):
    """How many closed checks say they wait for the proof of a pilot they were flown with."""
    n = sum(c["status"] in CLOSED and "waiting for the pilot's proof" in field(c, "evidence")
            for c in checks)
    again = sum(c["status"] in CLOSED and "Renewal incomplete" in field(c, "evidence")
                for c in checks)
    return ((f" {n} of the closed ones wait for the proof of a test pilot." if n else "")
            + (f" {again} more wait for a renewal to be flown again." if again else ""))


def status_page(checks, runs, closures=(), rules=()):
    lines = ["# Stock parity: where it stands", "",
             "Written by `python tools/validation.py report`. Do not edit; change "
             "[checks.csv](checks.csv) or [runs.csv](runs.csv).", "",
             f"**{sum(c['status'] in CLOSED for c in checks)} of {len(checks)} checks are "
             f"closed.** {len(runs)} runs are on record."
             + pilot_waiting(checks), "", "## By milestone", ""]
    lines += count_table(checks, "milestone",
                         [(m, f"{m} {t}") for m, t in MILESTONES.items()])
    for finding, title in FINDINGS.items():
        some = [c for c in checks
                if field(c, "finding") == finding and c["status"] != "Deviation"]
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
                if c["status"] == status
                and (status == "Deviation" or not field(c, "finding"))]
        if not some:
            continue
        lines += ["", f"## {title}", "", "| Check | | What is known | Issue |",
                  "|---|---|---|---|"]
        lines += [f"| {c['id']} | {cell(c['action'])} | {cell(c['evidence'])} | "
                  f"{'#' + c['issue'] if c['issue'] else ''} |" for c in some]
    lines += rule_section(rules)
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
    command, rest = (sys.argv[1], sys.argv[2:]) if len(sys.argv) > 1 else ("", [])
    if command == "stale" and len(rest) == 1:
        changed = stale(rule_files(), rest[0])
        print("\n".join(changed) if changed else "no rule's source has changed")
        return 1 if changed else 0
    if command == "screen" and len(rest) % 2 == 0 \
            and set(rest[::2]) <= {"--flights", "--shared"}:
        options = list(zip(rest[::2], rest[1::2]))
        flights = [value for key, value in options if key == "--flights"]
        shared = dict(options).get("--shared") or validation_screen.shared_folder()
        said, good = validation_screen.bring(
            os.path.join(HOME, "runs.csv"),
            validation_screen.index(flights or validation_screen.places()), SCREEN_FROM)
        said += validation_screen.take_over(os.path.join(HOME, "proven-undrawn.txt"), shared)
        print("\n".join(said))
        return 0 if good else 1
    if command == "digest" and len(rest) == 2:
        print(source_digest(rest[0], rest[1]) or "not found")
        return 0
    # Code pull requests leave the generated pages out, so a build lets them lag.
    lag = command == "check" and rest == ["--pages-may-lag"]
    if command not in ("report", "check", "standing") or rest and not lag:
        sys.exit(__doc__)
    checks, runs = load("checks.csv"), load("runs.csv")
    closures = load("closures.csv")
    rules = rule_files()
    wrong = []
    for name, rows in (("checks.csv", checks), ("runs.csv", runs), ("closures.csv", closures)):
        wrong += misshapen(name, rows)
    if wrong:       # nothing else can be read from such rows
        print("\n".join(wrong))
        return 1
    wrong = problems(checks, runs, closures=closures)
    wrong += rule_problems(rules, checks, runs, closures)
    with open(os.path.join(HOME, "deliberate-differences.md"), encoding="utf-8") as f:
        wrong += difference_problems(f.read())
    wrong += release_problems(validation_pages.table("releases.csv"), checks)
    wrong += [f"scene {name}: in scenes.json and in scenes/{name}.json" for name in scenes.TWICE]
    pages = {"STATUS.md": status_page(checks, runs, closures, rules),
             "CHECKLIST.md": checklist_page(checks)}
    for name, text in pages.items():
        path = os.path.join(HOME, name)
        if command != "check":
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
            continue
        try:
            with open(path, encoding="utf-8") as f:
                current = f.read() == text
        except OSError:
            current = False
        if not current:
            if lag:
                print(f"note: {name} is behind the records")
            else:
                wrong.append(f"{name} is out of date: run tools/validation.py report")
    # the pages of the checks: written after STATUS.md, held against the records
    if command == "standing":
        validation_pages.refresh()
    if command != "check":
        validation_pages.write_pages()
    else:
        old = validation_pages.out_of_date()
        if old and lag:
            print(f"note: {len(old)} pages of the checks are behind the records")
        elif old:
            wrong.append(f"{len(old)} pages of the checks are out of date ({old[0]} ...): "
                         "run tools/validation.py report")
    # after the pages are written: old ones are not held against new records
    wrong += name_problems(HOME)
    lab = validation_screen.names(os.path.join(validation_screen.shared_folder(), "proven-scenes"))
    if lab is not None:
        ours = proven_undrawn()
        if ours - set(lab):     # a proof the lab took back would still close checks
            wrong.append("proven-undrawn.txt names what the lab's list no longer does ("
                         f"{', '.join(sorted(ours - set(lab)))}): run validation.py screen")
        if set(lab) - ours:
            print(f"note: proven in the lab and not yet in proven-undrawn.txt: "
                  f"{', '.join(sorted(set(lab) - ours))} (validation.py screen takes them over)")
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
