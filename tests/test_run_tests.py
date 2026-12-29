"""tools/run_tests.py: what counts as a pass."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import run_tests


def part(k, n, ran, of, code=0):
    return code, "x\npart %d/%d: ran %d of %d\n" % (k, n, ran, of), 1.0


def main():
    judge = run_tests.judge
    assert judge([(0, "", 1.0)]) is None
    assert judge([(3, "", 1.0)]) == "exit 3"
    assert judge([part(1, 2, 4, 7), part(2, 2, 3, 7)]) is None
    assert judge([part(1, 2, 4, 7), part(2, 2, 2, 7)])          # one case ran nowhere
    assert judge([part(1, 2, 4, 7), part(2, 2, 3, 8)])
    assert judge([part(1, 2, 4, 7), (0, "said nothing", 1.0)])
    assert "139" in judge([part(1, 2, 4, 7), part(2, 2, 3, 7, 139)])
    code, said, _ = run_tests.run([sys.executable, "-c", "print('hello'); raise SystemExit(5)"])
    assert code == 5 and "hello" in said
    assert run_tests.run(["/no/such/program"])[0] != 0
    print("=== 9 passed, 0 failed ===")


if __name__ == "__main__":
    main()
