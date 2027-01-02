# RX-SEND_OBJECT: Asked for a ship that has just warped, ours sends it at the place it arrived; the original sends it still flying in, and the asker's screen stays wrong (DIFF-31).

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-SEND_OBJECT

> [!WARNING]
> **To renew, not final.** This check differs on purpose, but we can't confirm it on the current build.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** send object — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Build f6ea25ea against the original 81d884e1922c, farm with --tap, 1 January 2027, scene forgotship, three pairs, msg-rows3 (a new pilot command, forget: Alpha's copy alone loses Beta's ship, then Beta warps within the system). On all six flights Alpha sends 0x1E for Beta's ship once, reliably, 5 bytes, the same bytes, and gets 0x03 for that ship, reliably, to Alpha only; message_compare.py: 0 of 3 steps differ. Alpha has the ship again on both. The reply is 112 bytes on both and every byte after the ship's place, facing and speed is the same (name, map and systems). Those differ: ours sends the arrival point at rest, the original a point on the way in with speed. At the end of the run, about 30 s after the reply, Alpha has Beta's ship about 290 units from where Beta's own game has it on the original (3 of 3), and in the same place on ours (3 of 3). That is DIFF-31, decided 30 December. The pilot commands and scenes of these flights (forget, collisions; forgotship, collisionswitch) are not in main yet: they are as flown in commit 609518c1 (branch records/messages-rows).

**Finding:** checked

**Test or tool:** docs/protocol/protocol-reference.md

**Fixed or seen in:** f6ea25ea
