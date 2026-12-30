# TX-0x0B: A normal game never sends this message, so there is nothing to compare.

[All checks](../README.md) > [OpenBC wire inventory](../categories/openbc-wire-inventory.md) > TX-0x0B

> [!NOTE]
> **Prefinal**: this check is out of reach in dedicated multiplayer, and the result still holds. It is ready for the next release, which makes it final.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** AddToRepairList — correlate 0x0B with stock captures and the dispatcher or mission script

**It passes when:** Verify actual direction, framing, routing, values, timing and resulting state. Document absent cases without emitting synthetic events into stock clients

## Proof

In none of the recordings of either server. The original registers the handler that would send it and subscribes it to nothing (read from the rebuilt source), so a stock game never sends it. Ours does not pass a client's on; a mod that sent it would be stopped. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out).

**Test or tool:** docs/protocol/protocol-reference.md
