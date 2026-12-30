# RX-CREATE_OBJECT: Ship creation messages look alike. What a newcomer gets is not yet compared field by field.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-CREATE_OBJECT

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** create object — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Missing: the values replayed to a joiner, held against the original field by field (SPAWN checks). 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: own, to: everybody, (reliable) 79; one of several, (reliable) 78; the only one in, (reliable) 45; bytes 68 to 90. Ours: own, to: everybody, (reliable) 85; one of several, (reliable) 64; the only one in, (reliable) 39; bytes 68 to 90.

**Test or tool:** docs/protocol/protocol-reference.md
