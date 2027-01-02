# RX-CREATE_OBJECT: A joiner is sent the shots in flight as by the original, but a pulse bolt without its orientation.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-CREATE_OBJECT

> [!WARNING]
> **Different. This is not final.** openbc-server differs here, or a later flight disagreed with the result. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** create object — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Build f6ea25ea against the original 81d884e1922c, farm with --tap, 1 January 2027, msg-rows2, scenes torpedojoin and pulsejoin, three pairs each. 0x02 for shots in flight, sent to a joiner, 68 bytes, reliable. Torpedoes, 24 on each side: class, kind, orientation, speed, name, system, shooter, target and length are the same; the object number and the seat byte that follows from it differ (ours numbers them in an unused seat's range), position and velocity are measurements. Pulse bolts (4 on ours, 2 on the original, by what was in flight): all of that the same but the orientation, where the original sends the bolt's own, turned about 2 degrees to one side (0.9998, 0.003, 0, +-0.018), and ours a plain forward one (1, 0, 0, 0). Mended in PR #547 (134960a5), not yet merged. 2 January 2027, msg-rows7, build 134960a5 against the original 81d884e1922c, scenes pulsejoin and pulsejoinup: in five pairs with bolts sent on both (2 fired ahead, 3 after turning back and up) every compared field is the same and the orientation follows the flight within 0.004 on both; a sixth pair had no bolt in flight at a join on ours. Still open in this row: what is not a shot in flight.

**Finding:** seen

**Test or tool:** docs/protocol/protocol-reference.md

**Fixed or seen in:** f6ea25ea
