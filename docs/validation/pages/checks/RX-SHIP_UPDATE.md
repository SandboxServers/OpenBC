# RX-SHIP_UPDATE: Not compared here; ship movement and power updates are covered by other checks.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-SHIP_UPDATE

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** ship update — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Not compared by this audit, which leaves state updates out. Field by field in the power, motion and world checks. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out).

**Test or tool:** docs/protocol/protocol-reference.md
