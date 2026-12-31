# RX-NEW_PLAYER_IN_GAME: Sent by our server at the same moments and in the same form as by the original.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-NEW_PLAYER_IN_GAME

> [!WARNING]
> **To renew, not final.** This check is shown another way, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** new player in game — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Shown by `packets`: Sent by the server reliably at the same points of a join, 18 bytes, by both. Bytes 13 to 16 (the event's destination) differ and the receiving client overwrites them (MultiplayerGame.cpp, ReceiveNewPlayerInGame). A stock client on each side gets the same message the same way, so what it does with it is the same stock code. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: own, to: everybody, (reliable) 355; the only one in, (reliable) 277; one of several, (reliable) 20; all but one, (reliable) 4; bytes 18. Ours: own, to: everybody, (reliable) 303; the only one in, (reliable) 267; 2, some not in, (reliable) 6; somebody not yet in, (reliable) 4; one of several, (reliable) 2; bytes 18. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out) Any counts and lossy-link remarks before this sentence are from the proof of 28 December and its builds, not from this one. Renewed 30 December on main 48482009 from 6 recordings of each server flown on that build (scenes controls and cloakorder, 3 pairs each, two stock clients; message_audit.py, listing in packets-audit.txt): this message goes the same way on both. Ours sends the approved event 'mission started' (DIFF-17) before or between these; the original does not. Held in our suite by tests/test_join_flow.c. To fly again after a change to how this message is built or ordered at a join. Shown for a first and a second player only. Renewed 31 December on main 846a6f8e from 12 recordings of each server flown on that build (scenes controls, cloakorder, chatfoes and starbasecloak, 3 pairs each, two stock clients; message_audit.py, listing packets-audit.txt): this message goes the same way on both. Ours sends the approved event 'mission started' (DIFF-17) before or between these; the original does not. To fly again after a change to how this message is built, passed on or ordered.

Sent by the server reliably at the same points of a join, 18 bytes, by both. Bytes 13 to 16 (the event's destination) differ and the receiving client overwrites them (MultiplayerGame.cpp, ReceiveNewPlayerInGame). A stock client on each side gets the same message the same way, so what it does with it is the same stock code. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: own, to: everybody, (reliable) 355; the only one in, (reliable) 277; one of several, (reliable) 20; all but one, (reliable) 4; bytes 18. Ours: own, to: everybody, (reliable) 303; the only one in, (reliable) 267; 2, some not in, (reliable) 6; somebody not yet in, (reliable) 4; one of several, (reliable) 2; bytes 18. Any counts and lossy-link remarks before this sentence are from the proof of 28 December and its builds, not from this one. Renewed 30 December on main 48482009 from 6 recordings of each server flown on that build (scenes controls and cloakorder, 3 pairs each, two stock clients; message_audit.py, listing in packets-audit.txt): this message goes the same way on both. Ours sends the approved event 'mission started' (DIFF-17) before or between these; the original does not. Held in our suite by tests/test_join_flow.c. To fly again after a change to how this message is built or ordered at a join. Shown for a first and a second player only. Renewed 31 December on main 846a6f8e from 12 recordings of each server flown on that build (scenes controls, cloakorder, chatfoes and starbasecloak, 3 pairs each, two stock clients; message_audit.py, listing packets-audit.txt): this message goes the same way on both. Ours sends the approved event 'mission started' (DIFF-17) before or between these; the original does not. To fly again after a change to how this message is built, passed on or ordered.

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
