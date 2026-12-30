# NET-11: Not compared yet: which keep-alive messages each side sends when nothing happens.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-11

> [!WARNING]
> **Open. This is not final.** Not looked at yet. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Leave host and client silent. List all transport types used by both sides and their spacing

**It passes when:** Match types and spacing; no type outside 0 to 5 and 0x32 reaches a stock client

## Proof

Original: message 2 after 5 s, types 0 to 5 and 0x32 only; an unknown type loses the rest of the packet

**Note:** Found by the source audit of 2026-12-27
