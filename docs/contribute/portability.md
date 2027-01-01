# Code and test across platforms

All code must build and run on Windows, Linux and macOS. If it works on two, fix the third; if you truly can't, open an
issue instead of dropping it.

## C conventions

- C11 with `-Wall -Wextra -Wpedantic`, and no warnings. The build doesn't turn warnings into errors, so read the output.
- No variable-length arrays, `typeof` or statement expressions.
- Bounded string calls (`snprintf`), and never data from a player as the format.
- Check every seat, subsystem or array index that comes from outside.
- Turn a `dlsym` or `GetProcAddress` result into a function pointer with `memcpy`.
- Third-party code is vendored, such as `src/toml`. Don't add a dependency without discussing it first.

More, with examples: [Coding patterns](../guides/coding-patterns.md).

## Platform guardrails

| Trap | What to do |
|---|---|
| A platform `#ifdef` in the middle of game logic | Put it in a small helper. Use `_WIN32`, and `__APPLE__` only where macOS differs from Linux. |
| Module libraries | `.dll`, `.so`, and `.dylib` on macOS. |
| `-ldl` | Linux only. |
| Sockets | Winsock and BSD differ in start-up, closing, errors and non-blocking mode. |
| Paths and names | Accept `/` and `\`. Match the case of include names: Linux cares. |
| Large local arrays on 32-bit Windows | MinGW can skip the stack's guard page and the program dies without output. Avoid them. |
| Stores into a structure after `memset` with MinGW at `-O2` | Some have been dropped. See the `volatile` workaround in [peer.c](../../src/server/network/peer.c). |

More: [Cross-platform guide](../guides/cross-platform.md) and, for the client's planned libraries,
[tech stack notes](../guides/tech-stack-gotchas.md).

## Regression fixtures to reuse

| Fixture | Use it for |
|---|---|
| [test_util.h](../../tests/test_util.h) | unit tests |
| [test_harness.h](../../tests/test_harness.h) | tests that start a server |
| [memory_net.h](../../tests/memory_net.h) | a network inside the test; [test_telemetry_ticks.c](../../tests/test_telemetry_ticks.c) also shows a clock the test turns |
| [stock_packets.h](../../tests/stock_packets.h), [stock_spawns.h](../../tests/stock_spawns.h) | bytes from stock games. If such a test fails, the code is wrong, not the data. |

A test that links server code may need its own rule in the [Makefile](../../Makefile), above the general `test_%` rule.

## What checks your platform

The [online build](../../azure-pipelines.yml) builds and runs the C tests on all three for pull requests to `main`. It
runs only two of the Python tests. A test that waits for the network should also be run on Windows several times,
because timing differs there.

Built and tested online isn't the same as used by a person: nobody has run the macOS server by hand. Say which of the
two you did.

*Applies to the main branch.*
