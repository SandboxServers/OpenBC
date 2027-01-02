"""What closes a check: python tests/test_validation.py"""
import contextlib
import csv
import io
import os
import shutil
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import scenes  # noqa: E402
import validation  # noqa: E402

SCENE = scenes.name_of("shields", scenes.SCENES["shields"][-1])


def run(pair, **changes):
    return {"case_id": "X-01", "variant": "alert", "run_id": pair, "openbc_build": "abc",
            "mission": "Mission1", "system": "3", "status": "Matched", "pair": pair,
            "scene": SCENE, "data": "d", "pilot": "p", "helper": "h", "inputs": "",
            "expected": "", "tolerance": "", "records": "2", "reference_build": "1.1 81d884e1922c",
            "client_version": "1.1", "client_build": "0123456789ab", "ships": "two", "peers": "two", "network": "one PC",
            "evidence": f"lab: {pair}-stock-client, {pair}-ours-client", **changes}


def old(name):
    """A run from before there were columns for its pair and scene."""
    return {k: v for k, v in run(name).items()
            if k not in ("pair", "scene", "data", "pilot", "helper", "records")}


OWN = {"scene": "", "inputs": "a shot", "expected": "a hit", "tolerance": "2 points"}
CASES = [       # name, runs, does this close the check?
    ("three pairs", [run("s1"), run("s2"), run("s3")], True),
    ("two pairs", [run("s1"), run("s2")], False),
    ("one pair three times", [run("s1", run_id=x) for x in "abc"], False),
    ("one row for three pairs", [run("s1 to s3")], False),
    ("three such rows", [run("s1 to s3", run_id=x) for x in "abc"], False),
    ("another variant", [run("s1"), run("s2"), run("s3", variant="switch")], False),
    ("another build", [run("s1"), run("s2"), run("s3", openbc_build="other")], False),
    ("other data", [run("s1"), run("s2"), run("s3", data="other")], False),
    ("another pilot", [run("s1"), run("s2"), run("s3", pilot="other")], False),
    ("another clock helper", [run("s1"), run("s2"), run("s3", helper="none")], False),
    ("a pilot that is not known", [run("s1"), run("s2"), run("s3", pilot="")], False),
    ("three of one build and one of another",
     [run("s1"), run("s2"), run("s3"), run("s4", openbc_build="other")], True),
    ("another result", [run("s1"), run("s2"), run("s3", status="Different")], False),
    ("evidence of another pair", [run("s1"), run("s2"), run("s3", evidence="lab: s1")],
     False),
    ("no scene", [run("s1"), run("s2"), run("s3", scene="")], False),
    ("no scene, but all it says", [run(x, **OWN) for x in ("s1", "s2", "s3")], True),
    ("old rows", [old("s1"), old("s2"), old("s3")], False),
    ("from records without ages", [run(x, records="") for x in ("s1", "s2", "s3")], False),
    ("no digest of the client", [run(x, client_build="") for x in ("s1", "s2", "s3")], False),
    ("no digest of the server",
     [run(x, reference_build="original 1.1") for x in ("s1", "s2", "s3")], False),
    # Three that a reviewer closed a check with
    ("three originals and three maps",
     [run(f"s{i}", reference_build=f"{i}" * 12, system=str(i), **OWN) for i in (1, 2, 3)],
     False),
    *[(f"one of three with another {key}", [run("s1"), run("s2"), run("s3", **{key: "other"})],
       False) for key in ("reference_build", "client_version", "client_build", "ships", "peers", "network",
                          "variant", "openbc_build", "scene", "data", "pilot", "helper")],
    *[(f"one of three, {key} of its own", [run("s1", **OWN), run("s2", **OWN),
                                           run("s3", **{**OWN, key: "other"})], False)
      for key in ("mission", "system", "inputs", "expected", "tolerance")],
    ("three pairs and one like them that differs",
     [run("s1"), run("s2"), run("s3"), run("s4", status="Different")], False),
    ("three pairs and one of another build that differs",
     [run("s1"), run("s2"), run("s3"), run("s4", status="Different", openbc_build="old")],
     True),
]
BAD = [         # name, a run that is wrong whatever its check says
    ("no such scene", run("s1", scene="nothing 1 00000000")),
    ("a scene changed since", run("s1", scene="shields 1 00000000")),
    ("a copy of what the scene says", run("s1", expected="a hit")),
    ("not the scene's map", run("s1", system="1")),
    ("not the scene's mission", run("s1", mission="Mission2")),
]


def check(status):
    return {"id": "X-01", "status": status, "milestone": "M0", "hook": "", "evidence": "x",
            "summary": "The same as on the original."}


def summary_cases():
    """(name, status, summary, does it pass?)"""
    return [
        ("plain words", "Matched", "The same as on the original.", True),
        ("none, for a check not begun", "Open", "", True),
        ("none, for a check under way", "In progress", "", False),
        ("none, for a difference", "Different", " ", False),
        ("far too long", "In progress", "word " * 50, False),
        ("names a check", "In progress", "As X-01 shows.", False),
        ("names a file", "In progress", "See banlist.txt for it.", False),
        ("names a folder", "In progress", "Runs in fights-m1 show it.", False),
        ("names a tool by path", "In progress", "Flown with tools/pilot.py.", False),
        ("a name with a slash in words", "In progress", "Players and/or hosts.", True),
    ]


FINDINGS = [    # name, status, finding, build, are the records sound?
    ("a difference seen", "Different", "seen", "abc", True),
    ("a fix in place", "In progress", "fixed", "abc", True),
    ("checked against the original", "In progress", "checked", "abc", True),
    ("Different after the fix", "Different", "fixed", "abc", False),
    ("Different without a finding", "Different", "", "", False),
    ("a finding without its build", "In progress", "fixed", "", False),
    ("a build without a finding", "In progress", "", "abc", False),
    ("an unknown finding", "In progress", "solved", "abc", False),
]


REFERENCE = {"Bank.cpp": '''/* a { in a comment */
float Bank::reach = 700.0f;
#define GAP 26.0f    // apart
bool Bank::CanReach( float far ) {
    Say( "a } in a string", '}' );
    return far <= reach;    // }
}
int Bank::Other( void ) { return 1; }
''', "Bank.h": '''class Bank {
    bool IsFiring( void ) const { return firing; }
    static float reach;
};
'''}


def rule(**changes):
    r = dict.fromkeys(validation.RULE_COLUMNS, "")
    r.update(id="combat-reach", source="Bank::CanReach", digest="0" * 12, rule="700",
             there="no", decides="differs", flown="no")
    return {**r, **changes}


def rule_cases():
    checks = [{"id": "X-01"}]
    runs = [{"run_id": "o1", "reference_build": "1.1", "openbc_build": ""},
            {"run_id": "u1", "reference_build": "", "openbc_build": "abc"}]

    def wrong(*rows, first="# reference: dbae32c"):
        return validation.rule_problems(
            [("combat", first, validation.RULE_COLUMNS, list(rows))], checks, runs,
            [{"id": "X-09"}])

    same = rule(id="combat-same", there="yes", ours="tools/validation.py:stale", decides="same",
                proof="tests/test_validation.py", flown="both", runs="o1 u1", agrees="yes")
    yield "a sound rule", not wrong(rule(), same)
    yield "a proven check shows both sides", not wrong(rule(flown="both", runs="X-09"))
    for what, row in (
            ("another stream's id", rule(id="other-reach")),
            ("a value that is not one", rule(flown="maybe")),
            ("no digest", rule(digest="")),
            ("a check that is not there", rule(check="X-02")),
            ("there, and nothing of ours named", {**same, "ours": ""}),
            ("a function we do not have", {**same, "ours": "tools/validation.py:no_such_function"}),
            ("same without a proof", {**same, "proof": "I looked"}),
            ("a test that is not there", {**same, "proof": "tests/test_none.py"}),
            ("same without being there", rule(decides="same", proof="compared: x")),
            ("not ours without saying why", rule(there="not-ours", decides="")),
            ("on purpose and yet the same", {**same, "register": "D-1"}),
            ("flown on both with one side", rule(flown="both", runs="o1")),
            ("flown with no run", rule(flown="original")),
            ("agreed without both", rule(flown="original", runs="o1", agrees="yes")),
            ("a field too few", {**rule(), "note": None})):
        yield f"refused: {what}", bool(wrong(row))
    yield "refused: an id twice", bool(wrong(rule(), rule()))
    yield "refused: no reference named", bool(wrong(rule(), first=""))

    with tempfile.TemporaryDirectory() as ref:
        for name, text in REFERENCE.items():
            with open(os.path.join(ref, name), "w", encoding="ascii") as f:
                f.write(text)
        mark = validation.source_digest(ref, "Bank::CanReach;Bank::reach")
        files = [("combat", "", [], [rule(source="Bank::CanReach;Bank::reach",
                                          digest=mark)])]
        yield "a digest of source as it is", not validation.stale(files, ref)
        yield "what is inside the class is found", bool(
            validation.source_digest(ref, "Bank::IsFiring"))
        yield "a macro is found", bool(validation.source_digest(ref, "GAP"))
        yield "what is nowhere is not", validation.source_digest(ref, "Bank::Gone") is None
        for old, new, stale in (("/* a { in a comment */", "// another", False),
                                ("return 1;", "return 2;", False),
                                ("700.0f", "800.0f", True),
                                ("far <= reach", "far < reach", True),
                                ("a } in a string", "a } in another", True),
                                ("a } in a string", "a }  in a string", True),
                                ("return far <= reach;", "return  far <=  reach;", False),
                                ("'}'", "'{'", True)):
            with open(os.path.join(ref, "Bank.cpp"), "w", encoding="ascii") as f:
                f.write(REFERENCE["Bank.cpp"].replace(old, new))
            yield (f"stale after {old!r} is changed: {stale}",
                   bool(validation.stale(files, ref)) == stale)

    text = "\n".join(validation.rule_section(
        [("combat", "", [], [rule(priority="high"),
                             rule(id="combat-b", priority="high", register="D-1",
                                  rule="on purpose")])]))
    yield "status shows what is high and open", "combat-reach" in text
    yield "but not what is on purpose, nor a share done", (
        "on purpose" not in text and "%" not in text)
    yield "no rules, no section", not validation.rule_section([])


def screen_cases():
    """validation.py screen: old and new rows mixed, filled from the flights' records."""
    with tempfile.TemporaryDirectory() as tmp:
        def put(path, text):
            path = os.path.join(tmp, path)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w", encoding="utf-8", newline="") as f:
                f.write(text)
            return path

        put("fights-a/x1-stock/run.json", '{"no_draw": null}')
        put("fights-a/x1-ours/run.json", '{"no_draw": null}')
        put("fights-a/x2-stock/run.json", '{}')
        put("fights-a/x2-stock/alpha.frames", "1000\t64\t0\n")        # nothing drawn
        put("fights-a/x2-stock/server.frames", "1000\t64\t9\n")
        put("fights-a/x3-ours/steps.json", "[]")
        put("fights-a/x3-ours/Alpha.frames", "1000\t64\t500\n")
        put("fights-a/y7-stock/run.json", '{"no_draw": "64"}')
        table = put("runs.csv", "run_id,case_id,date,status,evidence,screen\r\n"
                    'a,X-01,2026-12-29,Matched,"fights-a/x1-stock and x1-ours"\r\n'
                    'b,X-01,2026-12-30,Matched,"fights-a/x2-stock",\r\n'
                    'c,X-01,2026-12-30,Matched,"fights-a/x3-ours, x3-stock",\r\n'
                    'd,X-01,2026-12-30,Matched,"fights-a/x1-stock",undrawn\r\n'
                    'e,X-01,2026-12-30,Matched,"fights-a/y[1-9]-stock",\r\n')
        folders = validation.validation_screen.index([tmp])
        said, good = validation.validation_screen.bring(table, folders, "2026-12-30")
        with open(table, encoding="utf-8", newline="") as f:
            rows = {r["run_id"]: r["screen"] for r in csv.DictReader(f)}
        want = {"a": "drawn", "b": "undrawn", "c": "", "d": "undrawn", "e": "undrawn"}
        yield "old and new rows come out filled", good and rows == want, (rows, said)
        yield "what could not be filled is named", any(
            line.startswith("not filled: run c ") for line in said), said
        with open(table, "rb") as f:
            once = f.read()
        validation.validation_screen.bring(table, folders, "2026-12-30")
        with open(table, "rb") as f:
            yield "a second run changes nothing", f.read() == once, ""
        put("runs.csv", "run_id,case_id,date,status,evidence\na,X-01,d\n")
        said, good = validation.validation_screen.bring(table, folders, "2026-12-30")
        yield "rows of neither form are left alone", not good, said
        table = put("quoted.csv", 'run_id,case_id,date,status,evidence,screen\n'
                    'a,X-01,2026-12-30,Matched,"fights-a/x1-stock",""\n')
        said, good = validation.validation_screen.bring(table, folders, "2026-12-30")
        with open(table, encoding="utf-8", newline="") as f:
            yield "a quoted empty field is filled", [r["screen"] for r in csv.DictReader(f)] == [
                "drawn"], said
        put("other/fights-a/x1-stock/run.json", '{"no_draw": "64"}')
        twice = validation.validation_screen.index([tmp])
        yield "two folders of one name are not told apart", validation.validation_screen.\
            screen_of_run("fights-a/x1-stock", twice) == "", twice["x1-stock"]
        yield "one folder found twice is one", validation.validation_screen.screen_of_run(
            "fights-a/x1-stock", validation.validation_screen.index([tmp + "/fights-a"] * 2)) \
            == "drawn", ""
        put("fights-b/x1-stock/run.json", '{"no_draw": "64"}')
        both = validation.validation_screen.index([tmp + "/fights-a", tmp + "/fights-b"])
        yield "the path as written picks between two of one name", [
            validation.validation_screen.screen_of_run(f"{top}/x1-stock", both)
            for top in ("fights-a", "fights-b")] == ["drawn", "undrawn"], both["x1-stock"]
        put("fights-c/note.txt", "")
        put("fights-d/y1-stock/join.json", "{}")
        put("fights-d/y1-stock/alpha.frames", "1\t2\t30\n")
        named = validation.validation_screen.index([tmp + "/fights-a", tmp + "/fights-c",
                                                    tmp + "/fights-d"])
        yield "a flight of the same name elsewhere says nothing of the one named", [
            validation.validation_screen.screen_of_run(e, named)
            for e in ("fights-c/x1-stock", "lab: fights-c, x1-stock and x1-ours",
                      "x1-stock", "fights-d/y1-stock")] == ["", "", "drawn", "drawn"], named
        yield "a flight missing where it is written is not borrowed from another folder named", \
            validation.validation_screen.screen_of_run(
                "fights-c/x1-stock, fights-a/x1-ours", named) == "" \
            and validation.validation_screen.flights_of(
                "fights-c/x1-stock, fights-a/x1-ours", named)[1], named
        yield "a note's words are no flights", validation.validation_screen.screen_of_run(
            "fights-d/y1-stock; tools/stock_controls.py: 403 on ours, 404 on stock", named) \
            == "drawn", ""
        ours = put("list.txt", "# why\nram\ngone\n")
        put("shared/proven-scenes", "ram 3\nbeam\n")
        said = validation.validation_screen.take_over(ours, os.path.join(tmp, "shared"))
        with open(ours, encoding="utf-8") as f:
            now = f.read()
        yield "the lab's list is taken over", now == "# why\nram\nbeam\n", (now, said)


def lag():
    """check --pages-may-lag: a stale STATUS.md is a note, anything else still fails."""
    home, old, argv = validation.HOME, validation.validation_pages.out_of_date, sys.argv
    with tempfile.TemporaryDirectory() as tmp:
        copy = os.path.join(tmp, "validation")
        shutil.copytree(home, copy, ignore=shutil.ignore_patterns("pages"))
        with open(os.path.join(copy, "STATUS.md"), "a", encoding="utf-8") as f:
            f.write("stale\n")
        validation.HOME, validation.validation_pages.out_of_date = copy, lambda: []
        try:
            def check_with(*flags):
                sys.argv, out = ["validation.py", "check", *flags], io.StringIO()
                with contextlib.redirect_stdout(out):
                    rc = validation.main()
                return rc, out.getvalue()

            rc, said = check_with()
            yield "a stale STATUS.md fails the check", bool(rc) and "STATUS.md is out of date" in said, said[-300:]
            rc, said = check_with("--pages-may-lag")
            yield "with pages-may-lag it is a note", not rc and "note: STATUS.md is behind" in said, said[-300:]
            with open(os.path.join(copy, "runs.csv"), "a", encoding="utf-8") as f:
                f.write("NO-SUCH-CHECK,,,,\n")
            rc, said = check_with("--pages-may-lag")
            yield "another error still fails with pages-may-lag", bool(rc), said[-300:]
        finally:
            validation.HOME, validation.validation_pages.out_of_date, sys.argv = home, old, argv


def names():
    """A real name of a test machine in the records fails the check; the list is outside."""
    with tempfile.TemporaryDirectory() as tmp:
        records = os.path.join(tmp, "records")
        os.makedirs(os.path.join(records, "pages"))
        listed = os.path.join(tmp, "names.tsv")
        with open(listed, "w", encoding="utf-8") as f:
            f.write("zebedee\tmachine-a\n")
        with open(os.path.join(records, "pages", "one.md"), "w", encoding="utf-8") as f:
            f.write("flown on machine-a and zebedees\n")
        yield "a neutral name is let be", validation.name_problems(records, listed) == [], ""
        with open(os.path.join(records, "pages", "one.md"), "a", encoding="utf-8") as f:
            f.write("flown on Zebedee.\n")
        said = validation.name_problems(records, listed)
        yield "a real name is told with its neutral one", len(said) == 1 and "machine-a" in said[0] \
            and "zebedee" not in said[0], said
        yield "no list, nothing looked for", \
            validation.name_problems(records, os.path.join(tmp, "none")) == [], ""


def main():
    results = list(lag()) + list(names())
    for name, status, finding, build, want in FINDINGS:
        one = {**check(status), "finding": finding, "build": build}
        found = validation.problems([one], [])
        results.append((name, (not found) == want, found))
    three = [run("s1"), run("s2"), run("s3")]     # all of build abc
    for name, finding, build, want in (
            ("closed on the build that was checked", "checked", "abc", True),
            ("checked on a build that has no runs", "checked", "def", False),
            ("Matched with its fix not checked", "fixed", "abc", False)):
        found = validation.problems(
            [{**check("Matched"), "finding": finding, "build": build}], three)
        results.append((name, (not found) == want, found))
    for name, runs, want in CASES:
        found = validation.problems([check("Matched")], runs)
        results.append((name, (not found) == want, found))
    for name, bad in BAD:
        results.append((name, bool(validation.problems([check("In progress")], [bad])), []))
    name = SCENE.partition(" ")[0]
    for what, screen, date, proven, want in (
            ("undrawn on a scene not proven closes nothing", "undrawn", "2026-12-30", set(), False),
            ("undrawn on a proven scene closes", "undrawn", "2026-12-30", {name}, True),
            ("drawn closes", "drawn", "2026-12-30", set(), True),
            ("a matching run says how it was drawn", "", "2026-12-30", {name}, False),
            ("from before the column", "", "2026-12-29", set(), True),
            ("no such screen", "half", "2026-12-29", {name}, False)):
        found = validation.problems(
            [check("Matched")], [run(p, screen=screen, date=date, openbc_build="abc1234") for p in ("s1", "s2", "s3")],
            proven=proven, commit=lambda word: True)
        results.append((what, (not found) == want, found))
    results.append(("the list of proven scenes is read",
                    bool(validation.proven_undrawn()) and all(
                        " " not in n for n in validation.proven_undrawn()), ""))
    results += screen_cases()
    found = validation.problems([check("In progress")], [run("s1"), run("s1")])
    results.append(("a run that is there twice", any("2 times" in f for f in found), found))
    one = {"id": "X-01", "way": "test", "proof": "tests/test_validation.py"}
    for name, status, lines, want in (
            ("proven by a test that is there", "Proven", [one], True),
            ("proven by hand", "Proven", [{**one, "way": "hand", "proof": "who, when"}], True),
            ("Proven without a line", "Proven", [], False),
            ("a line for a check not Proven", "In progress", [one], False),
            ("two lines", "Proven", [one, one], False),
            ("no such way", "Proven", [{**one, "way": "trust"}], False),
            ("nothing to show", "Proven", [{**one, "way": "hand", "proof": ""}], False),
            ("a test that is gone", "Proven",
             [{**one, "proof": "tests/test_gone.py"}], False),
            ("a test way that names none", "Proven", [{**one, "proof": "it works"}], False)):
        found = validation.problems([check(status)], [], closures=lines)
        results.append((name, (not found) == want, found))
    found = validation.problems(
        [{**check("Proven"), "finding": "seen", "build": "abc"}], [], closures=[one])
    results.append(("a difference seen is not proven away", bool(found), found))
    results.append(("old rows still load",
                    not validation.problems([check("In progress")], [old("s1")]), []))
    for name, date, build, want in (
            ("a commit", "2026-12-29", "work/x, abc1234", True),
            ("no commit", "2026-12-29", "work/x, name fix", False),
            ("a program digest", "2026-12-29", "0123456789ab", False),
            ("the original alone", "2026-12-29", "none (original only)", True),
            ("from before the rule", "2026-12-28", "work/x", True)):
        found = validation.problems(
            [check("In progress")], [run("s1", date=date, openbc_build=build)],
            commit=lambda word: word == "abc1234")
        results.append(("our commit: " + name, (not found) == want, found))
    for name, status, summary, want in summary_cases():
        found = validation.summary_problems({**check(status), "summary": summary}, {"X-01"})
        results.append(("summary: " + name, (not found) == want, found))
    for name, text, want in (("as many columns as the first line", 'a,b\n1,"2, 3"\n', 0),
                             ("a comma that is not quoted", "a,b\n1,2, 3\n", 1),
                             ("a column too few", "a,b\n1\n", 1)):
        found = validation.misshapen("t.csv", list(csv.DictReader(io.StringIO(text))))
        results.append((name, len(found) == want, found))
    for name, text, want in (("differences numbered once", "| DIFF-1 | a |\n| DIFF-2 | b |\n", 0),
                             ("a difference number used twice", "| DIFF-1 | a |\n| DIFF-1 | b |\n", 1)):
        found = validation.difference_problems(text)
        results.append((name, len(found) == want, found))
    page = validation.status_page(
        [{**check("Deviation"), "id": "X-77", "action": "a", "milestone": "M1", "finding": "seen",
          "build": "abc", "evidence": "e", "issue": ""}], [])
    purpose = page.partition("## Different on purpose")[2].partition("## ")[0]
    results.append(("a difference on purpose is not told as one not fixed",
                    "X-77" in purpose and validation.FINDINGS["seen"] not in page, page))
    results += [(name, ok, "") for name, ok in rule_cases()]
    with tempfile.TemporaryDirectory() as docs:
        os.mkdir(os.path.join(docs, "scenes"))
        for path, text in (("scenes.json", '{"old": [1]}'), (os.path.join("scenes", "new.json"), "[2]"),
                           (os.path.join("scenes", "old.json"), "[3]")):
            with open(os.path.join(docs, path), "w", encoding="utf-8") as f:
                f.write(text)
        read, twice = scenes.read(docs)
        results.append(("a scene with a file of its own is read, one in both places is told",
                        read == {"old": [1], "new": [2]} and twice == ["old"], (read, twice)))
    for name, ok, found in results:
        print("ok  " if ok else "FAIL", name, "" if ok else found)
    good = sum(ok for _, ok, _ in results)
    print(f"{good}/{len(results)} passed")
    return 0 if good == len(results) else 1


if __name__ == "__main__":
    sys.exit(main())
