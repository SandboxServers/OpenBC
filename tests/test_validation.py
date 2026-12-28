"""What closes a check: python tests/test_validation.py"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import scenes  # noqa: E402
import validation  # noqa: E402

SCENE = scenes.name_of("shields", scenes.SCENES["shields"][-1])


def run(pair, **changes):
    return {"case_id": "X-01", "variant": "alert", "run_id": pair, "openbc_build": "abc",
            "mission": "Mission1", "system": "3", "status": "Matched", "pair": pair,
            "scene": SCENE, "data": "d", "pilot": "p", "helper": "h", "inputs": "",
            "expected": "", "tolerance": "", "records": "2", "reference_build": "stock a",
            "client_version": "1.1 a", "ships": "two", "peers": "two", "network": "one PC",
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
    # Three that a reviewer closed a check with
    ("three originals and three maps",
     [run(f"s{i}", reference_build=f"stock {i}", system=str(i), **OWN) for i in (1, 2, 3)],
     False),
    *[(f"one of three with another {key}", [run("s1"), run("s2"), run("s3", **{key: "other"})],
       False) for key in ("reference_build", "client_version", "ships", "peers", "network",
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
    return {"id": "X-01", "status": status, "milestone": "M0", "hook": "", "evidence": "x"}


def main():
    results = []
    for name, runs, want in CASES:
        found = validation.problems([check("Matched")], runs)
        results.append((name, (not found) == want, found))
    for name, bad in BAD:
        results.append((name, bool(validation.problems([check("In progress")], [bad])), []))
    results.append(("old rows still load",
                    not validation.problems([check("In progress")], [old("s1")]), []))
    for name, ok, found in results:
        print("ok  " if ok else "FAIL", name, "" if ok else found)
    good = sum(ok for _, ok, _ in results)
    print(f"{good}/{len(results)} passed")
    return 0 if good == len(results) else 1


if __name__ == "__main__":
    sys.exit(main())
