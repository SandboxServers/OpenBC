#!/usr/bin/env python3
"""Tests of the look for programs left running: python tests/test_leftovers.py"""
import os
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import leftovers                                            # noqa: E402


def main():
    results = []

    def check(name, ok):
        results.append(ok)
        print("ok  " if ok else "FAIL", name)

    with tempfile.TemporaryDirectory() as folder:
        file = os.path.join(folder, "before.json")
        here = os.path.dirname(os.path.abspath(sys.executable))
        real = os.path.dirname(os.path.realpath(sys.executable))
        check("noted", leftovers.main(["before", file, here, real]) == 0)
        check("nothing new", leftovers.main(["after", file, folder + "x"]) == 0)
        left = subprocess.Popen([sys.executable, "-c", "import time; time.sleep(60)"])
        try:
            found = leftovers.new_ones({}, leftovers.running(), [here, real])
            check("a program from under a folder is found", left.pid in [n for n, _ in found])
            check("and fails the look", leftovers.main(["after", file, here, real]) == 1)
            check("not one from elsewhere", left.pid not in
                  [n for n, _ in leftovers.new_ones({}, leftovers.running(), [folder])])
        finally:
            left.kill()
            left.wait()
    check("one that was there before is not new",
          leftovers.new_ones({5: ["/a/x", "", "1"]}, {5: ("/a/x", "", "1")}, ["/a"]) == [])
    check("nor one that has since gone elsewhere",
          leftovers.new_ones({5: ["/a/x", "/a", "1"]}, {5: ("/a/x", "/a/sub", "1")},
                             ["/a"]) == [])
    check("the same number and program started later is",
          leftovers.new_ones({5: ["/a/x", "", "1"]}, {5: ("/a/x", "", "2")},
                             ["/a"]) == [(5, "/a/x")])
    check("the same number for another program is",
          leftovers.new_ones({5: ["/a/y", "", "1"]}, {5: ("/a/x", "", "1")},
                             ["/a"]) == [(5, "/a/x")])
    check("a folder's name is not a beginning",
          not leftovers.under("/ab/x", ["/a"]) and leftovers.under("/a/x", ["/a"]))
    print(f"{sum(results)}/{len(results)} passed")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
