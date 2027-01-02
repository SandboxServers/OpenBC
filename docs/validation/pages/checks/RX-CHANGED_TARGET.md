# RX-CHANGED_TARGET: A target change has no effect on a dedicated host: kept by both, nothing new sent after it, and a later joiner is told the same.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-CHANGED_TARGET

> [!WARNING]
> **To renew, not final.** This check is shown another way, but we can't confirm it on the current build.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** changed target — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Shown by `packets`: A target change has no effect on a dedicated host: kept by both, nothing new sent after it, and a later joiner is told the same. 31 December, build dc22653c (branch work/first-switch, not on main, its option off) against the original 81d884e1922c, farm machine-c with --tap: scene msgeffects 1 (out-fx) and 2 (out-fx2), three pairs each. Read, not flown (decomp dbae32c): the host processes ET_TARGET_WAS_CHANGED (MultiplayerGame::ReceiveHostEventMessage); no handler calls SetTarget from it and ChangedTargetHandler does nothing on a host. Flown: no 0x0D from either server; no kind of 0x06 in the 2 s after that was not in the 5 s before (12 runs); the third player's join after the change brings the same ship message for the sender as its join before it (ours byte for byte, the original's but for up to 12 bytes within 28 to 39, 3 runs each). Delivery over 60 and 55 recordings: message-audit-20261231-rows.txt. Second read by evidence engineering from the recordings.

31 December, build dc22653c against the original 81d884e1922c, farm machine-c with --tap: scene msgeffects 1 (out-fx) and 2 (out-fx2), three pairs each. Read, not flown (decomp dbae32c): the host processes ET_TARGET_WAS_CHANGED (MultiplayerGame::ReceiveHostEventMessage); no handler calls SetTarget from it and ChangedTargetHandler does nothing on a host. Flown: no 0x0D from either server; no kind of 0x06 in the 2 s after that was not in the 5 s before (12 runs); the third player's join after the change brings the same ship message for the sender as its join before it (ours byte for byte, the original's but for up to 12 bytes within 28 to 39, 3 runs each). Earlier: Kept by the server on both. Missing: its effect on the server (target checks). 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: clients sent: (reliable) 8288; bytes 21; passed on: no other 8286; nobody else in 2. Ours: clients sent: (reliable) 9953; bytes 21; passed on: no other 9944; nobody else in 9.

**Test or tool:** docs/protocol/protocol-reference.md
