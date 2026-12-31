# RX-STOP_FIRING: Passed on to the other players exactly as by the original.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-STOP_FIRING

> [!WARNING]
> **To renew, not final.** This check is shown another way, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** stop firing — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Shown by `packets`: Passed on byte for byte to everybody else in the game, reliably, never back to the sender, and in the sender's order, by both. The few not delivered are as frequent on both, or ours came from lossy-link and late-join runs (without those: 9 of 89074 0x07, no 0x19 or 0x1A). A stock client on each side gets the same message the same way, so what it does with it is the same stock code. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: clients sent: (reliable) 727; bytes 17; passed on: all others (reliable) 716; all others, sender too (reliable) 7; no other 2; some of the others (reliable) 1; nobody else in 1; own, to: everybody, (reliable) 21; all but one, (reliable) 4; one of several, (reliable) 2; bytes 17. Ours: clients sent: (reliable) 324; bytes 17; passed on: all others (reliable) 316; all others, sender too (reliable) 3; some of the others (reliable) 3; some of the others, sender too (reliable) 1; no other 1; own, to: everybody, (reliable) 22; one of several, (reliable) 1; bytes 17. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out) Renewed 30 December on main 48482009 from 6 recordings of each server flown on that build (scenes controls and cloakorder, 3 pairs each, two stock clients; message_audit.py, listing in packets-audit.txt): this message goes the same way on both. Held in our suite by tests/test_relay_shapes.c. To fly again after a change to how this message is passed on.

Passed on byte for byte to everybody else in the game, reliably, never back to the sender, and in the sender's order, by both. The few not delivered are as frequent on both, or ours came from lossy-link and late-join runs (without those: 9 of 89074 0x07, no 0x19 or 0x1A). A stock client on each side gets the same message the same way, so what it does with it is the same stock code. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: clients sent: (reliable) 727; bytes 17; passed on: all others (reliable) 716; all others, sender too (reliable) 7; no other 2; some of the others (reliable) 1; nobody else in 1; own, to: everybody, (reliable) 21; all but one, (reliable) 4; one of several, (reliable) 2; bytes 17. Ours: clients sent: (reliable) 324; bytes 17; passed on: all others (reliable) 316; all others, sender too (reliable) 3; some of the others (reliable) 3; some of the others, sender too (reliable) 1; no other 1; own, to: everybody, (reliable) 22; one of several, (reliable) 1; bytes 17. Renewed 30 December on main 48482009 from 6 recordings of each server flown on that build (scenes controls and cloakorder, 3 pairs each, two stock clients; message_audit.py, listing in packets-audit.txt): this message goes the same way on both. Held in our suite by tests/test_relay_shapes.c. To fly again after a change to how this message is passed on.

**Test or tool:** docs/protocol/protocol-reference.md

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-jw-48-1"></a>jw-48-1<br><a id="run-jw-48-2"></a>jw-48-2<br><a id="run-jw-48-3"></a>jw-48-3 | 2026-12-30 | packets | controls 2 d438f5d5 | original 1.1 dedicated server 81d884e1922c | 48482009 | Proven | sent or passed on the same way by both (tools/message_audit.py) |

## What changed since

- e23d8b2 Relay: a shot must name a weapon of the sender's ship
- 04a8af8 Relay: a state message must name a system of a ship
- e0e4c86 Who did damage and then left is still credited when the ship dies
- 9d1766b A newcomer is not started in a seat whose wreck still burns
