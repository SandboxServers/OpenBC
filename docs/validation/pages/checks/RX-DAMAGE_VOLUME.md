# RX-DAMAGE_VOLUME: Both send hull holes to newcomers alike. The hole values are not compared one by one.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-DAMAGE_VOLUME

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** damage volume — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

The server's own to a joiner on both, 14 bytes. Missing: the holes' values held against each other for the same damage (world checks). Ours passes on no client's 0x29, as the original does not. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: own, to: one of several, (reliable) 653; bytes 14. Ours: own, to: one of several, (reliable) 125; bytes 14.

**Test or tool:** docs/protocol/protocol-reference.md
