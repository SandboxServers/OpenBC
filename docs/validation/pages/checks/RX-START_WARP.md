# RX-START_WARP: Both servers pass a player's warp to the other player, and take it: the ship arrives in the other place.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-START_WARP

> [!WARNING]
> **To renew, not final.** This check is shown another way, but we can't confirm it on the current build.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** start warp — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Shown by `packets`: Both servers pass a player's warp to the other player, and take it: the ship arrives in the other place. 31 December, build 124a3331 against the original 81d884e1922c, farm machine-c with --tap and the current pilot (not the reference one: the reference pilot cannot open the warp menu): scene places2 1, three pairs, out-warp2, message listing message-audit-20261231-warp.txt. Alpha warps Albirea 3 to Albirea 2, Beta follows, then both back. 12 warps sent and 12 passed on to all others on each server, 58 bytes, nothing else before them. While the other player is still in the old system, their screen holds the warped ship 500 to 700 from where the warper's own screen has it on ours and 1,000 to 1,200 on the original (DIFF-31, on purpose). Second read by evidence engineering from the recordings.

31 December, build 124a3331 against the original 81d884e1922c, farm machine-c with --tap and the current pilot (not the reference one: the reference pilot cannot open the warp menu): scene places2 1, three pairs, out-warp2, message listing message-audit-20261231-warp.txt. Alpha warps Albirea 3 to Albirea 2, Beta follows, then both back. 12 warps sent and 12 passed on to all others on each server, 58 bytes, nothing else before them. Earlier: In none of the recordings of either server. Missing: a scene with warp; the stock multiplayer missions give the warp button no destination. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). While the other player is still in the old system, their screen holds the warped ship 500 to 700 from where the warper's own screen has it on ours and 1,000 to 1,200 on the original (DIFF-31, on purpose). Second read by evidence engineering from the recordings. 1 January, build d93e8ea4 (the warp beam guard, DIFF-47). Read, not flown for this: by the code (git diff c24bc48a d93e8ea4) ordinary firing and warps are passed on as before; only a fire order from or at a warping ship is withheld, and at a warp's start a stop is sent. Seen in captures already flown for other work (warpshot3 and warpshot4, original and d93e8ea4, five fire-at-a-warping-ship scenes and a control): the fire orders of the five warp scenes the original passed on 4,350 of 4,350, d93e8ea4 3,614 of 3,892; all 278 withheld came after a warp had begun, and it sent stops of its own. The control without a warp: every order on both.

**Test or tool:** docs/protocol/protocol-reference.md
