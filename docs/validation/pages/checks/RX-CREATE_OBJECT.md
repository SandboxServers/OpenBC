# RX-CREATE_OBJECT: Shots in flight and the starbase are sent as by the original, since the pulse bolt's orientation was mended.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-CREATE_OBJECT

> [!WARNING]
> **To renew, not final.** This check is shown another way, but we can't confirm it on the current build.

**How it is known:** Measured: counted over many runs.

## What is checked

**Do:** create object — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Shown by `statistics`: Against the original 81d884e1922c, farm with --tap, 1 and 2 January 2027; all reliable, each to the player who needs it. Shots in flight, sent to a joiner (68 bytes): torpedoes, 24 on each side, build f6ea25ea, scene torpedojoin, three pairs, msg-rows2: every compared field the same; the object number and the seat byte that follows from it differ, position and velocity are measurements; no orientation on either, also when fired sideways (scene torpedojoinside, original, two runs, msg-rows6). Pulse bolts, build 134960a5 (PR #547, in main), scenes pulsejoin and pulsejoinup, msg-rows7: in five pairs with bolts on both the same, and the orientation follows the flight within 0.004 on both; a sixth pair had none in flight on ours. The starbase (90 bytes), build f6ea25ea, scenes starbaseliving and starbaserestart, six pairs, msg-rows8 and msg-rows4, 24 on each side: length, species, name, map and system health the same; object number differs; its place and facing are drawn anew by each host (the original's own runs differ), 381 to 393 units from the middle on both. That place is not in the rule's list, which names ships. Evidence engineering's second reading: the station's place and facing need their own test, fixed beforehand, on new runs (rules/message-rows.md). The station's test, committed in rules/message-rows.md before these runs (3a37a6e1): scene starbaserounds, three pairs, build 134960a5, msg-rows9, 105 stations a side; all seven two-sample tests above 0.01/7 (smallest p 0.026, the distance); every rotation of length 1; every other field the same. Rule: rules/message-rows.md, values and the station test.

Against the original 81d884e1922c, farm with --tap, 1 and 2 January 2027; all reliable, each to the player who needs it. Shots in flight, sent to a joiner (68 bytes): torpedoes, 24 on each side, build f6ea25ea, scene torpedojoin, three pairs, msg-rows2: every compared field the same; the object number and the seat byte that follows from it differ, position and velocity are measurements; no orientation on either, also when fired sideways (scene torpedojoinside, original, two runs, msg-rows6). Pulse bolts, build 134960a5 (PR #547, in main), scenes pulsejoin and pulsejoinup, msg-rows7: in five pairs with bolts on both the same, and the orientation follows the flight within 0.004 on both; a sixth pair had none in flight on ours. The starbase (90 bytes), build f6ea25ea, scenes starbaseliving and starbaserestart, six pairs, msg-rows8 and msg-rows4, 24 on each side: length, species, name, map and system health the same; object number differs; its place and facing are drawn anew by each host (the original's own runs differ), 381 to 393 units from the middle on both. That place is not in the rule's list, which names ships. Evidence engineering's second reading: the station's place and facing need their own test, fixed beforehand, on new runs (rules/message-rows.md). The station's test, committed in rules/message-rows.md before these runs (3a37a6e1): scene starbaserounds, three pairs, build 134960a5, msg-rows9, 105 stations a side; all seven two-sample tests above 0.01/7 (smallest p 0.026, the distance); every rotation of length 1; every other field the same.

**Finding:** checked

**Test or tool:** docs/protocol/protocol-reference.md

**Fixed or seen in:** 134960a5
