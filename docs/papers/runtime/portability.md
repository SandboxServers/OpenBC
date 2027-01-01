# Timing and representation across platforms

The server is built for Windows, Linux and macOS from the same code, and the three differ in clocks, floating-point
arithmetic and how much has been tried on them.

For a host: Windows and Linux are the ones to use. The macOS build has not been run by hand.

Read at commit `b1a00877`. Read, not run; nothing was built for this page. Numbers and order checked against ed287389;
what has changed since was read at `7fba138b`.

## Builds

The [Makefile](../../../Makefile) picks the platform from the system it runs on.

| Target | Compiler | Note |
|---|---|---|
| Windows | 32-bit MinGW (`i686-w64-mingw32-gcc`) | Built natively with MinGW or cross-compiled with `PLATFORM=Windows` |
| Linux | `cc` | Threads and dynamic loading linked |
| macOS | `cc` | No separate dynamic-loading library |

No build workflow is tracked in the repository at this commit, so this page claims no automatic build.

## Float comparisons

A 32-bit Windows build can hold a value such as `0.1f` to more digits than it stores. A shield facing at exactly a
tenth could then compare differently than on Linux. [facing_holds](../../../src/shared/game/combat.c) forces both
sides to stored floats, and `a_facing_at_a_tenth_stops_shots_in_and_not_out`
([test_combat_damage.c](../../../tests/test_combat_damage.c)) expects the boundary. Other boundaries have not been
audited for this.

## Clocks

| | Windows | Linux and macOS |
|---|---|---|
| Millisecond clock | Performance counter | Monotonic clock |
| Processor time per tick | Steps of 16 ms | Finer |
| Loop wait | 1 ms sleep with the system timer set fine | 1 ms sleep |

So a single tick's measured duration means little on Windows; look at a minute of them. See
[simulation time](../tick-order.md).

## Representation

Numbers go onto the network byte by byte in little-endian order
([buffer.c](../../../src/shared/protocol/buffer.c)). A big-endian machine has not been tried, and this page does not
claim one works. The network is IPv4 only.

A Windows build and a Linux build share a `build/` folder badly: their object files differ. Use separate folders
(`BUILD=`).

## Compiler behaviour

The code avoids some structure writes after clearing memory with a byte-by-byte volatile copy, after an optimisation
on the 32-bit Windows compiler lost a peer's address. The project records this; it was not reproduced here.

## Other differences

- Process memory in telemetry is read on Windows and Linux; on macOS the current figure is told as 0 (the peak is read).
- Writer threads use each system's own primitives ([writer.c](../../../src/shared/log/writer.c)).

## What has been tried

The [sizing measurement](../../host/sizing-and-performance.md) was on Linux under WSL. Which tests run on which system
for a given commit is not recorded on this page. Before relying on a platform, run `make test` on it.

## Keeping this right

Reopened by a change to the Makefile's platform rules, to clock code, or by a new float boundary.
