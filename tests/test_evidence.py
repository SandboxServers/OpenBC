"""Which evidence holds for which build: python tests/test_evidence.py"""
import importlib.util
import json
import os
import subprocess
import sys
import tempfile
from unittest import mock

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
sys.path[:0] = [os.path.join(ROOT, "tools", "evidence"), os.path.join(ROOT, "tools")]
import areas        # noqa: E402
import atlas        # noqa: E402
import csource      # noqa: E402
import history      # noqa: E402
import limits       # noqa: E402
import recordings   # noqa: E402
import renew        # noqa: E402
import scatter      # noqa: E402
import scenes       # noqa: E402
import verdicts     # noqa: E402
import view         # noqa: E402
import work         # noqa: E402

COMBAT = """#include <math.h>
#define SHIELD_STEP 2
typedef struct { int a; } shot_t;
static int bc_combat_shield_tick(int x) { return x + SHIELD_STEP; }
void bc_cloak_tick(void) { /* nothing yet */ }
"""
DISPATCH = """void bc_handle_payload(int n) { (void)n; }
"""
FILES = {"src/shared/game/combat.c": COMBAT,
         "src/server/server_dispatch.c": DISPATCH,
         "data/v/ships/sovereign/ship.json": "{}",
         "data/v/ships/akira/ship.json": "{}"}


def git(repo, *args):
    env = dict(os.environ, GIT_AUTHOR_NAME="t", GIT_AUTHOR_EMAIL="t@t", GIT_COMMITTER_NAME="t",
               GIT_COMMITTER_EMAIL="t@t", GIT_CONFIG_GLOBAL=os.devnull, GIT_CONFIG_NOSYSTEM="1")
    return subprocess.run(["git", "-C", repo, *args], check=True, capture_output=True, text=True, env=env).stdout


def commit(repo, files, message):
    for path, text in files.items():
        full = os.path.join(repo, path)
        os.makedirs(os.path.dirname(full), exist_ok=True)
        if text is None:
            os.remove(full)
        else:
            with open(full, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
    git(repo, "add", "-A")
    git(repo, "commit", "-q", "-m", message)
    return git(repo, "rev-parse", "HEAD").strip()


class Records:
    def __init__(self, checks, runs):
        self.checks, self.runs, self.closures = checks, runs, {}
        self.by_case = {c["id"]: [r for r in runs if r["case_id"] == c["id"]] for c in checks}


def check(group="Shields", status="Matched"):
    return {"id": "X-01", "group": group, "milestone": "M3", "status": status, "action": "a", "finding": "",
            "build": ""}


def row(build, ships="Sovereign"):
    return {"case_id": "X-01", "variant": "v", "status": "Matched", "openbc_build": build, "scene": "",
            "run_id": "r", "ships": ships, "evidence": ""}


def state(repo, base, target, build=None, group="Shields", ships="Sovereign"):
    with tempfile.TemporaryDirectory() as lab:
        records = Records([check(group)], [row(base[:9] if build is None else build, ships)])
        judge = verdicts.Judge(history.Git(repo), records, target, recordings.Recordings([lab]))
        return judge.all()[0]


def case_reading():
    """What a change is."""
    def funcs(text):
        return {n: b for k, n, b in csource.items(text) if k == "func"}
    assert funcs(COMBAT) == funcs(COMBAT.replace("/* nothing yet */", "// later\n\n").replace("return x", "return  x"))
    assert funcs(COMBAT) != funcs(COMBAT.replace("x + SHIELD_STEP", "x - SHIELD_STEP"))
    kinds = {n: k for k, n, _ in csource.items(COMBAT)}
    assert kinds["SHIELD_STEP"] == "macro" and kinds["shot_t"] == "type", kinds
    assert ("decl", "table") in [(k, n) for k, n, _ in csource.items("static const int table[] = { 1, 2 };")]


def case_dispatcher():
    """A long switch is judged case by case."""
    text = """void handle_game_message(int n) { int k = n; switch (n) { case CHAT: k++; break;
    case A: case B: { if (n) { switch (k) { case 1: break; } } break; } default: break; } tail(k); }"""
    found = {n: b for _, n, b in csource.items(text)}
    assert set(found) == {"handle_game_message", "handle_game_message: case CHAT",
                          "handle_game_message: case A B", "handle_game_message: case default"}, set(found)
    other = {n: b for _, n, b in csource.items(text.replace("k++", "k--"))}
    assert [n for n in found if found[n] != other[n]] == ["handle_game_message: case CHAT"]
    assert areas.of_function("handle_game_message: case CHAT", "src/server/server_dispatch.c") == ["chat"]


def case_verdicts(repo, base):
    """Each kind of change, and what it does to a verdict."""
    def after(files):
        git(repo, "checkout", "-q", base)
        return commit(repo, files, "change")

    def edited(old, new, path="src/shared/game/combat.c"):
        return after({path: FILES[path].replace(old, new)})

    assert state(repo, base, base)["state"] == "holds"
    assert state(repo, base, edited("/* nothing yet */", "/* still */"))["state"] == "holds"
    own = state(repo, base, edited("x + SHIELD_STEP", "x + 1"))
    assert own["state"] == "old" and own["own"][0]["changes"] == ["bc_combat_shield_tick"], own
    assert state(repo, base, edited("#define SHIELD_STEP 2", "#define SHIELD_STEP 3"))["state"] == "old"
    assert state(repo, base, edited("int a; }", "int a, b; }"))["state"] == "holds"
    cloak = edited("/* nothing yet */", "bc_cloak_tick();")
    assert state(repo, base, cloak)["state"] == "holds"
    assert state(repo, base, cloak, group="Cloaking and visibility")["state"] == "old"
    assert state(repo, base, edited("(void)n;", "n++;", "src/server/server_dispatch.c"))["state"] == "ground"
    akira = after({"data/v/ships/akira/ship.json": "[1]"})
    assert state(repo, base, akira)["state"] == "holds"
    assert state(repo, base, akira, ships="Sovereign and something")["state"] == "old"
    assert state(repo, base, after({"data/v/ships/sovereign/ship.json": "[1]"}))["state"] == "old"
    moved = after({"src/shared/game/combat.c": None, "src/shared/game/collision.c": COMBAT})
    assert state(repo, base, moved)["state"] == "holds"


def case_nothing_to_go_by(repo, base):
    """What is taken away must not pass."""
    assert state(repo, base, base, build="")["state"] == "unknown"
    assert state(repo, base, base, build="my branch, the fix")["state"] == "unknown"
    assert state(repo, base, base, build="0123456789ab")["state"] == "unknown"


def case_missing_from_target(repo, base):
    """A fix the proven build had and the target has not."""
    git(repo, "checkout", "-q", base)
    fixed = commit(repo, {"src/shared/game/combat.c": COMBAT.replace("x + SHIELD_STEP", "x")}, "fix")
    found = state(repo, fixed, base)
    assert found["state"] == "old" and found["own"][0]["missing"], found


def case_the_cache_keeps_what_was_asked(repo, base):
    """One copy of a change alike between two pairs, and only this run's pairs on file."""
    git(repo, "checkout", "-q", base)
    one = commit(repo, {"src/shared/game/combat.c": COMBAT.replace("x + SHIELD_STEP", "x + 1")}, "one")
    two = commit(repo, {"data/v/ships/akira/ship.json": "[2]"}, "two")
    with tempfile.TemporaryDirectory() as folder:
        open(os.path.join(folder, "changes.pickle"), "wb").close()     # the former cache
        first = history.Changes(history.Git(repo), folder)
        rows = [[r for r in first.between(base, t) if r["name"] == "bc_combat_shield_tick"][0]
                for t in (one, two)]
        assert rows[0] is rows[1], rows
        first.keep()
        assert not os.path.exists(os.path.join(folder, "changes.pickle"))
        second = history.Changes(history.Git(repo), folder)
        assert set(second._done) == {(base, one), (base, two)}, second._done
        second.between(base, two)
        second.keep()
        assert set(history.Changes(history.Git(repo), folder)._done) == {(base, two)}


def case_a_run_is_held_to_its_size():
    """The system refuses more than the limit, and a second run waits for the first."""
    code = ("import sys; sys.path.insert(0, sys.argv[1]); import limits\n"
            "if not limits.cap(0.3): print('none'); sys.exit()\n"
            "try:\n    x = bytearray(600 * 2 ** 20)\n    print('taken')\n"
            "except MemoryError:\n    print('refused')")
    said = subprocess.run([sys.executable, "-B", "-c", code, os.path.join(ROOT, "tools", "evidence")],
                          check=True, capture_output=True, text=True).stdout.strip()
    assert said == ("none" if sys.platform == "darwin" else "refused"), said
    with tempfile.TemporaryDirectory() as folder:
        lock, words = os.path.join(folder, "lock"), []
        with limits.alone(lock):
            with open(lock, "a+b") as other:
                assert not limits._try_lock(other)
        with limits.alone(lock, say=words.append):
            pass
        assert not words, words


def case_fineness():
    """Few runs see little."""
    assert abs(verdicts.fineness(3) - 0.415) < 0.001, verdicts.fineness(3)
    assert verdicts.fineness(12) < 0.25 < verdicts.fineness(3)
    assert verdicts.fineness(0) is None


def case_renewal(repo, base):
    """What flying again renews, and what it does not."""
    git(repo, "checkout", "-q", base)
    new = commit(repo, {"src/shared/game/combat.c": COMBAT.replace("x + SHIELD_STEP", "x + 9")}, "change")
    scene = scenes.name_of("shields", scenes.SCENES["shields"][-1])

    def after(rows, status="Matched"):
        with tempfile.TemporaryDirectory() as lab:
            run = dict(row(base[:9]), scene=scene, status=status)
            judge = verdicts.Judge(history.Git(repo), Records([check(status=status)], [run]), new,
                                   recordings.Recordings([lab]), renewals=rows)
            return judge.all()[0]["state"]

    def flown(verdict, count=3, build=new):
        return [{"scene": scene, "verdict": verdict, "build": build}] * count

    assert after([]) == "old"
    assert after(flown("MATCHED")) == "holds"
    assert after(flown("MATCHED", 2)) == "old"
    assert after(flown("MATCHED", build=base)) == "old"
    assert after(flown("INCONCLUSIVE")) == "old"
    assert after(flown("MATCHED", 2) + flown("DIFFERENT", 1)) == "differs"
    assert after(flown("DIFFERENT"), "Different") == "holds"
    assert after(flown("MATCHED"), "Different") == "old"


def case_judging(repo, base):
    """The runs that came back are held against the named originals, each once."""
    with tempfile.TemporaryDirectory() as folder:
        ours = os.path.join(folder, "r1-shields-ours-client")
        os.makedirs(ours)
        with open(os.path.join(ours, "run.json"), "w", encoding="utf-8") as f:
            f.write('{"server": "ours", "scene": "s v"}')
        jobs, table = os.path.join(folder, "jobs.json"), os.path.join(folder, "renewals.tsv")
        with open(jobs, "w", encoding="utf-8") as f:
            f.write('{"target": "abc", "jobs": [{"scene": "s", "version": "s v", "references": ["a", "b", "c"]}]}')
        asked, confirm = [], []

        def compared(first, path, more, again):
            confirm.append(list(again))
            asked.append((first, sorted(more)))
            return "MATCHED"

        class Nothing:
            recorded = recordings.Recordings([folder])
            records = Records([], [])
        more = renew.extra(Nothing, [], ["shields:5", "deaths:3:4"], folder)
        assert [(j["scene"], j["ours"], j["originals"]) for j in more] == [("shields", 5, 3), ("deaths", 3, 4)], more
        lines = renew.judge_runs(jobs, folder, table, str, compared, lambda run: True, lambda label: "abc")
        assert [x["verdict"] for x in lines] == ["MATCHED"] and asked == [("a", ["b", "c"])], (lines, asked)
        assert renew.judge_runs(jobs, folder, table, str, compared, lambda run: True) == []
        assert renew.read_table(table)[0]["build"] == "abc"
        with open(table, encoding="utf-8") as f:
            text = f.read().replace("MATCHED", "INCONCLUSIVE")
        with open(table, "w", encoding="utf-8") as f:
            f.write(text)
        assert len(renew.judge_runs(jobs, folder, table, str, compared, lambda run: True)) == 1
        os.remove(table)
        refused = renew.judge_runs(jobs, folder, table, str, compared, lambda run: False)
        assert [x["verdict"] for x in refused] == ["REFERENCE INVALID"], refused
        rows = len(renew.read_table(table))
        renew.judge_runs(jobs, folder, table, str, compared, lambda run: False)
        assert len(renew.read_table(table)) == rows, "the same said again is not written again"
        os.makedirs(os.path.join(folder, "b2"))
        with open(os.path.join(folder, "b2", "run.json"), "w", encoding="utf-8") as f:
            f.write('{"server": "ours", "scene": "s v"}')
        os.remove(table)
        confirm.clear()
        renew.judge_runs(jobs, folder, table, str, compared, lambda run: True)
        assert sorted(len(a) for a in confirm) == [1, 1], confirm
        assert renew.verdict_of("x\nTO BE CONFIRMED: give 2 more") == "TO BE CONFIRMED"


def case_references_the_grader_takes():
    """A run at speed that did not keep up is no reference."""
    with tempfile.TemporaryDirectory() as folder:
        def run(name, **about):
            os.makedirs(os.path.join(folder, name))
            with open(os.path.join(folder, name, "run.json"), "w", encoding="utf-8") as f:
                json.dump(about, f)
            return os.path.join(folder, name)
        assert renew.gradable(run("a", speed=1))
        assert not renew.gradable(run("b", speed=4, scene="ram 1", **{"kept up": False}))
        assert not renew.gradable(run("c", speed=1, spoiled="the PC slept"))


def case_modded_runs_are_no_stock_evidence():
    """By the mod a run names, else by a game file that is not the stock one."""
    stock = dict(renew.stock_controls.STOCK_MARKS)
    assert renew.stock_controls.modded(stock) is None
    assert renew.stock_controls.modded({"client_scripts": "None"}) is None
    assert renew.stock_controls.modded({**stock, "mod": "bcr"}) == "bcr"
    assert "client_build" in renew.stock_controls.modded({**stock, "client_build": "0123456789ab"})
    with tempfile.TemporaryDirectory() as folder:
        def run(name, **about):
            os.makedirs(os.path.join(folder, "fights-x", name))
            with open(os.path.join(folder, "fights-x", name, "run.json"), "w", encoding="utf-8") as f:
                json.dump({"server": "ours", "scene": "s v", **stock, **about}, f)
            return os.path.join(folder, "fights-x", name)
        good, named = run("good"), run("named", mod="bcr")
        unnamed = run("unnamed", client_scripts="0123456789ab")
        assert [renew.gradable(x) for x in (good, named, unnamed)] == [True, False, False]
        found = recordings.Recordings([folder])
        assert sorted(found.runs) == ["fights-x/good"] and sorted(found.modded) == [
            "fights-x/named", "fights-x/unnamed"], (found.runs, found.modded)
        jobs = os.path.join(folder, "plan.json")
        with open(jobs, "w", encoding="utf-8") as f:
            json.dump({"jobs": [{"version": "s v", "references": []}]}, f)
        lines = renew.judge_runs(jobs, os.path.join(folder, "fights-x"), os.path.join(folder, "t.tsv"), str,
                                 compared=lambda *a: "MATCHED", takes=lambda run: True,
                                 built=lambda label: "")
        assert [os.path.basename(x["ours"]) for x in lines] == ["good"], lines


def case_a_row_of_an_untrusted_run_stands_no_longer():
    with tempfile.TemporaryDirectory() as folder:
        def run(name, **about):
            os.makedirs(os.path.join(folder, name))
            with open(os.path.join(folder, name, "run.json"), "w", encoding="utf-8") as f:
                json.dump(about, f)
            return os.path.join(folder, name)
        good, bad = run("good", speed=4), run("bad", speed=4, **{"machine trusted": False})
        rows = [{"stock": good, "ours": good}, {"stock": bad, "ours": good}, {"stock": good, "ours": bad},
                {"stock": "", "ours": os.path.join(folder, "gone")}]
        assert renew.standing(rows) == [rows[0], rows[3]], renew.standing(rows)


def case_references_without_capture():
    """Originals flown with the packet capture are used only when too few were flown
    without it, and what they share then says so."""
    def recorded(captured, plain):
        class Recorded:
            runs = {f"{kind}{i}": dict({k: None for k in recordings.KEPT}, server="stock", scene="s v",
                                       mtime=1, capture=True if kind == "c" else None)
                    for kind, count in (("c", captured), ("p", plain)) for i in range(count)}

            def path(self, name):
                return name
        return renew.references(Recorded(), "s v", 1, takes=lambda run: True)

    names, same = recorded(captured=9, plain=3)
    assert sorted(names) == ["p0", "p1", "p2"] and same["capture"] == "None"
    names, same = recorded(captured=9, plain=1)
    assert len(names) == 9 and same["capture"] == "True"


def case_a_failed_run_is_not_judged():
    """A run that died on its machine is left out, also as the second of another."""
    with tempfile.TemporaryDirectory() as tmp:
        for name, rc in (("a", 0), ("b", 1)):
            os.mkdir(os.path.join(tmp, name))
            with open(os.path.join(tmp, name, "run.json"), "w", encoding="utf-8") as f:
                json.dump({"server": "ours", "scene": "s v", "rc": rc}, f)
        jobs = os.path.join(tmp, "plan.json")
        with open(jobs, "w", encoding="utf-8") as f:
            json.dump({"jobs": [{"version": "s v", "references": ["r", "s", "t"]}]}, f)
        seen = []
        lines = renew.judge_runs(jobs, tmp, os.path.join(tmp, "t.tsv"), lambda n: n,
                                 compared=lambda stock, ours, scatter, again: seen.append((ours, again)) or "MATCHED",
                                 takes=lambda run: True, built=lambda label: "")
        assert [os.path.basename(x["ours"]) for x in lines] == ["a"] and seen[0][1] == []


def case_originals_of_another_round_judge_nothing():
    """A folder may hold an earlier round's originals, flown with other marks than the plan's."""
    with tempfile.TemporaryDirectory() as tmp:
        for name, server, pilot in (("a", "stock", "old"), ("b", "ours", "new")):
            os.mkdir(os.path.join(tmp, name))
            with open(os.path.join(tmp, name, "run.json"), "w", encoding="utf-8") as f:
                json.dump({"server": server, "scene": "s v", "rc": 0, "pilot": pilot}, f)
        jobs = os.path.join(tmp, "plan.json")
        with open(jobs, "w", encoding="utf-8") as f:
            json.dump({"jobs": [{"version": "s v", "references": ["r", "s", "t"],
                                 "fly with": {"pilot": "new"}}]}, f)
        seen = []
        renew.judge_runs(jobs, tmp, os.path.join(tmp, "t.tsv"), lambda n: n,
                         compared=lambda stock, ours, scatter, again: seen.append(stock) or "MATCHED",
                         takes=lambda run: True, built=lambda label: "")
        assert seen == ["r"]


def case_a_difference_needs_an_original_from_the_same_machine():
    with tempfile.TemporaryDirectory() as tmp:
        def run(name, server, machine):
            os.mkdir(os.path.join(tmp, name))
            with open(os.path.join(tmp, name, "run.json"), "w", encoding="utf-8") as f:
                json.dump({"server": server, "scene": "s v", "rc": 0, "machine": machine}, f)
        run("s1", "stock", "one")
        run("o1", "ours", "two")
        jobs, table = os.path.join(tmp, "plan.json"), os.path.join(tmp, "t.tsv")
        with open(jobs, "w", encoding="utf-8") as f:
            json.dump({"jobs": [{"version": "s v", "references": []}]}, f)
        asked = []

        def judged():
            def compared(first, path, more, again):
                # the original of machine two reads as ours do
                names = [os.path.basename(x) for x in [first, *more]]
                asked.append(sorted(names))
                return "MATCHED" if names == ["s2"] else "DIFFERENT"
            return [x["verdict"] for x in renew.judge_runs(jobs, tmp, table, str, compared,
                                                           lambda run: True, lambda label: "")]
        said = os.path.join(tmp, "o1", "compared-renewal.txt")
        with open(said, "w", encoding="utf-8") as f:
            f.write("DIFFERENT: 3 steps\n")     # as the comparison itself leaves it
        assert judged() == [renew.ELSEWHERE]
        assert work.compared(os.path.join(tmp, "o1")) == renew.ELSEWHERE
        assert judged() == [renew.ELSEWHERE] and len(renew.read_table(table)) == 1
        run("s2", "stock", "two")
        asked.clear()
        assert judged() == ["MATCHED"] and asked == [["s1", "s2"], ["s2"]], asked

        # our server stopping differs, whatever machine the originals flew on
        with open(os.path.join(tmp, "o1", "run.json"), "w", encoding="utf-8") as f:
            json.dump({"server": "ours", "scene": "s v", "rc": 0, "machine": "three", "server stopped": True}, f)
        os.remove(table)
        assert judged() == ["DIFFERENT"]

        rows = [{"stock": "", "ours": "x", "note": ""},
                {"stock": "", "ours": "x", "note": "superseded: judged again"}]
        assert renew.standing(rows) == rows[:1]


def case_no_further_original_is_no_option():
    asked, real = [], renew.subprocess.run

    class Done:
        stdout, stderr = "MATCHED: 1 step", ""
    renew.subprocess.run = lambda args, **kw: asked.append(args) or Done
    try:
        with tempfile.TemporaryDirectory() as tmp:
            assert renew.compare("a", tmp, []) == "MATCHED"
            renew.compare("a", tmp, ["b"], ["c"])
    finally:
        renew.subprocess.run = real
    assert "--scatter" not in asked[0] and "--again" not in asked[0], asked[0]
    assert asked[1][asked[1].index("--scatter"):] == ["--scatter", "b", "--again", "c"], asked[1]


def case_an_unproven_scene_seen_undrawn_closes_nothing():
    with tempfile.TemporaryDirectory() as tmp:
        for name, server, no_draw in (("a", "stock", None), ("b", "ours", "64")):
            os.mkdir(os.path.join(tmp, name))
            with open(os.path.join(tmp, name, "run.json"), "w", encoding="utf-8") as f:
                json.dump({"server": server, "scene": "s v", "rc": 0, "no_draw": no_draw}, f)
        rows = [{"scene": "s v", "stock": os.path.join(tmp, "a"), "ours": os.path.join(tmp, "b")},
                {"scene": "s v", "stock": os.path.join(tmp, "a"), "ours": os.path.join(tmp, "a")}]
        assert renew.counting(rows, tmp) == rows, "no list, nothing to go by"
        for listed, kept in (("other\n", rows[1:]), ("s\n", rows)):
            with open(os.path.join(tmp, "proven-scenes"), "w", encoding="utf-8") as f:
                f.write(listed)
            assert renew.counting(rows, tmp) == kept, listed
        jobs = os.path.join(tmp, "plan.json")
        with open(jobs, "w", encoding="utf-8") as f:
            json.dump({"jobs": [{"version": "s v", "references": []}]}, f)
        lines = renew.judge_runs(jobs, tmp, os.path.join(tmp, "t.tsv"), str, lambda *a: "MATCHED",
                                 lambda run: True, lambda label: "", proven=set())
        assert [x["note"] for x in lines] == [renew.UNPROVEN], lines


def case_an_unproven_scene_waits_for_its_proof():
    with tempfile.TemporaryDirectory() as tmp:
        def planned():
            jobs = [{"scene": scene, "drawn": drawn} for drawn in (False, True) for scene in "st"]
            return [x.get("waits") for x in renew.waiting(jobs, tmp)]
        assert planned() == [None] * 4, "no list, nothing to go by"
        with open(os.path.join(tmp, "proven-scenes"), "w", encoding="utf-8") as f:
            f.write("t\n")
        # undrawn ones wait for the proof; drawn ones, proven or not, only for this PC
        assert planned() == [renew.WAITS, None, renew.LATER, renew.LATER]
        open(os.path.join(tmp, renew.LIFT), "w").close()
        assert planned() == [renew.WAITS, None, None, None]


def case_originals_flown_in_place_of_those_planned():
    """The farm flies another helper where the planned one is not to be had: the round's
    originals with it are the reference, not those on disk the plan named."""
    with tempfile.TemporaryDirectory() as tmp:
        for name, server in (("a", "stock"), ("b", "ours")):
            os.mkdir(os.path.join(tmp, name))
            with open(os.path.join(tmp, name, "run.json"), "w", encoding="utf-8") as f:
                json.dump({"server": server, "scene": "s v", "rc": 0, "helper": "built"}, f)
        jobs = os.path.join(tmp, "plan.json")
        with open(jobs, "w", encoding="utf-8") as f:
            json.dump({"jobs": [{"version": "s v", "references": ["r", "s", "t"],
                                 "fly with": {"helper": "gone"}}]}, f)
        seen = []
        renew.judge_runs(jobs, tmp, os.path.join(tmp, "t.tsv"), lambda n: n,
                         compared=lambda stock, ours, scatter, again: seen.append([stock, *scatter]) or "MATCHED",
                         takes=lambda run: True, built=lambda label: "")
        assert [[os.path.basename(s) for s in x] for x in seen] == [["a"]], seen


def case_alerts_compare_one_kind_of_machine():
    """In a scene with an alert order a run of ours meets originals of its own kind, and
    none that was flown by a machine not judged for it."""
    scene = next(n for n in scenes.SCENES if renew.alerts(n))

    class Recorded:
        runs = {f"{m}{i}": dict({k: None for k in recordings.KEPT}, server="stock", scene="S", mtime=i,
                               **{"machine info": {"system": m}}) for m in ("Windows-10-a", "Windows-11-a") for i in range(5)}

        def path(self, name):
            return name
    version = scenes.name_of(scene, scenes.SCENES[scene][-1])
    for run in Recorded.runs.values():
        run["scene"] = version
    # it switches shields: originals with the fixed start are not taken, however many
    assert renew.switches(version) and renew.references(Recorded(), version, 1, takes=lambda run: True)[0] == []
    for i, run in enumerate(Recorded.runs.values()):
        run["game start ms"], run["no_draw"] = [1000 + i], 64 if run["mtime"] == 0 else None
    drawn = renew.references(Recorded(), version, 1, takes=lambda run: True)[0]
    assert len(drawn) == 8 and not any(n.endswith("0") for n in drawn), drawn
    undrawn = renew.references(Recorded(), version, 1, takes=lambda run: True, drawn=False)[0]
    assert sorted(undrawn[:2]) == ["Windows-10-a0", "Windows-11-a0"], undrawn
    # in a scene that switches nothing the two kinds of start are no one set, and a job
    # whose references drew theirs is flown so
    quiet = next(n for n in scenes.SCENES if not renew.switches(n))
    current = scenes.name_of(quiet, scenes.SCENES[quiet][-1])

    class Judge:
        records = None
        recorded = Recorded()
    Judge.recorded.runs = {f"{kind}{i}": dict(Recorded.runs["Windows-10-a1"], scene=current, mtime=i,
                                              **{"game start ms": [i] if kind == "drawn" else None})
                           for kind, count in (("fixed", 2), ("drawn", 4)) for i in range(count)}
    found = renew.references(Judge.recorded, current, 1, takes=lambda run: True)[0]
    assert sorted(found) == [f"drawn{i}" for i in range(4)], found
    real, renew.references = renew.references, lambda recorded, c, s, drawn=True: (found, {})
    try:
        assert renew.plan(Judge, [{"scene": current, "checks": []}], tempfile.gettempdir())[0]["starts"] is True
    finally:
        renew.references = real
    two = Recorded()
    two.runs = {f"{h}{i}": dict(Recorded.runs["Windows-10-a1"], helper=h, mtime=t + i, no_draw=n)
                for h, t, n in (("drawn", 0, None), ("undrawn", 100, 64)) for i in range(3)}
    assert renew.references(two, version, 1, takes=lambda run: True)[1]["helper"] == "drawn"
    assert renew.references(two, version, 1, takes=lambda run: True, drawn=False)[1]["helper"] == "undrawn"
    ten = {"machine info": {"system": "Windows-10-a"}}
    assert renew.stock_controls.silent_at_alert_0(ten)
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools", "farm"))
    fleet = importlib.util.spec_from_file_location(     # the farm's own renew.py, by another name
        "farm_renew", os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools", "farm", "renew.py"))
    fleet_module = importlib.util.module_from_spec(fleet)
    fleet.loader.exec_module(fleet_module)
    flown = fleet_module.wanted({"jobs": [{"scene": "a", "ours": 1, "originals": 0, "speed": 1, "drawn": True, "starts": True},
                                          {"scene": "b", "ours": 1, "originals": 0, "speed": 1, "drawn": True}]})
    assert [(r["scene"], r["starts"]) for r in flown if r["server"] == "ours"] == [("a", True), ("b", False)]
    assert not renew.stock_controls.silent_at_alert_0(dict(ten, **{"game start ms": [1]}))
    with tempfile.TemporaryDirectory() as tmp:
        for name, server, machine in (("a", "stock", "Windows-10-a"), ("b", "stock", "Windows-11-a"), ("c", "ours", "Windows-11-a")):
            os.mkdir(os.path.join(tmp, name))
            with open(os.path.join(tmp, name, "run.json"), "w", encoding="utf-8") as f:
                json.dump({"server": server, "scene": version, "rc": 0, "machine info": {"system": machine}}, f)
        jobs = os.path.join(tmp, "plan.json")
        with open(jobs, "w", encoding="utf-8") as f:
            json.dump({"jobs": [{"version": version, "references": []}]}, f)
        seen = []
        renew.judge_runs(jobs, tmp, os.path.join(tmp, "t.tsv"), lambda n: n,
                         compared=lambda stock, ours, scatter, again: seen.append(stock) or "MATCHED",
                         takes=lambda run: True, built=lambda label: "")
        assert [os.path.basename(s) for s in seen] == ["b"]
        odd = os.path.join(tmp, "a")
        with open(os.path.join(odd, "run.json"), "w", encoding="utf-8") as f:
            json.dump({"machine trusted": False}, f)
        assert not renew.gradable(odd)


def case_where_ours_lie_among_many_originals():
    """Three runs of ours all at one end of the originals are noted, though each passes."""
    theirs = [{"p": ("points", x), "h": ("hull", 50.0)} for x in [-1700] * 8 + [-1440] * 4]
    high = [{"p": ("points", -1427), "h": ("hull", 50.0)}] * 3
    spread = [{"p": ("points", x), "h": ("hull", 50.0)} for x in (-1700, -1440, -1700)]
    assert renew.one_end(theirs, high, {}) == ["p"]
    assert renew.one_end(theirs, spread, {}) == []
    assert renew.place(["r"] * 11, ["o"] * 3, "s", read=lambda *a: []) == ""


def case_the_note_reads_past_a_kept_score():
    """A returning player's kept score is permitted: it does not put ours high among originals."""
    grader, judge, values = renew.stock_controls, renew.group_judge, renew.scatter.Values
    saved = grader.load, grader.past_returns, judge.values_of, values.of, renew.scenes.find

    def past(steps, originals, limits=None):
        assert originals == [["theirs"]], originals
        steps[:] = ["without the old score"]
        return ["read past"]
    grader.load = lambda f: [[f], {}]
    grader.past_returns = past
    judge.values_of = lambda steps, about, scene, folder=None: {"p": steps[0]}
    values.of = lambda self, folder, mtime, version: ({"p": folder}, {})
    renew.scenes.find = lambda version: {"setup": {}}
    try:
        assert renew.values_in(["theirs"], "s v") == [{"p": "theirs"}]
        assert renew.values_in(["ours"], "s v", ["theirs"]) == [{"p": "without the old score"}]
    finally:
        grader.load, grader.past_returns, judge.values_of, values.of, renew.scenes.find = saved


def case_the_note_leaves_out_what_the_grader_refuses():
    """A run of ours from a machine that is not trusted is in no note."""
    with tempfile.TemporaryDirectory() as tmp:
        for name, server in (("a", "stock"), ("b", "ours"), ("refused", "ours")):
            os.mkdir(os.path.join(tmp, name))
            with open(os.path.join(tmp, name, "run.json"), "w", encoding="utf-8") as f:
                json.dump({"server": server, "scene": "s v", "openbc_build": "b"}, f)
        jobs = os.path.join(tmp, "plan.json")
        with open(jobs, "w", encoding="utf-8") as f:
            json.dump({"jobs": [{"version": "s v", "references": []}]}, f)
        asked = []
        renew.judge_runs(jobs, tmp, os.path.join(tmp, "t.tsv"), str, lambda *a: "MATCHED",
                         lambda run: os.path.basename(run) != "refused", lambda label: "",
                         placed=lambda theirs, ours, version: asked.append(
                             [os.path.basename(f) for f in ours]) or "")
        assert asked == [["b"]], asked


def case_the_set_is_of_like_runs():
    with tempfile.TemporaryDirectory() as tmp:
        def run(name, server, helper, build="good"):
            os.mkdir(os.path.join(tmp, name))
            with open(os.path.join(tmp, name, "run.json"), "w", encoding="utf-8") as f:
                json.dump({"server": server, "scene": "s v", "helper": helper, "openbc_build": build}, f)
            return os.path.join(tmp, name)
        like, job = lambda label, build: label == "good", {"version": "s v", "fly with": {"helper": "p"}, "references": ["r"]}
        a, b, c, d = run("a", "ours", "p"), run("b", "ours", "q"), run("c", "ours", "p", "old"), run("d", "stock", "p")

        def of(round_, others):
            originals, ours = renew.set_of(job, "x", round_, others, like, str, takes=lambda f: True)
            return [os.path.basename(f) for f in originals], [os.path.basename(f) for f in ours]
        assert of([], [a, b, c, d, a]) == (["r"], ["a"]), of([], [a, b, c, d, a])
        # the round's own originals count beside those on disk, also where few runs of ours were asked
        assert of([d], [a]) == (["d", "r"], ["a"]), of([d], [a])
        # a round that flew another helper than planned: its marks, and no reference of the planned
        e, g = run("e", "ours", "new"), run("g", "stock", "new")
        assert of([e, g], [a]) == (["g"], ["e"]), of([e, g], [a])


def case_a_note_is_of_one_kind_of_run():
    """Runs of ours with other marks were held against other originals: a note of their own."""
    with tempfile.TemporaryDirectory() as tmp:
        for name, server, helper in (("a", "stock", "p"), ("b", "ours", "p"), ("c", "stock", "q"), ("d", "ours", "q")):
            os.mkdir(os.path.join(tmp, name))
            with open(os.path.join(tmp, name, "run.json"), "w", encoding="utf-8") as f:
                json.dump({"server": server, "scene": "s v", "helper": helper, "openbc_build": "b"}, f)
        jobs = os.path.join(tmp, "plan.json")
        with open(jobs, "w", encoding="utf-8") as f:
            json.dump({"jobs": [{"version": "s v", "references": []}]}, f)
        asked = []
        lines = renew.judge_runs(jobs, tmp, os.path.join(tmp, "t.tsv"), str, lambda *a: "MATCHED",
                                 lambda run: True, lambda label: "",
                                 placed=lambda theirs, ours, version: asked.append(
                                     ([os.path.basename(f) for f in theirs], [os.path.basename(f) for f in ours]))
                                 or os.path.basename(ours[0]))
        assert sorted(asked) == [(["a"], ["b"]), (["c"], ["d"])], asked
        assert sorted(x["note"] for x in lines) == ["b", "d"], lines


def case_a_round_that_flies_a_set_is_judged_alone():
    """Older runs of ours are not pooled with a round that asked for a set of its own."""
    spec = importlib.util.spec_from_file_location(
        "evidence_main", os.path.join(os.path.dirname(os.path.abspath(renew.__file__)), "__main__.py"))
    command = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(command)
    with tempfile.TemporaryDirectory() as tmp:
        round_ = os.path.join(tmp, "round")
        for run in (os.path.join(round_, "a"), os.path.join(tmp, "b")):
            os.makedirs(run)
            with open(os.path.join(run, "run.json"), "w", encoding="utf-8") as f:
                f.write("{}")
        jobs = os.path.join(round_, "plan.json")
        with open(jobs, "w", encoding="utf-8") as f:
            json.dump({"jobs": [{"version": "s v", "ours": 12, "references": [], "checks": []}]}, f)

        class Recorded:
            runs = {"old": {"server": "ours", "scene": "s v"}}

            def path(self, name):
                return os.path.join(tmp, name)
        asked = []
        judge, set_of = command.verdicts.Judge, command.rounds.set_of
        command.verdicts.Judge = lambda *a: None
        command.rounds.set_of = lambda job, build, round_, others, like, lab_of: asked.append(round_ + others) or ([], [])
        try:
            rows = [{"scene": "s v", "ours": os.path.join(round_, "a")}, {"scene": "s v", "ours": os.path.join(tmp, "b")}]

            class Records:
                checks = []
            said = list(command.sets(None, Records(), Recorded(), jobs, [{"scene": "s v", "build": "x"}], rows, str, round_))
        finally:
            command.verdicts.Judge, command.rounds.set_of = judge, set_of
        assert [os.path.basename(f) for f in asked[0]] == ["a"] and "not asked" in said[0], (asked, said)


def case_points_from_a_fight_rest_on_the_fight():
    """A check that compares points of kills turns old with the weapons, a time limit does not."""
    group = {"group": "Rules, social play and mission scripts"}
    assert "weapons" in verdicts.judged_areas(dict(group, id="MODE-03"))
    assert "weapons" not in verdicts.judged_areas(dict(group, id="MODE-09"))
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "docs", "validation", "checks.csv"),
              encoding="utf-8") as f:
        ids = {line.split(",", 1)[0] for line in f}
    assert set(areas.CHECKS) <= ids, set(areas.CHECKS) - ids


def case_what_the_grader_parts_is_not_put_together():
    """A reference built another way, or a run over a delayed link, joins no comparison or set."""
    with tempfile.TemporaryDirectory() as tmp:
        def run(name, server, **about):
            os.mkdir(os.path.join(tmp, name))
            with open(os.path.join(tmp, name, "run.json"), "w", encoding="utf-8") as f:
                json.dump(dict({"server": server, "scene": "s v", "openbc_build": "b"}, **about), f)
            return os.path.join(tmp, name)
        near, far = run("r1", "stock", menus=True), run("r2", "stock", menus=None)
        rounds_ = os.path.join(tmp, "round")
        os.mkdir(rounds_)
        os.mkdir(os.path.join(rounds_, "o"))
        with open(os.path.join(rounds_, "o", "run.json"), "w", encoding="utf-8") as f:
            json.dump({"server": "ours", "scene": "s v", "menus": True, "link": [0, 0]}, f)
        jobs = os.path.join(tmp, "plan.json")
        with open(jobs, "w", encoding="utf-8") as f:
            json.dump({"jobs": [{"version": "s v", "references": [near, far]}]}, f)
        seen = []
        renew.judge_runs(jobs, rounds_, os.path.join(tmp, "t.tsv"), lambda n: n,
                         compared=lambda stock, ours, scatter, again: seen.append([stock, *scatter]) or "MATCHED",
                         takes=lambda run: True, built=lambda label: "")
        assert seen == [[near]], seen
        slow = run("slow", "ours", menus=True, link=[40, 90])
        fast = run("fast", "ours", menus=True, link=[0, 0])
        originals, ours = renew.set_of({"version": "s v", "references": [near, far]}, "b",
                                       [os.path.join(rounds_, "o"), slow, fast], [],
                                       lambda label, build: True, str, takes=lambda f: True)
        assert originals == [near] and slow not in ours and fast in ours, (originals, ours)


def case_a_scene_added_by_hand_has_its_own_build():
    spec = importlib.util.spec_from_file_location(
        "evidence_main", os.path.join(os.path.dirname(os.path.abspath(renew.__file__)), "__main__.py"))
    command = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(command)

    class Judge:
        builds = type("B", (), {"resolve": staticmethod(lambda label: (label, ""))})
        git = type("G", (), {"commit": staticmethod(lambda ref: ref)})
    like = command.like_builds(Judge(), [], ())
    assert like("abc", "abc") and not like("def", "abc")


def case_variation():
    """New against what the others showed, and only the builds closest to the target."""
    def run(x):
        return {"hull": ("hull", x), "dead": ("", "False")}
    reference = [run(x) for x in (50, 51, 52, 53, 54, 55)] * 3
    same = scatter.against(reference, [run(52)] * 8, {"hull": 0})
    assert same["runs with new"] == 0 and not same["more often"], same
    other = scatter.against(reference, [run(20)] * 8, {"hull": 0})
    assert other["runs with new"] == 8 and other["more often"] and other["bigger"][0]["value"] == "hull", other
    assert scatter.against(reference, [], {})["more often"] is False
    runs = [("far",)] * 9 + [("near",)] * 7
    assert {r[0] for r in scatter.nearest({"far": 9, "near": 1}.get, runs)} == {"near"}


def case_tried_and_work():
    """Who fired what; and what does not count as work done."""
    scene = {"setup": {"mission": "Mission1", "map": 3, "Alpha": {"ship": 7}, "Beta": {"ship": 5}},
             "steps": [{"do": "fire primary 1"}, {"do": "order Beta torpedoes Alpha"}, {"do": "fire primary 0"}]}
    tried = atlas.of_scene(scene, {7: "Vorcha", 5: "Sovereign"})
    assert tried["weapon fired"] == {"Vorcha: phasers", "Sovereign: torpedoes"}, tried
    assert tried["players"] == {"2"} and tried["map"] == {"3"}, tried
    scene["steps"] += [{"do": "ship Beta 1"}, {"do": "order Beta phasers Alpha"}]
    tried = atlas.of_scene(scene, {7: "Vorcha", 5: "Sovereign", 1: "Akira"})
    assert tried["ship"] == {"Vorcha", "Sovereign", "Akira"} and "Akira: phasers" in tried["weapon fired"], tried
    with tempfile.TemporaryDirectory() as folder:
        with open(os.path.join(folder, "compared.txt"), "w", encoding="utf-8") as f:
            f.write("DIFFERENT: one pair")
        assert work.compared(folder) is None
        jobs = {"a": {"ended": 10, "state": "done", "rc": 0, "folders": [folder, folder], "worker": "m"},
                "b": {"ended": 11, "state": "failed", "rc": 1, "folders": [], "worker": "m"},
                "c": {"ended": 1, "state": "done", "rc": 0, "folders": [folder], "worker": "m"}}
        found = work.per_machine(jobs, set(), 5)[0]
        assert (found["flights"], found["failed"], found["needed another try"], found["pairs settled"]) == (2, 1, 1, 0)


def case_orphans():
    """A run of ours without a like original is counted, with what differs."""
    def run(server, pilot="p"):
        return {"server": server, "scene": "s 1 x", "pilot": pilot, "helper": "h"}
    found = work.orphans([run("stock"), run("ours"), run("ours", "q")])
    assert (found["runs"], found["orphans"], found["why"]) == (2, 1, {"pilot": 1}), found
    assert work.orphans([run("ours")])["orphans"] == 1


def case_blind():
    """A scene that looks at nothing, and a look word nobody reads."""
    defined = {"a": [{"steps": [{"do": "x"}]}], "b": [{"steps": [{"do": "y", "look": "hurt shields"}]}]}
    assert atlas.checks_nothing(defined) == ["a"]
    assert atlas.unread_words(defined, 'if "hurt" in look:') == [("b", "y", "shields")]


def case_telemetry_off():
    """Telemetry added is no change; a real line beside it is."""
    bodies = lambda text: {name: body for kind, name, body in csource.items(text) if kind == "func"}
    old = """
    void hit(ship_t *s, int slot) { int n = 0; if (s->hp > 0) s->hp -= 1; lost(n); }
    void handle_packet_x(int a);
    void bc_handle_packet(int a) { seen(a); }
    """
    new = """
    static void tell(int slot) { if (!bc_tel_on) return; TEL("x", slot, TEL_N("a", 1)); }
    void hit(ship_t *s, int slot) {
        int n = 0;
        const int before = s->hp;
        if (s->hp > 0) s->hp -= 1;
        if (s->hp != before)
            TEL("hp", slot, TEL_N("was", before),
                TEL_S("why", "a; b)"));
        if (bc_tel_on) { u64 t = bc_us_now(); bc_tel_at(t, 0); }
        for (int i = 0; bc_tel_on && i < 4; i++) { tell(i); }
        s->instance = bc_tel_next_ship();
        bc_stel_part("p");
        lost(n);
    }
    static void handle_packet(int a) { bc_stel_packet_in(a); seen(a); }
    void bc_handle_packet(int a) { handle_packet(a); bc_stel_done(); }
    """
    was, now = bodies(old), bodies(new)
    assert was == now, (was, now)
    for real in ("s->hp -= 2;", "s->hp -= 1; count++;"):
        now = bodies(new.replace("s->hp -= 1;", real))
        assert now["hit"] != was["hit"] and now["bc_handle_packet"] == was["bc_handle_packet"], now
    # what cannot be told apart stays: a condition that calls, an "else", a real field
    for real in ("if (spend(s)) TEL(\"q\", slot);", "if (bc_tel_on) a(); else b();",
                 "s->hp = bc_tel_next_ship();", "if (bc_tel_on || s->hp) lost(1);"):
        assert bodies(new.replace("lost(n);", real + " lost(n);"))["hit"] != was["hit"], real


def case_machine_of_a_run():
    """From the run's record, else a listed name in its path, else not recorded."""
    with tempfile.TemporaryDirectory() as folder:
        with open(os.path.join(folder, scatter.NAMES), "w", encoding="utf-8") as f:
            f.write("# mine\nanvil\nanvil-2\n")
        names = scatter.machine_names(folder)
    assert scatter.machine_of("x/anvil-x4/run", {"machine": "bellows"}, names) == "bellows"
    assert scatter.machine_of("x/anvil-x4/run", {}, names) == "anvil"
    assert scatter.machine_of("x/anvil-2-x4/run", {}, names) == "anvil-2"
    assert scatter.machine_of("x/anvils/run", {}, names) == "not recorded"
    assert scatter.machine_of("x/run", {}, []) == "not recorded"


def case_review_of_238():
    """Each of these was once "still holds" though it does not."""
    body = lambda text: [b for kind, name, b in csource.items(text) if name == "f"]
    assert body('void f(void) { puts("a  b"); }') != body('void f(void) { puts("a b"); }')
    assert body('void f(void)  {  puts("a b"); }') == body('void f(void) { puts("a b"); }')
    one = "#ifdef X\nint f = 1;\n#endif\n"
    assert body(one) != body(one.replace("ifdef", "ifndef"))
    two = "void f(void) {\n#ifdef X\n a();\n#endif\n}\n"
    assert body(two) != body(two.replace("ifdef", "ifndef"))
    off = "void f(void) { b(); if (bc_tel_on == 0) { a(); } }"
    assert body(off) != body(off.replace("a();", "c();"))
    off = "void f(void) { b(); if (bc_tel_on && x) { a(); } }"
    assert body(off) == body(off.replace("a();", "c();"))
    assert areas.of_function("bot_mind_tick", "src/bot/bot_mind.c") == ["bot"]
    assert areas.of_function("main", "src/bot/replay.c") == [areas.NOTHING]
    assert "hits" in areas.of_function("is_wreck", "src/server/server_dispatch.c")
    assert "round" in areas.of_function("take", "src/server/server_mode.c")
    with tempfile.TemporaryDirectory() as folder:
        os.makedirs(os.path.join(folder, "a"))
        with open(os.path.join(folder, "a", "run.json"), "w", encoding="utf-8") as f:
            f.write('{"server": "ours", "scene": "s v", "openbc_build": "main 1234567"}')
        jobs = os.path.join(folder, "jobs.json")
        with open(jobs, "w", encoding="utf-8") as f:
            f.write('{"target": "abc", "jobs": [{"scene": "s", "version": "s v", "references": ["r"]}]}')
        lines = renew.judge_runs(jobs, folder, os.path.join(folder, "t.tsv"), str, lambda *a: "MATCHED",
                                 lambda run: True, lambda label: label.split()[-1])
        assert [x["build"] for x in lines] == ["1234567"], lines
    assert renew.build_of("no commit here") == ""


def case_coderabbit_238(repo, base):
    """Rules a late review found broken."""
    items = lambda text: sorted(b for _, _, b in csource.items(text))
    own = "static void g(int a) { if (bc_tel_on) { TEL(a); } use(a); }\n"
    wrap = own + "void f(int a) { if (!bc_tel_on) { g(a); return; } bc_tel_x(); }\n"
    assert items(wrap) != items(wrap.replace("g(a); return", "g(0); return"))
    loop = "void f(void) { b(); for (g = 0; bc_tel_on && g < 4; g++) { x(); } }"
    assert items(loop) != items("void f(void) { b(); }")
    assert items(loop.replace("g = 0", "int g = 0")) == items("void f(void) { b(); }")

    builds = history.Builds(history.Git(repo))
    for label in (f"before {base[:9]}", f"{base[:9]} or earlier (bin15)"):
        assert builds.resolve(label)[0] is None, label

    git(repo, "checkout", "-q", base)
    typed = commit(repo, {"src/shared/game/combat.c": COMBAT.replace("typedef struct { int a; }", "typedef struct { char a; }")
                          + "int bc_combat_shield_shot(void) { shot_t s = {300}; return s.a; }\n"}, "shot")
    narrower = commit(repo, {"src/shared/game/combat.c": COMBAT + "int bc_combat_shield_shot(void) { shot_t s = {300}; return s.a; }\n"}, "type")
    assert state(repo, typed, narrower)["state"] == "old"
    deep = "#define STEP 2\n#define SHIELD STEP\nint bc_combat_shield_more(int x) { return x + SHIELD; }\n"
    was = commit(repo, {"src/shared/game/combat.c": COMBAT + deep}, "deep")
    now = commit(repo, {"src/shared/game/combat.c": COMBAT + deep.replace("STEP 2", "STEP 3")}, "step")
    assert state(repo, was, now)["state"] == "old"

    assert recordings.names_in("lab: fights-x/a-stock-client and -ours-client") == \
        ["fights-x/a-stock-client", "fights-x/a-ours-client"]
    assert work.cited([{"evidence": "a-stock-client and -ours-client"}], []) == {"a-stock-client", "a-ours-client"}
    assert not scatter.kept_up({"speed": 4}) and scatter.kept_up({"speed": 4, "kept up": True})
    with tempfile.TemporaryDirectory() as folder:
        with open(os.path.join(folder, "compared-renewal.txt"), "w", encoding="utf-8") as f:
            f.write("TO BE CONFIRMED: give 2 more\n")
        assert work.compared(folder) == "TO BE CONFIRMED"
    scene = scenes.SCENES["evening"][-1]
    assert int(max(atlas.of_scene(scene, {})["players"])) > 3

    # renewed, but not by a bot's run of before the bot changed, nor by one flight thrice
    git(repo, "checkout", "-q", base)
    new = commit(repo, {"src/shared/game/combat.c": COMBAT.replace("x + SHIELD_STEP", "x + 9")}, "change")
    name = scenes.name_of("shields", scenes.SCENES["shields"][-1])

    def after(rows):
        with tempfile.TemporaryDirectory() as lab:
            run = dict(row(base[:9]), scene=name)
            judge = verdicts.Judge(history.Git(repo), Records([check()], [run]), new,
                                   recordings.Recordings([lab]), renewals=rows)
            return judge.all()[0]["state"]
    flown = lambda *ours: [{"scene": name, "verdict": "MATCHED", "build": new, "ours": x} for x in ours]
    assert after(flown("a", "./a", "a")) == "old"
    assert after(flown("a", "b", "c")) == "holds"


def case_values_beside_the_starbase():
    """values_of is told the run's folder, so places are read relative to the Starbase."""
    asked = []
    saved = scatter.grader.load, scatter.grader.outside_limit, scatter.group_judge.values_of, scatter.scenes.find
    scatter.grader.load = lambda folder: ([1], {"x": 1})
    scatter.grader.outside_limit = lambda about: None
    scatter.scenes.find = lambda version: {}
    scatter.group_judge.values_of = lambda steps, about, scene, folder=None: (
        asked.append(folder) or {"the run is valid": ("", "yes")})
    try:
        scatter.Values().of("some/run", 1, "s v")
    finally:
        scatter.grader.load, scatter.grader.outside_limit, scatter.group_judge.values_of, scatter.scenes.find = saved
    assert asked == ["some/run"], asked


def case_every_function_has_an_area():
    """A new function in the server says what it is for."""
    lost = []
    for folder, _, names in os.walk(os.path.join(ROOT, "src")):
        for name in names:
            if name.endswith(".c"):
                path = os.path.relpath(os.path.join(folder, name), ROOT).replace(os.sep, "/")
                with open(os.path.join(ROOT, path), encoding="utf-8") as f:
                    lost += [f"{path}: {n}" for k, n, _ in csource.items(f.read())
                             if k == "func" and not areas.of_function(n, path)]
    assert not lost, "name these in tools/evidence/areas.py: " + ", ".join(lost)


def case_every_group_has_areas():
    groups = {c["group"] for c in verdicts.Records(history.Git(ROOT)).checks}
    assert groups <= set(areas.GROUPS), groups - set(areas.GROUPS)


def case_the_next_batch_is_the_branch_last_committed_to():
    """work/pr-261, named after a pull request, is older than the batch work/pr-22."""
    said = ("origin/main a 300\norigin/work/pr-22 b 200\norigin/work/pr-261 c 100\n"
            "origin/work/pr-14-later d 900\n")
    with mock.patch.object(view, "_git", lambda *_: said):
        refs, next_ref = view.branches()
    assert next_ref == "origin/work/pr-22" and refs[0] == ("origin/main", "a"), (refs, next_ref)
    # two in the same second: pr-9 holds pr-10, so it is the later one
    said = "origin/work/pr-9 nine 200\norigin/work/pr-10 ten 200\n"

    def git_of(*args):
        if args[0] != "merge-base":
            return said
        if args[2:] != ("ten", "nine"):
            raise subprocess.CalledProcessError(1, args)
        return ""

    with mock.patch.object(view, "_git", git_of):
        assert view.branches()[1] == "origin/work/pr-9"
    # two pairs in the same second, 11 within 10 and 12 within 9: neither 11 nor 12
    said = "".join(f"origin/work/pr-{n} c{n} 200\n" for n in (9, 10, 11, 12))

    def git_of_four(*args):
        if args[0] != "merge-base":
            return said
        if args[2:] not in (("c11", "c10"), ("c12", "c9")):
            raise subprocess.CalledProcessError(1, args)
        return ""

    with mock.patch.object(view, "_git", git_of_four):
        assert view.branches()[1] == "origin/work/pr-10"


def main():
    with tempfile.TemporaryDirectory() as repo:
        git(repo, "init", "-q")
        base = commit(repo, FILES, "base")
        cases = [(case_reading, ()), (case_dispatcher, ()), (case_verdicts, (repo, base)), (case_nothing_to_go_by, (repo, base)),
                 (case_missing_from_target, (repo, base)), (case_fineness, ()),
                 (case_the_cache_keeps_what_was_asked, (repo, base)), (case_a_run_is_held_to_its_size, ()),
                 (case_renewal, (repo, base)), (case_judging, (repo, base)), (case_variation, ()), (case_tried_and_work, ()), (case_orphans, ()), (case_blind, ()), (case_review_of_238, ()), (case_coderabbit_238, (repo, base)), (case_values_beside_the_starbase, ()), (case_machine_of_a_run, ()), (case_telemetry_off, ()), (case_references_the_grader_takes, ()), (case_a_row_of_an_untrusted_run_stands_no_longer, ()), (case_references_without_capture, ()), (case_a_failed_run_is_not_judged, ()), (case_originals_of_another_round_judge_nothing, ()), (case_originals_flown_in_place_of_those_planned, ()), (case_where_ours_lie_among_many_originals, ()), (case_the_note_reads_past_a_kept_score, ()), (case_the_note_leaves_out_what_the_grader_refuses, ()), (case_the_set_is_of_like_runs, ()), (case_what_the_grader_parts_is_not_put_together, ()), (case_a_scene_added_by_hand_has_its_own_build, ()), (case_a_note_is_of_one_kind_of_run, ()), (case_points_from_a_fight_rest_on_the_fight, ()), (case_a_round_that_flies_a_set_is_judged_alone, ()), (case_alerts_compare_one_kind_of_machine, ()), (case_every_function_has_an_area, ()), (case_no_further_original_is_no_option, ()), (case_an_unproven_scene_waits_for_its_proof, ()), (case_an_unproven_scene_seen_undrawn_closes_nothing, ()),
                  (case_modded_runs_are_no_stock_evidence, ()),
                 (case_every_group_has_areas, ()),
                 (case_a_difference_needs_an_original_from_the_same_machine, ()),
                  (case_the_next_batch_is_the_branch_last_committed_to, ())]
        listed = {case.__name__ for case, _ in cases}
        left_out = sorted(n for n in globals() if n.startswith("case_") and n not in listed)
        if left_out:
            print(f"not in the list of cases, so never run: {', '.join(left_out)}")
            return 1
        passed = 0
        for case, args in cases:
            try:
                case(*args)
                passed += 1
            except Exception as error:      # noqa: BLE001, a case that breaks has failed
                print(f"{case.__name__}: {type(error).__name__}: {error}")
    print(f"{passed}/{len(cases)} passed")
    return 0 if passed == len(cases) else 1


if __name__ == "__main__":
    sys.exit(main())
