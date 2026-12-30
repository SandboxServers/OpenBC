# RX-START_CLOAKING: A normal game never sends this message, so there is nothing to compare.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-START_CLOAKING

> [!NOTE]
> **Prefinal**: this check is out of reach in dedicated multiplayer, and the result still holds. It is ready for the next release, which makes it final.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** start cloaking — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

In none of the recordings of either server. Nothing in the original posts the event that would send it (read from the rebuilt source); cloaking travels in the state update's flag. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out).

**Test or tool:** docs/protocol/protocol-reference.md
