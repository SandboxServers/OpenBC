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


def calls(tree, name):
    return [n for n in ast.walk(tree) if isinstance(n, ast.Call)
            and name in (getattr(n.func, "id", None), getattr(n.func, "attr", None))]


def lookups(tree):
    """The prefixes a file looks its tests up by: what a loop or comprehension over
    globals() asks each name to start with."""
    found = set()
    loops = (ast.For, ast.ListComp, ast.SetComp, ast.GeneratorExp, ast.DictComp)
    for node in ast.walk(tree):
        if not isinstance(node, loops):
            continue
        over = [node.iter] if isinstance(node, ast.For) else [g.iter for g in node.generators]
        if any(calls(source, "globals") for source in over):
            found |= {a.value for call in calls(node, "startswith") for a in call.args
                      if isinstance(a, ast.Constant) and a.value in PREFIXES}
    return tuple(found)


def uncalled(source):
    """The test functions of a file that nothing runs, and names defined twice (the first
    of them never runs)."""
    tree = ast.parse(source)
    functions = (ast.FunctionDef, ast.AsyncFunctionDef)
    found, blocks = [], list(tree.body)
    while blocks:       # also inside "if", "try" and the like, not inside functions and classes
        node = blocks.pop(0)
        if isinstance(node, functions):
            found.append(node)
        elif not isinstance(node, ast.ClassDef):
            blocks += [n for n in ast.iter_child_nodes(node)
                       if isinstance(n, (ast.stmt, ast.excepthandler, ast.match_case))]
    scopes = [[n for n in owner.body if isinstance(n, functions)]
              for owner in [tree] + [c for c in tree.body if isinstance(c, ast.ClassDef)]]
    wrong = []
    for scope in scopes:
        names = [n.name for n in scope if n.name.startswith(PREFIXES)]
        wrong += sorted({f"{n} (defined twice)" for n in names if names.count(n) > 1})
    used = {n.id for n in ast.walk(tree) if isinstance(n, ast.Name)}
    looked_up = lookups(tree)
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
    check("one defined inside a block", uncalled("if True:\n    def test_a():\n        pass\n"),
          ["test_a"])
    check("globals() and a prefix that look nothing up",
          uncalled(one + 'globals().get("__name__")\nprefix = "test_"\n'), ["test_a"])
    check("looked up by a loop",
          uncalled(one + "for n, f in list(globals().items()):\n"
                         "    if n.startswith('test_'):\n        f()\n"), [])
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
