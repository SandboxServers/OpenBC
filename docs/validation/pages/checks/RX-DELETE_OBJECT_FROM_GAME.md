# RX-DELETE_OBJECT_FROM_GAME: Both remove the starbase alike at a restart; ours also takes a wreck off the other screens before the seat's new ship, on purpose (DIFF-13).

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-DELETE_OBJECT_FROM_GAME

> [!WARNING]
> **To renew, not final.** This check differs on purpose, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** delete object from game — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Build f6ea25ea against the original 81d884e1922c, farm with --tap, 1 and 2 January 2027. Both: scene starbaseliving (a round restart with the starbase standing), three pairs, msg-rows8: 0x14 for the starbase goes reliably to both players, 5 bytes, the same bytes, on all six flights. Ours only: msg-rows2, 18 pairs; the original sends no other 0x14, ours sends 44, reliable, 5 bytes, each followed within 1.5 s by the new ship of that seat (42 at a join, 2 after a self-destruct), to the players other than the one getting the ship: the clearing of a wreck before the new ship is announced, DIFF-13.

**Finding:** checked

**Test or tool:** docs/protocol/protocol-reference.md

**Fixed or seen in:** f6ea25ea

## What changed since

- e23d8b2 Relay: a shot must name a weapon of the sender's ship
- 2b93227 Server browser queries are answered as by the original: the keys asked, rising numbers, parts
- 04a8af8 Relay: a state message must name a system of a ship
- e0e4c86 Who did damage and then left is still credited when the ship dies
