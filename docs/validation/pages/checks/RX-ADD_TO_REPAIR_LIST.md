# RX-ADD_TO_REPAIR_LIST: A normal game never sends this message, so there is nothing to compare.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-ADD_TO_REPAIR_LIST

> [!NOTE]
> **Prefinal**: this check is out of reach in dedicated multiplayer, and the result still holds. It is ready for the next release, which makes it final.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** add to repair list — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

In none of the recordings of either server. The original registers the handler that would send it and subscribes it to nothing (read from the rebuilt source), so a stock game never sends it. Ours does not pass a client's on; a mod that sent it would be stopped. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out).

**Test or tool:** docs/protocol/protocol-reference.md
