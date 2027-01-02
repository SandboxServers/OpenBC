# RX-VERIFY_EXITED_WARP: Both servers tell everybody when a ship comes out of warp, the same way.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-VERIFY_EXITED_WARP

> [!WARNING]
> **To renew, not final.** This check is shown another way, but we can't confirm it on the current build.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** verify exited warp — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Shown by `packets`: Renewed on f6ea25ea against the original 81d884e1922c, 1 January 2027, scene forgotship, three pairs, msg-rows3: 0x1F (16 bytes, a warp within one system) goes reliably to both players on all six flights; message_compare.py: 0 of 3 steps differ. The server only sends this message; direction, framing and bytes over a change of system are TX-0x1F's proof (scene places2, three pairs). Rule: rules/message-rows.md, values.

Renewed on f6ea25ea against the original 81d884e1922c, 1 January 2027, scene forgotship, three pairs, msg-rows3: 0x1F (16 bytes, a warp within one system) goes reliably to both players on all six flights; message_compare.py: 0 of 3 steps differ. The server only sends this message; direction, framing and bytes over a change of system are TX-0x1F's proof (scene places2, three pairs). The pilot commands and scenes of these flights (forget, collisions; forgotship, collisionswitch) are not in main yet: they are as flown in commit 609518c1 (branch records/messages-rows).

**Finding:** checked

**Test or tool:** docs/protocol/protocol-reference.md

**Fixed or seen in:** f6ea25ea
