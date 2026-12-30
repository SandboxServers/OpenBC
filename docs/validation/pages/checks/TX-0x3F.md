# TX-0x3F: A joining player gets the score setup message alike; its values are checked elsewhere.

[All checks](../README.md) > [OpenBC wire inventory](../categories/openbc-wire-inventory.md) > TX-0x3F

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** SCORE_INIT_MESSAGE — correlate 0x3F with stock captures and the dispatcher or mission script

**It passes when:** Verify actual direction, framing, routing, values, timing and resulting state. Document absent cases without emitting synthetic events into stock clients

## Proof

Reliable, 18 bytes, one player, on both. Missing: the values compared (MODE checks). 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: own, to: one of several, (reliable) 61; bytes 18. Ours: own, to: one of several, (reliable) 54; bytes 18.

**Test or tool:** docs/protocol/protocol-reference.md
