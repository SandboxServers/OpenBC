# TX-0x2A: A joining game says it is ready the same way on both, and neither server passes it on.

[All checks](../README.md) > [OpenBC wire inventory](../categories/openbc-wire-inventory.md) > TX-0x2A

> [!WARNING]
> **To renew, not final.** This check is shown another way, but we can't confirm it on the current build.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** NewPlayerInGame — correlate 0x2A with stock captures and the dispatcher or mission script

**It passes when:** Verify actual direction, framing, routing, values, timing and resulting state. Document absent cases without emitting synthetic events into stock clients

## Proof

Shown by `packets`: Build f6ea25ea against the original 81d884e1922c, farm with --tap, 1 January 2027, msg-rows2 and msg-rows3, 24 pairs of the scenes forgotship, holes, torpedojoin, pulsejoin, contribreturns, teamfrags and collisionswitch. The joining games send 0x2A reliably, 72 times with the bytes 2a 20 and 6 times with 2a 20 42 on the original's side and 66 and 6 on ours (the six more are the three collisionswitch runs, flown on the original only), the same number in the two runs of every pair, and neither server passes any on. Rule: rules/message-rows.md, values.

Build f6ea25ea against the original 81d884e1922c, farm with --tap, 1 January 2027, msg-rows2 and msg-rows3, 24 pairs of the scenes forgotship, holes, torpedojoin, pulsejoin, contribreturns, teamfrags and collisionswitch. The joining games send 0x2A reliably, 72 times with the bytes 2a 20 and 6 times with 2a 20 42 on the original's side and 66 and 6 on ours (the six more are the three collisionswitch runs, flown on the original only), the same number in the two runs of every pair, and neither server passes any on.

**Finding:** checked

**Test or tool:** docs/protocol/protocol-reference.md

**Fixed or seen in:** f6ea25ea
