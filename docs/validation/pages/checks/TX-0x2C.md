# TX-0x2C: Chat reaches everybody, the sender included, as on the original.

[All checks](../README.md) > [OpenBC wire inventory](../categories/openbc-wire-inventory.md) > TX-0x2C

> [!WARNING]
> **To renew, not final.** This check is shown another way, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** CHAT_MESSAGE — correlate 0x2C with stock captures and the dispatcher or mission script

**It passes when:** Verify actual direction, framing, routing, values, timing and resulting state. Document absent cases without emitting synthetic events into stock clients

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene threeweapons) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Shown by `packets`: A player's chat goes reliably to everybody including the sender, by both. A stock client on each side gets the same message the same way, so what it does with it is the same stock code. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: clients sent: (reliable) 102; bytes 7 to 162; passed on: all others, sender too (reliable) 90; nobody else in, sender too (reliable) 12. Ours: clients sent: (reliable) 66; bytes 11 to 162; passed on: all others, sender too (reliable) 60; nobody else in, sender too (reliable) 6. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out) Any counts and lossy-link remarks before this sentence are from the proof of 28 December and its builds, not from this one. Renewed 30 December on main 48482009 from three recordings of each server with three original clients (scene threeweapons, p5-48-1..3; ships Vor'cha, Sovereign and Warbird; listing packets-audit-3.txt): a player's chat reaches all three, the sender included, on both (12 a side). Held in our suite by tests/test_relay_shapes.c (reaches all of three players, the sender too). To fly again after a change to how this message is passed on. Renewed 31 December on main 846a6f8e from three recorded threeweapons pairs (pk846-tw-1..3; listing packets-audit-846a6f8-tw.txt), second reading by flight forensics: stands.

A player's chat goes reliably to everybody including the sender, by both. A stock client on each side gets the same message the same way, so what it does with it is the same stock code. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: clients sent: (reliable) 102; bytes 7 to 162; passed on: all others, sender too (reliable) 90; nobody else in, sender too (reliable) 12. Ours: clients sent: (reliable) 66; bytes 11 to 162; passed on: all others, sender too (reliable) 60; nobody else in, sender too (reliable) 6. Any counts and lossy-link remarks before this sentence are from the proof of 28 December and its builds, not from this one. Renewed 30 December on main 48482009 from three recordings of each server with three original clients (scene threeweapons, p5-48-1..3; ships Vor'cha, Sovereign and Warbird; listing packets-audit-3.txt): a player's chat reaches all three, the sender included, on both (12 a side). Held in our suite by tests/test_relay_shapes.c (reaches all of three players, the sender too). To fly again after a change to how this message is passed on.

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
