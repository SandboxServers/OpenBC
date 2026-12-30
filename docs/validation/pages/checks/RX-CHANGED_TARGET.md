# RX-CHANGED_TARGET: Both servers keep target changes to themselves. Their effect is checked separately.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-CHANGED_TARGET

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** changed target — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Kept by the server on both. Missing: its effect on the server (target checks). 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: clients sent: (reliable) 8288; bytes 21; passed on: no other 8286; nobody else in 2. Ours: clients sent: (reliable) 9953; bytes 21; passed on: no other 9944; nobody else in 9.

**Test or tool:** docs/protocol/protocol-reference.md
