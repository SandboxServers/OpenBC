# TX-0x2A: Both servers treat the ready message alike. What joining then does is checked separately.

[All checks](../README.md) > [OpenBC wire inventory](../categories/openbc-wire-inventory.md) > TX-0x2A

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** NewPlayerInGame — correlate 0x2A with stock captures and the dispatcher or mission script

**It passes when:** Verify actual direction, framing, routing, values, timing and resulting state. Document absent cases without emitting synthetic events into stock clients

## Proof

Kept by the server on both, and followed by the same join messages. Missing: the join's effect is held by the join checks. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: clients sent: (reliable) 580; bytes 2; passed on: no other 303; nobody else in 277. Ours: clients sent: (reliable) 558; bytes 2; passed on: no other 291; nobody else in 267.

**Test or tool:** docs/protocol/protocol-reference.md
