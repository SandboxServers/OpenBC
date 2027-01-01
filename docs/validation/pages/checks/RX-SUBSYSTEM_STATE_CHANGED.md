# RX-SUBSYSTEM_STATE_CHANGED: System switches are passed on alike. Switches the server makes itself are checked separately.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-SUBSYSTEM_STATE_CHANGED

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** subsystem state changed — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Read again on current builds (31 December): message_audit.py over 60 recordings of the original (81d884e1922c) and 55 of ours (846a6f8e and dc22653c, no options on), listing message-audit-20261231-rows.txt. Original: 209 sent; passed on to all others 129, to all others and the sender 27, nobody else in 53. Ours: 217 sent; 140, 29 and 48. Never to only some of the others, and none kept while somebody else was in, on either. Earlier reading: A client's is passed on alike, another player's ship included, as the original does. Ours now sends switches of its own too. Missing: when the server switches a system itself (engineering checks); about 1 in 20 of a client's is passed to nobody on both, not explained. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: clients sent: (reliable) 575; bytes 18; passed on: all others (reliable) 368; all others, sender too (reliable) 93; nobody else in 88; no other 23; some of the others (reliable) 2; nobody else in, sender too (reliable) 1; own, to: everybody, (reliable) 67; one of several, (reliable) 52; the only one in, (reliable) 5; bytes 18. Ours: clients sent: (reliable) 471; bytes 18; passed on: all others (reliable) 280; nobody else in 104; all others, sender too (reliable) 60; no other 25; nobody else in, sender too (reliable) 2; own, to: everybody, (reliable) 39; one of several, (reliable) 36; the only one in, (reliable) 7; bytes 18. Not closed: delivery is shown, the local handling and effect the check also asks for are not.

**Finding:** checked

**Test or tool:** docs/protocol/protocol-reference.md

**Fixed or seen in:** 9fc4374
