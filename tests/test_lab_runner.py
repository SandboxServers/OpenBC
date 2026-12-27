"""make test-lab has to notice a test that fails or does nothing: python tests/test_lab_runner.py"""
import contextlib
import io
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import test_lab  # noqa: E402

CASES = [       # name, scripts, do they pass?
    ("two that pass", ["print('2/2 passed')", "print('ok'); print('10/10 passed')"], True),
    ("one that fails", ["print('2/2 passed')", "print('2/2 passed'); raise SystemExit(1)"],
     False),
    ("one that crashes", ["print('2/2 passed'); 1 / 0"], False),
    ("one that does nothing", ["def test_it():\n    assert False"], False),
    ("one with no cases", ["print('0/0 passed')"], False),
    ("one that hides a failure", ["print('1/2 passed')"], False),
    ("none at all", [], False),
]


def main():
    good = 0
    for name, scripts, want in CASES:
        with tempfile.TemporaryDirectory() as folder:
            inner = os.path.join(folder, "more")        # folders are searched too
            os.mkdir(inner)
            for i, text in enumerate(scripts):
                with open(os.path.join([folder, inner][i % 2], f"test_{i}.py"), "w",
                          encoding="utf-8") as f:
                    f.write(text)
            with contextlib.redirect_stdout(io.StringIO()):
                ok = (test_lab.main(folder, records=False) == 0) == want
        good += ok
        print("ok  " if ok else "FAIL", name)
    print(f"{good}/{len(CASES)} passed")
    return 0 if good == len(CASES) else 1


if __name__ == "__main__":
    sys.exit(main())
