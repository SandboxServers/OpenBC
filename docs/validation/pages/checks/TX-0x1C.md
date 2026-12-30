# TX-0x1C: Not compared here; ship movement and power updates are covered by other checks.

[All checks](../README.md) > [OpenBC wire inventory](../categories/openbc-wire-inventory.md) > TX-0x1C

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** StateUpdate — correlate 0x1C with stock captures and the dispatcher or mission script

**It passes when:** Verify actual direction, framing, routing, values, timing and resulting state. Document absent cases without emitting synthetic events into stock clients

## Proof

Not compared by this audit, which leaves state updates out. Field by field in the power, motion and world checks. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out).

**Test or tool:** docs/protocol/protocol-reference.md
