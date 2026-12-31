# RX-NEW_PLAYER_IN_GAME: A newcomer's word that they are in the game is passed to nobody, as by the original.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-NEW_PLAYER_IN_GAME

> [!WARNING]
> **To renew, not final.** This check is shown another way, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** new player in game — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Shown by `packets`: The client's own message to the host, 2 bytes, reliable, one at each join, passed to nobody, on both. 24 sends on each server, from 12 recordings a side flown on main 846a6f8e (scenes controls, cloakorder, chatfoes and starbasecloak, 3 pairs each, two stock clients; listing packets-audit.txt); the order of the join around it is the same. Re-counted by a second session (flight forensics, 31 December). Until 31 December this row described an 18-byte message the server sends, which is 0x17 and not this one. Held in our suite by tests/test_join_flow.c. Ours sends the approved event 'mission started' (DIFF-17) during a join; the original does not. Shown for a first and a second player only. To fly again after a change to what a joining player sends or is sent.

The client's own message to the host, 2 bytes, reliable, one at each join, passed to nobody, on both. 24 sends on each server, from 12 recordings a side flown on main 846a6f8e (scenes controls, cloakorder, chatfoes and starbasecloak, 3 pairs each, two stock clients; listing packets-audit.txt); the order of the join around it is the same. Re-counted by a second session (flight forensics, 31 December). Until 31 December this row described an 18-byte message the server sends, which is 0x17 and not this one. Held in our suite by tests/test_join_flow.c. Ours sends the approved event 'mission started' (DIFF-17) during a join; the original does not. Shown for a first and a second player only. To fly again after a change to what a joining player sends or is sent.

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
