# RX-COLLISION_ENABLED: Never seen: the original sends it only when its host changes the collision option in its menu.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-COLLISION_ENABLED

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** collision enabled — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

In none of the recordings of either server. The original's host sends it when the collisions option is changed at its main menu. Missing: a scene that does that, or a decision that a dedicated server never does. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out).

**Test or tool:** docs/protocol/protocol-reference.md
