"""A test that is defined and never called proves nothing: python tests/test_tests_are_called.py

A file that runs its tests through unittest finds the methods of its cases by itself, and
one that looks them up in globals() the functions of the prefix it looks for. Anywhere else
a test has to be named where it is run.
"""
import ast
import glob
import os
import sys

PREFIXES = ("test_", "case_")


def uncalled(source):
    """The test functions of a file that nothing runs, and names defined twice (the first
    of them never runs)."""
    tree = ast.parse(source)
    found = [n for n in tree.body if isinstance(n, (ast.FunctionDef, ast.AsyncFunctionDef))]
    scopes = [found] + [[n for n in c.body if isinstance(n, ast.FunctionDef)]
                        for c in tree.body if isinstance(c, ast.ClassDef)]
    wrong = []
    for scope in scopes:
        names = [n.name for n in scope if n.name.startswith(PREFIXES)]
        wrong += sorted({f"{n} (defined twice)" for n in names if names.count(n) > 1})
    used = {n.id for n in ast.walk(tree) if isinstance(n, ast.Name)}
    text = {n.value for n in ast.walk(tree)
            if isinstance(n, ast.Constant) and isinstance(n.value, str)}
    looked_up = tuple(p for p in PREFIXES if p in text) if "globals" in used else ()
    wrong += [n.name for n in found
              if n.name.startswith(PREFIXES) and n.name not in used
              and not (looked_up and n.name.startswith(looked_up))]
    return wrong


def main():
    results = []

    def check(name, got, want):
        results.append(got == want)
        print("ok  " if got == want else f"FAIL ({got} instead of {want})", name)

    one = "def test_a():\n    pass\n"
    check("one that nothing names", uncalled(one), ["test_a"])
    check("one that is called", uncalled(one + "test_a()\n"), [])
    check("one looked up by its prefix",
          uncalled(one + "[n for n in globals() if n.startswith('test_')]\n"), [])
    check("another prefix than the one looked up",
          uncalled("def case_a():\n    pass\n[n for n in globals() if n.startswith('test_')]\n"),
          ["case_a"])
    check("a method of a unittest case is found by itself",
          uncalled("class A(TestCase):\n    def test_a(self):\n        pass\n"), [])
    check("but not one hidden by a second of its name",
          uncalled("class A(TestCase):\n    def test_a(self):\n        pass\n"
                   "    def test_a(self):\n        pass\n"), ["test_a (defined twice)"])
    for path in sorted(glob.glob(os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                              "*.py"))):
        with open(path, encoding="utf-8") as f:
            found = uncalled(f.read())
        if found:
            check(os.path.basename(path), found, [])
    check("every test of every file is run", all(results), True)
    print(f"{sum(results)}/{len(results)} passed")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
