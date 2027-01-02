# RX-HOST_EVENT: The original still reports a part as beyond repair a few seconds after its ship has died; ours does not.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-HOST_EVENT

> [!WARNING]
> **Different. This is not final.** openbc-server differs here, or a later flight disagreed with the result. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** host event — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Build f6ea25ea against the original 81d884e1922c, farm with --tap, 1 January 2027, scene teamfrags, three pairs, msg-rows2. 0x06 sent to the first player: 0x8000df and 0x80004e counts alike (44 or 45 and 6); ours also sends five 0x800015 (DIFF-17). 0x800075, system cannot be repaired: ours 8 in all three runs, the original 11 or 12. The eight that ours sends match in part and time; the original's extra ones come 2 to 4 s after each of Beta's ships dies, for that ship's first-numbered part, and in one run one 0x800074 besides. Ours sends nothing more from a ship that has died. Also open from the archive: 16 repair-queue events ours sent to one player only, not explained.

**Finding:** seen

**Test or tool:** docs/protocol/protocol-reference.md

**Fixed or seen in:** f6ea25ea
