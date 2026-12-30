# RX-SELF_DESTRUCT_REQUEST: Both servers keep this message to themselves. Its effect is checked separately.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-SELF_DESTRUCT_REQUEST

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** self destruct request — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Kept by the server on both. Missing: its effect (self-destruct checks). 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: clients sent: (reliable) 184; unreliable 5; bytes 1; passed on: no other 178; nobody else in 11. Ours: clients sent: (reliable) 251; bytes 1; passed on: no other 242; nobody else in 9.

**Test or tool:** docs/protocol/protocol-reference.md
