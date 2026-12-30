# RX-VERIFY_EXITED_WARP: This message never appeared in any recording; a run with warp is needed.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-VERIFY_EXITED_WARP

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** verify exited warp — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

In none of the recordings of either server. Missing: a scene with warp. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out).

**Test or tool:** docs/protocol/protocol-reference.md
