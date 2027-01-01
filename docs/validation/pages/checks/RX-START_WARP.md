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

31 December, build 124a3331 against the original 81d884e1922c, farm machine-c with --tap and the current pilot (not the reference one: the reference pilot cannot open the warp menu): scene places2 1, three pairs, out-warp2, message listing message-audit-20261231-warp.txt. Alpha warps Albirea 3 to Albirea 2, Beta follows, then both back. 12 warps sent and 12 passed on to all others on each server, 58 bytes, nothing else before them. Earlier: In none of the recordings of either server. Missing: a scene with warp; the stock multiplayer missions give the warp button no destination. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). While the other player is still in the old system, their screen holds the warped ship 500 to 700 from where the warper's own screen has it on ours and 1,000 to 1,200 on the original (DIFF-31, on purpose). Second read by evidence engineering from the recordings.

**Test or tool:** docs/protocol/protocol-reference.md
