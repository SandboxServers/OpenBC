# RX-COLLISION_ENABLED: The original tells players when its host switches collisions during a game; our server has no such switch.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-COLLISION_ENABLED

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** collision enabled — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Scene collisionswitch on the original, three runs, f6ea25ea lab, 1 January 2027, msg-rows3: its player-side option switches players' collisions off and on, and each time both players get 0x16, reliably, 2 bytes (16 20 off, 16 21 on). Ours has no way to change the setting during a game and never sends it. Waiting for the owner's answer (question 41 on the owner's page); closes as a deliberate difference with it. The pilot commands and scenes of these flights (forget, collisions; forgotship, collisionswitch) are not in main yet: they are as flown in commit 609518c1 (branch records/messages-rows).

**Finding:** checked

**Test or tool:** docs/protocol/protocol-reference.md

**Fixed or seen in:** f6ea25ea
