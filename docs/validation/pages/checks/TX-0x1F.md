# TX-0x1F: Both servers tell everybody when a ship comes out of warp, with the same bytes, and the screens then agree.

[All checks](../README.md) > [OpenBC wire inventory](../categories/openbc-wire-inventory.md) > TX-0x1F

> [!WARNING]
> **To renew, not final.** This check is shown another way, but we can't confirm it on the current build.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** EnterSet — correlate 0x1F with stock captures and the dispatcher or mission script

**It passes when:** Verify actual direction, framing, routing, values, timing and resulting state. Document absent cases without emitting synthetic events into stock clients

## Proof

Shown by `packets`: Both servers tell everybody when a ship comes out of warp, with the same bytes, and the screens then agree. 31 December, build 124a3331 against the original 81d884e1922c, farm machine-c with --tap and the current pilot (not the reference one: the reference pilot cannot open the warp menu): scene places2 1, three pairs, out-warp2, message listing message-audit-20261231-warp.txt. Alpha warps Albirea 3 to Albirea 2, Beta follows, then both back. 24 messages of 18 bytes (each of 12 arrivals to both players), byte for byte alike on all six flights. After the follower's arrival the two screens have both ships within 0.05 units of each other on ours and 0.52 on the original (12 readings each). Second read by evidence engineering from the recordings.

31 December, build 124a3331 against the original 81d884e1922c, farm machine-c with --tap and the current pilot (not the reference one: the reference pilot cannot open the warp menu): scene places2 1, three pairs, out-warp2, message listing message-audit-20261231-warp.txt. Alpha warps Albirea 3 to Albirea 2, Beta follows, then both back. 24 messages of 18 bytes (each of 12 arrivals to both players), byte for byte alike on all six flights. After the follower's arrival the two screens have both ships within 0.05 units of each other on ours and 0.52 on the original (12 readings each). Earlier: In none of the recordings of either server. Missing: a scene with warp. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Second read by evidence engineering from the recordings.

**Test or tool:** docs/protocol/protocol-reference.md
