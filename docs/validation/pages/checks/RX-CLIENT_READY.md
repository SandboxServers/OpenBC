# RX-CLIENT_READY: Both servers keep the ready message and answer it with the same mission settings.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-CLIENT_READY

> [!WARNING]
> **To renew, not final.** This check is shown another way, but we can't confirm it on the current build.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** client ready — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Shown by `packets`: Build f6ea25ea against the original 81d884e1922c, farm with --tap, 1 January 2027, msg-rows2 and msg-rows3, 24 pairs of the scenes forgotship, holes, torpedojoin, pulsejoin, contribreturns, teamfrags and collisionswitch. The joining games send 0x2A reliably, 72 times with the bytes 2a 20 and 6 times with 2a 20 42 on the original's side and 66 and 6 on ours (the six more are the three collisionswitch runs, flown on the original only), the same number in the two runs of every pair, and neither server passes any on. The server's first answer is the mission settings, 0x35, to that player: message_audit.py and message_compare.py over 345 pairs of the archive, 0 of 321 steps differ; JOIN-05 holds its bytes. What else a joiner is then told is graded in the rows of those messages (0x02, 0x03, 0x37, 0x14). Rule: rules/message-rows.md, values and effect.

Build f6ea25ea against the original 81d884e1922c, farm with --tap, 1 January 2027, msg-rows2 and msg-rows3, 24 pairs of the scenes forgotship, holes, torpedojoin, pulsejoin, contribreturns, teamfrags and collisionswitch. The joining games send 0x2A reliably, 72 times with the bytes 2a 20 and 6 times with 2a 20 42 on the original's side and 66 and 6 on ours (the six more are the three collisionswitch runs, flown on the original only), the same number in the two runs of every pair, and neither server passes any on. The server's first answer is the mission settings, 0x35, to that player: message_audit.py and message_compare.py over 345 pairs of the archive, 0 of 321 steps differ; JOIN-05 holds its bytes. What else a joiner is then told is graded in the rows of those messages (0x02, 0x03, 0x37, 0x14).

**Finding:** checked

**Test or tool:** docs/protocol/protocol-reference.md

**Fixed or seen in:** f6ea25ea
