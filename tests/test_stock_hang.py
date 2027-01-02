"""tools/stock_hang.py: which message box makes the hang report keep all the memory."""
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
                                "tools"))
import stock_hang  # noqa: E402

CHECKS = []


def check(what, holds):
    CHECKS.append(holds)
    if not holds:
        print(f"FAIL: {what}")


def main():
    # the C runtime's box has its own title; "Runtime Error!" begins the text inside
    box = ("Microsoft Visual C++ Runtime Library | OK | Runtime Error! Program: "
           "C:\\game\\stbc.exe R6025 - pure virtual function call")
    check("the runtime's box is known", stock_hang.runtime_error([box]))
    check("another box is not one",
          not stock_hang.runtime_error(["Star Trek | OK | Disconnected"]))
    check("no box is none", not stock_hang.runtime_error([]))
    with tempfile.TemporaryDirectory() as folder:
        check("the first dump", stock_hang.dump_name(folder) == "hang.dmp")
        with open(os.path.join(folder, "hang.dmp"), "wb"):
            pass
        check("a second dump replaces none", stock_hang.dump_name(folder) == "hang-2.dmp")
    print(f"=== {sum(CHECKS)}/{len(CHECKS)} passed ===")
    return 0 if all(CHECKS) else 1


if __name__ == "__main__":
    sys.exit(main())
