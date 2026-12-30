# Set up a development tree

Clone the repository, build the programs and test programs with one `make` command, then run both sets of tests. You
don't need the game.

## Prerequisites

Git, Python 3.11 or later, and a C toolchain.

| You work on | You build with | Command |
|---|---|---|
| Linux, macOS | `cc`, `make` | `make -j4 all tests` |
| Windows, MSYS2 MINGW32 shell | `mingw-w64-i686-gcc`, `make` | `make -j4 all tests PLATFORM=Windows CC=gcc` |
| Linux or WSL, for Windows | `i686-w64-mingw32-gcc`, `make` | `make -j4 all tests PLATFORM=Windows` |

Details and pitfalls are in [Run the unit and integration tests](../testing/unit-and-integration-tests.md).

## Steps

1. Get the source and branch from `main`. Fork first if you don't have write access.

   ```bash
   git clone https://github.com/SandboxServers/OpenBC.git
   cd OpenBC
   git checkout -b <your-branch> origin/main
   ```

2. Build, with the command for your system.
3. Run the C tests and the Python tests.

   ```bash
   make test
   make test-lab
   ```

   `make test-fast` runs the C tests side by side instead. In MSYS2, keep `PLATFORM=Windows CC=gcc` on `make test`
   and `make test-fast`.

   After a build for Windows from Linux or WSL, a plain `make test` builds for Linux again, over the Windows object
   files. In WSL, which runs Windows programs, use `make PLATFORM=Windows test`. Plain Linux can't run them: build and
   test natively in a second clone.

Build into the default `build` folder: the tests that start a server look for it there. One clone holds one system's
object files, so use a second clone for a second system.

> [!CAUTION]
> `build` may also hold your server logs. `make clean` keeps `.log` files; deleting the folder doesn't.

## Check that it works

Each test runner ends with `0 failed` and exit code 0.

## The least to run before a pull request

| Your change | Run |
|---|---|
| Code | a build without warnings, the C tests, `make test-lab` |
| Docs | `make test-lab` (it holds the reference pages to the code and looks for addresses) |
| Validation records | `python tools/validation.py report`, then `python tools/validation.py check` |

If you can't build for a system, say so in the pull request. The online build covers all three.

A server you start while working should get `--no-master`, so it doesn't announce itself publicly.

*Applies to the main branch, the `Makefile`, `tools/run_tests.py` and `tools/test_lab.py`.*
