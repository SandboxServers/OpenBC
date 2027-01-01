# RX-STOP_FIRING: Passed on to the other players exactly as by the original.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-STOP_FIRING

> [!WARNING]
> **To renew, not final.** This check is shown another way, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** stop firing — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene threeweapons) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Shown by `packets`: Passed on byte for byte to everybody else in the game, reliably, never back to the sender, and in the sender's order, by both. The few not delivered are as frequent on both, or ours came from lossy-link and late-join runs (without those: 9 of 89074 0x07, no 0x19 or 0x1A). A stock client on each side gets the same message the same way, so what it does with it is the same stock code. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: clients sent: (reliable) 727; bytes 17; passed on: all others (reliable) 716; all others, sender too (reliable) 7; no other 2; some of the others (reliable) 1; nobody else in 1; own, to: everybody, (reliable) 21; all but one, (reliable) 4; one of several, (reliable) 2; bytes 17. Ours: clients sent: (reliable) 324; bytes 17; passed on: all others (reliable) 316; all others, sender too (reliable) 3; some of the others (reliable) 3; some of the others, sender too (reliable) 1; no other 1; own, to: everybody, (reliable) 22; one of several, (reliable) 1; bytes 17. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out) Any counts and lossy-link remarks before this sentence are from the proof of 28 December and its builds, not from this one. Renewed 30 December on main 48482009 from three recordings of each server with three original clients (scene threeweapons, p5-48-1..3; ships Vor'cha, Sovereign and Warbird; listing packets-audit-3.txt): a client's message reaches both other players, reliably, never its sender, in the sender's order, on both, all of them (27 a side, 17 bytes). Held in our suite by tests/test_relay_shapes.c (reaches two other players, reliably, in the order sent, never the sender). To fly again after a change to how this message is passed on. Renewed 31 December on main 846a6f8e from three recorded threeweapons pairs (pk846-tw-1..3; listing packets-audit-846a6f8-tw.txt), second reading by flight forensics: stands.

Passed on byte for byte to everybody else in the game, reliably, never back to the sender, and in the sender's order, by both. The few not delivered are as frequent on both, or ours came from lossy-link and late-join runs (without those: 9 of 89074 0x07, no 0x19 or 0x1A). A stock client on each side gets the same message the same way, so what it does with it is the same stock code. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: clients sent: (reliable) 727; bytes 17; passed on: all others (reliable) 716; all others, sender too (reliable) 7; no other 2; some of the others (reliable) 1; nobody else in 1; own, to: everybody, (reliable) 21; all but one, (reliable) 4; one of several, (reliable) 2; bytes 17. Ours: clients sent: (reliable) 324; bytes 17; passed on: all others (reliable) 316; all others, sender too (reliable) 3; some of the others (reliable) 3; some of the others, sender too (reliable) 1; no other 1; own, to: everybody, (reliable) 22; one of several, (reliable) 1; bytes 17. Any counts and lossy-link remarks before this sentence are from the proof of 28 December and its builds, not from this one. Renewed 30 December on main 48482009 from three recordings of each server with three original clients (scene threeweapons, p5-48-1..3; ships Vor'cha, Sovereign and Warbird; listing packets-audit-3.txt): a client's message reaches both other players, reliably, never its sender, in the sender's order, on both, all of them (27 a side, 17 bytes). Held in our suite by tests/test_relay_shapes.c (reaches two other players, reliably, in the order sent, never the sender). To fly again after a change to how this message is passed on. 1 January, build d93e8ea4 (the warp beam guard, DIFF-47). Read, not flown for this: by the code (git diff c24bc48a d93e8ea4) ordinary firing and warps are passed on as before; only a fire order from or at a warping ship is withheld, and at a warp's start a stop is sent. Seen in captures already flown for other work (warpshot3 and warpshot4, original and d93e8ea4, five fire-at-a-warping-ship scenes and a control): the fire orders of the five warp scenes the original passed on 4,350 of 4,350, d93e8ea4 3,614 of 3,892; all 278 withheld came after a warp had begun, and it sent stops of its own. The control without a warp: every order on both.

**Test or tool:** docs/protocol/protocol-reference.md

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-pk846-tw-1"></a>pk846-tw-1<br><a id="run-pk846-tw-2"></a>pk846-tw-2<br><a id="run-pk846-tw-3"></a>pk846-tw-3 | 2026-12-31 | packets | threeweapons 2 031ffe7d | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Proven | sent or passed on the same way by both (tools/message_audit.py) |
| <a id="run-p5-48-1"></a>p5-48-1<br><a id="run-p5-48-2"></a>p5-48-2<br><a id="run-p5-48-3"></a>p5-48-3 | 2026-12-30 | packets | threeweapons 2 031ffe7d | original 1.1 dedicated server 81d884e1922c | 48482009 | Proven | sent or passed on the same way by both (tools/message_audit.py) |

## What changed since

- e23d8b2 Relay: a shot must name a weapon of the sender's ship
- 04a8af8 Relay: a state message must name a system of a ship
- e0e4c86 Who did damage and then left is still credited when the ship dies
- 9d1766b A newcomer is not started in a seat whose wreck still burns
