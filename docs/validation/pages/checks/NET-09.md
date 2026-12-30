# NET-09: Not tested: a client whose network port changes in mid-match; the original goes on knowing it.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-09

> [!WARNING]
> **Open. This is not final.** Not looked at yet. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Change the source port of a client in the middle of a match, as a router does, and keep sending

**It passes when:** The match goes on; answers go to the new port; no second player and no ghost

## Proof

The original knows a sender by the ID in the packet and notes the last port. JOIN-03 covers only a new connection from another port

**Note:** Found by the source audit of 2026-12-27
