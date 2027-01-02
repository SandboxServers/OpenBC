# TX-0x1E: A game that lacks a ship it is told of asks for it the same way on both servers, and gets it.

[All checks](../README.md) > [OpenBC wire inventory](../categories/openbc-wire-inventory.md) > TX-0x1E

> [!WARNING]
> **To renew, not final.** This check is shown another way, but we can't confirm it on the current build.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** RequestObject — correlate 0x1E with stock captures and the dispatcher or mission script

**It passes when:** Verify actual direction, framing, routing, values, timing and resulting state. Document absent cases without emitting synthetic events into stock clients

## Proof

Shown by `packets`: Build f6ea25ea against the original 81d884e1922c, farm with --tap, 1 January 2027, scene forgotship, three pairs, msg-rows3 (a new pilot command, forget: Alpha's copy alone loses Beta's ship, then Beta warps within the system). On all six flights Alpha sends 0x1E for Beta's ship once, reliably, 5 bytes, the same bytes, and gets 0x03 for that ship, reliably, to Alpha only; message_compare.py: 0 of 3 steps differ. Alpha has the ship again on both. Rule: rules/message-rows.md, values.

Build f6ea25ea against the original 81d884e1922c, farm with --tap, 1 January 2027, scene forgotship, three pairs, msg-rows3 (a new pilot command, forget: Alpha's copy alone loses Beta's ship, then Beta warps within the system). On all six flights Alpha sends 0x1E for Beta's ship once, reliably, 5 bytes, the same bytes, and gets 0x03 for that ship, reliably, to Alpha only; message_compare.py: 0 of 3 steps differ. Alpha has the ship again on both. What the reply carries is graded in RX-SEND_OBJECT. The pilot commands and scenes of these flights (forget, collisions; forgotship, collisionswitch) are not in main yet: they are as flown in commit 609518c1 (branch records/messages-rows).

**Finding:** checked

**Test or tool:** docs/protocol/protocol-reference.md

**Fixed or seen in:** f6ea25ea
