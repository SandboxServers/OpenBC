# RX-CLIENT_COLLISION: Both servers keep collision reports to themselves. Their effect is checked separately.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-CLIENT_COLLISION

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** client collision — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Read again on current builds (31 December): message_audit.py over 60 recordings of the original (81d884e1922c) and 55 of ours (846a6f8e and dc22653c, no options on), listing message-audit-20261231-rows.txt. 4431 sent to the original and 4436 to ours (3 recordings each, scene deaths), none passed on by either. Earlier reading: Kept by the server on both. Missing: its effect (collision checks). 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: clients sent: (reliable) 42694; bytes 26 to 30; passed on: no other 40330; nobody else in 2364. Ours: clients sent: (reliable) 60967; bytes 26; passed on: no other 60949; nobody else in 18. Not closed: delivery is shown, the local handling and effect the check also asks for are not.

**Test or tool:** docs/protocol/protocol-reference.md
