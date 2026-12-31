# RX-VERIFY_ENTER_SET: Sent by our server at the same moments and in the same form as by the original.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-VERIFY_ENTER_SET

> [!WARNING]
> **To renew, not final.** This check is shown another way, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** verify enter set — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Shown by `packets`: The server's own, reliable, 5 bytes, to the same players at the same points, with no byte that differs. A stock client on each side gets the same message the same way, so what it does with it is the same stock code. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: own, to: everybody, (reliable) 1129; the only one in, (reliable) 305; one of several, (reliable) 2; bytes 5. Ours: own, to: everybody, (reliable) 1120; the only one in, (reliable) 284; one of several, (reliable) 4; bytes 5. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out) Any counts and lossy-link remarks before this sentence are from the proof of 28 December and its builds, not from this one. Renewed 30 December on main 48482009 from 6 recordings of each server flown on that build (scenes controls and cloakorder, 3 pairs each, two stock clients; message_audit.py, listing in packets-audit.txt): this message goes the same way on both. Ours sends the approved event 'mission started' (DIFF-17) before or between these; the original does not. Our suite does not check when it is sent, only that none is sent for an object nobody has (tests/test_opcode_coverage.c); the rest was seen in flights. To fly again after a change to how this message is built or ordered at a join. Shown for a first and a second player only. Renewed 31 December on main 846a6f8e from 12 recordings of each server flown on that build (scenes controls, cloakorder, chatfoes and starbasecloak, 3 pairs each, two stock clients; message_audit.py, listing packets-audit.txt): this message goes the same way on both. Ours sends the approved event 'mission started' (DIFF-17) before or between these; the original does not. To fly again after a change to how this message is built, passed on or ordered.

The server's own, reliable, 5 bytes, to the same players at the same points, with no byte that differs. A stock client on each side gets the same message the same way, so what it does with it is the same stock code. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: own, to: everybody, (reliable) 1129; the only one in, (reliable) 305; one of several, (reliable) 2; bytes 5. Ours: own, to: everybody, (reliable) 1120; the only one in, (reliable) 284; one of several, (reliable) 4; bytes 5. Any counts and lossy-link remarks before this sentence are from the proof of 28 December and its builds, not from this one. Renewed 30 December on main 48482009 from 6 recordings of each server flown on that build (scenes controls and cloakorder, 3 pairs each, two stock clients; message_audit.py, listing in packets-audit.txt): this message goes the same way on both. Ours sends the approved event 'mission started' (DIFF-17) before or between these; the original does not. Our suite does not check when it is sent, only that none is sent for an object nobody has (tests/test_opcode_coverage.c); the rest was seen in flights. To fly again after a change to how this message is built or ordered at a join. Shown for a first and a second player only. Renewed 31 December on main 846a6f8e from 12 recordings of each server flown on that build (scenes controls, cloakorder, chatfoes and starbasecloak, 3 pairs each, two stock clients; message_audit.py, listing packets-audit.txt): this message goes the same way on both. Ours sends the approved event 'mission started' (DIFF-17) before or between these; the original does not. To fly again after a change to how this message is built, passed on or ordered.

**Test or tool:** docs/protocol/protocol-reference.md

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-pk846-1-controls"></a>pk846-1-controls<br><a id="run-pk846-2-controls"></a>pk846-2-controls<br><a id="run-pk846-3-controls"></a>pk846-3-controls | 2026-12-31 | packets | controls 2 d438f5d5 | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Proven | sent or passed on the same way by both (tools/message_audit.py) |
| <a id="run-jw-48-1"></a>jw-48-1<br><a id="run-jw-48-2"></a>jw-48-2<br><a id="run-jw-48-3"></a>jw-48-3 | 2026-12-30 | packets | controls 2 d438f5d5 | original 1.1 dedicated server 81d884e1922c | 48482009 | Proven | sent or passed on the same way by both (tools/message_audit.py) |

## What changed since

- e23d8b2 Relay: a shot must name a weapon of the sender's ship
- 04a8af8 Relay: a state message must name a system of a ship
- e0e4c86 Who did damage and then left is still credited when the ship dies
- 9d1766b A newcomer is not started in a seat whose wreck still burns
