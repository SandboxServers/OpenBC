# Run the unit and integration tests

You can build OpenBC and run all its own tests on Windows, Linux or macOS, without the game. These tests show that the
code does what we meant. To show that it does what the original does, see
[Compare OpenBC with the original](compare-with-the-original.md).

## The least to run

| You changed | Run | Also |
|---|---|---|
| Only documentation | `python tests/test_docs_pages.py`, `python tests/test_reference_pages.py`, `python tests/test_doc_commands.py`, `python tools/validation.py check` | no build needed |
| Gameplay or protocol code | `make -j4 all tests`, `make test-fast`, `make test-lab` | to claim it matches the original, [fly it](compare-with-the-original.md) |

## Prerequisites

| System | You need |
|---|---|
| Linux, macOS | a C compiler (`cc`), `make`, Python 3.11 or later |
| Windows | MSYS2 with the 32-bit MinGW toolchain (`mingw-w64-i686-gcc`, `make`), Python 3.11 or later |
| Linux or WSL, building for Windows | `i686-w64-mingw32-gcc`, `make` |

The Python tools use the standard library only. One Python test asks `git` for the list of files, so work in a clone.

## Build

On Linux or macOS:

```bash
make -j4 all tests
```

On Windows, in an MSYS2 MINGW32 shell:

```bash
make -j4 all tests PLATFORM=Windows CC=gcc
```

To build Windows programs from Linux or WSL:

```bash
make -j4 all tests PLATFORM=Windows
```

In MSYS2, add `PLATFORM=Windows CC=gcc` to every `make` command that builds, including `test` and `test-fast` below.

`all` builds the programs. `tests` only builds the test programs, and doesn't run them.

> [!IMPORTANT]
> Build into the default `build` folder, and run the tests from the top of the repository. The tests that start a
> server look for it at `build/openbc-server`, whatever `BUILD=` says.

If you build for both Linux and Windows from one clone, the two sets of object files collide in `build`. Use a second
clone for the other system.

## Run the C tests

Side by side, which is the quickest way:

```bash
make test-fast
```

On Windows outside `make`, with the MinGW `bin` folder on `PATH`:

```bash
python -B tools/run_tests.py
```

One after another:

```bash
make test
```

If you built for Windows from WSL, use `make PLATFORM=Windows test`. `test-fast` looks for programs without `.exe`
there. A plain `make test` or `make test-fast` would build for Linux over the Windows object files. Linux without WSL
can't run Windows programs: build and test natively in a second clone.

To run one suite and see each case:

```bash
./build/tests/test_protocol
```

On Windows the file is `test_protocol.exe`. To run only the cases whose name contains some text, set
`OBC_TEST_FILTER=<text>`. A filter that matches nothing fails.

## Run the Python tests and the record check

```bash
make test-lab
```

or, without `make`:

```bash
python -B tools/test_lab.py
```

This runs every `.py` file in `tests/` and then `tools/validation.py check`. A test has to end with `N/N passed`, so one
that ran nothing fails. It needs no build.

## Check that it works

Each runner ends with a line like `=== N passed, 0 failed ===` and exits with code 0.

A run that tested nothing must not pass. A C test program in which no case ran prints `FAIL: no test case ran`; a
Python test has to print `N/N passed` with N above zero. If you use `OBC_TEST_FILTER`, check that the case you meant
is named in the output.

## What the tests cover

| Kind | Examples in `tests/` | What it holds the code against |
|---|---|---|
| Wire format and protocol | `test_protocol.c`, `test_game_builders.c`, `test_game_events.c`, `test_opcode_coverage.c` | our reading of the protocol |
| Bytes a stock game or the original server sent | `test_stock_vectors.c`, `test_stock_checksums.c`, `test_stock_client_packets.c`, `test_serialization_parity.c` | recorded traffic. If one fails, the code is wrong, not the data |
| A real server process over loopback | `test_join_flow.c`, `test_networked_battle.c`, `test_server_door.c` | what a client is actually sent |
| Whether all players see one world | `test_world_convergence.c` | each client's world, rebuilt from its bytes |
| Combat, power, repair, collisions | `test_combat_damage.c`, `test_hit_places.c`, `test_held_weapons.c`, `test_tractor.c` | ship data and measurements |
| Telemetry changes nothing sent | `test_telemetry_ticks.c`, `test_telemetry_wire.c` | the same bytes with telemetry off and on |
| Two versions of the server send the same | `test_stock_wire.c` | three whole games, played twice, the same bytes; and the bytes to compare versions with |
| The lab's tools | `test_stock_controls.py`, `test_set_judge.py`, `test_group_judge.py`, `test_validation.py` | made-up runs that must be graded a certain way |
| Repository hygiene | `test_no_addresses.py`, `test_telemetry_coverage.py` | rules for what may be committed, and docs that match the code |

A case marked `RUN_KNOWN_GAP` is right about the original but not yet met by the server. It's reported and doesn't fail
the suite, and once it starts to pass the suite fails until it's turned into a normal case.

## Compare what two versions send

A change that players without a mod shouldn't notice leaves every byte the server sends as it was. To see that, build
the test in both versions with the same compiler, and compare what it writes:

```sh
make build/tests/test_stock_wire            # in each of the two source folders
build/tests/test_stock_wire fight fight.bin
build/tests/test_stock_wire starbase starbase.bin
build/tests/test_stock_wire travel travel.bin
for game in fight starbase travel; do cmp old/$game.bin new/$game.bin; done
```

The sums it prints differ between compilers and systems, so compare only files from the same one. The three games
hold joins, a fight, deaths, a late join, a round with the starbase, a warp, a cloak and a tractor beam, but no captains.

## What continuous integration runs

[azure-pipelines.yml](../../azure-pipelines.yml) builds on Linux, macOS and Windows for pushes and pull requests to
`main`, and runs `tools/run_tests.py` plus `tests/test_mission_control.py`. It doesn't run the other Python tests or
the record check. Run `make test-lab` yourself.

## Add a test

Put a `tests/test_<name>.c` file using `test_util.h`, or a `tests/test_<name>.py` file that prints `N/N passed`. Both
are found without changing the Makefile. A test that starts a server uses `test_harness.h`.

## Related

- [Run fights with nobody at the PC](staged-fights.md)
- [What "proven" means](what-proven-means.md)

*Applies to: the `Makefile`, `tools/run_tests.py` and `tools/test_lab.py`.*
