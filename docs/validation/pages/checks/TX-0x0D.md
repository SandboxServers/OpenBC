# TX-0x0D: Both servers keep target changes to themselves. Their effect is checked separately.

[All checks](../README.md) > [OpenBC wire inventory](../categories/openbc-wire-inventory.md) > TX-0x0D

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** PythonEvent2 — correlate 0x0D with stock captures and the dispatcher or mission script

**It passes when:** Verify actual direction, framing, routing, values, timing and resulting state. Document absent cases without emitting synthetic events into stock clients

## Proof

Kept by the server on both. Missing: its effect on the server (target checks). 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: clients sent: (reliable) 8288; bytes 21; passed on: no other 8286; nobody else in 2. Ours: clients sent: (reliable) 9953; bytes 21; passed on: no other 9944; nobody else in 9.

**Test or tool:** docs/protocol/protocol-reference.md
