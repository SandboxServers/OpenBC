# NET-11: An idle player's line is kept the same way: one small message every five seconds, each way.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-11

> [!WARNING]
> **To renew, not final.** This check is shown another way, but we can't confirm it on the current build.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** Leave host and client silent. List all transport types used by both sides and their spacing

**It passes when:** Match types and spacing; no type outside 0 to 5 and 0x32 reaches a stock client

## Proof

Shown by `packets`: Packet taps of three pairs (scene portdead): a player at the ship menu with nothing to do for 30 s. Server and client each send only transport type 2, every 5.02 s, on the original and on ours. The player had a ship before; a lobby before the first choice was not measured

fights-m0 PD1-3, packet taps, Beta at the ship menu 30 s: both servers, both directions, only transport type 2, median spacing 5.02 s.

**Note:** Found by the source audit of 2026-12-27
