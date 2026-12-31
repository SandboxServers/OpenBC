# TX-0x2D: Team chat reaches the team, the sender included, as on the original.

[All checks](../README.md) > [OpenBC wire inventory](../categories/openbc-wire-inventory.md) > TX-0x2D

> [!WARNING]
> **To renew, not final.** This check is shown another way, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** TEAM_CHAT_MESSAGE — correlate 0x2D with stock captures and the dispatcher or mission script

**It passes when:** Verify actual direction, framing, routing, values, timing and resulting state. Document absent cases without emitting synthetic events into stock clients

## Proof

Shown by `packets`: A team's chat goes reliably to the team including the sender, by both (also alone in a team). A stock client on each side gets the same message the same way, so what it does with it is the same stock code. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: clients sent: (reliable) 34; bytes 15 to 27; passed on: no other, sender too (reliable) 17; all others, sender too (reliable) 15; all others (reliable) 2. Ours: clients sent: (reliable) 33; bytes 15 to 27; passed on: no other, sender too (reliable) 18; all others, sender too (reliable) 15. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out) Any counts before this sentence are from the proof of 28 December and its builds, not from this one. Renewed 30 December on main 48482009: three recordings of each server with the two players in different teams (scene chatfoes, pk-4848200-1..3): each team chat came back to its sender alone, on both. With both in one team (scene controls, jw-4848200-1..3) it reached both, on both. Held in our suite by tests/test_relay_shapes.c (with teams, reaches the sender and the team mate, not the other side). To fly again after a change to how this message is passed on. Renewed 31 December on main 846a6f8e from 12 recordings of each server flown on that build (scenes controls, cloakorder, chatfoes and starbasecloak, 3 pairs each, two stock clients; message_audit.py, listing packets-audit.txt): with the two players in different teams (chatfoes) a team chat came back to its sender alone, and with both in one team (controls) it reached both, on both. To fly again after a change to how this message is built, passed on or ordered.

A team's chat goes reliably to the team including the sender, by both (also alone in a team). A stock client on each side gets the same message the same way, so what it does with it is the same stock code. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: clients sent: (reliable) 34; bytes 15 to 27; passed on: no other, sender too (reliable) 17; all others, sender too (reliable) 15; all others (reliable) 2. Ours: clients sent: (reliable) 33; bytes 15 to 27; passed on: no other, sender too (reliable) 18; all others, sender too (reliable) 15. Any counts before this sentence are from the proof of 28 December and its builds, not from this one. Renewed 30 December on main 48482009: three recordings of each server with the two players in different teams (scene chatfoes, pk-4848200-1..3): each team chat came back to its sender alone, on both. With both in one team (scene controls, jw-4848200-1..3) it reached both, on both. Held in our suite by tests/test_relay_shapes.c (with teams, reaches the sender and the team mate, not the other side). To fly again after a change to how this message is passed on. Renewed 31 December on main 846a6f8e from 12 recordings of each server flown on that build (scenes controls, cloakorder, chatfoes and starbasecloak, 3 pairs each, two stock clients; message_audit.py, listing packets-audit.txt): with the two players in different teams (chatfoes) a team chat came back to its sender alone, and with both in one team (controls) it reached both, on both. To fly again after a change to how this message is built, passed on or ordered.

**Test or tool:** docs/protocol/protocol-reference.md

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-pk846-1-chatfoes"></a>pk846-1-chatfoes<br><a id="run-pk846-2-chatfoes"></a>pk846-2-chatfoes<br><a id="run-pk846-3-chatfoes"></a>pk846-3-chatfoes | 2026-12-31 | packets | chatfoes 1 99231cb4 | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Proven | sent or passed on the same way by both (tools/message_audit.py) |
| <a id="run-pk-48-1"></a>pk-48-1<br><a id="run-pk-48-2"></a>pk-48-2<br><a id="run-pk-48-3"></a>pk-48-3 | 2026-12-30 | packets | chatfoes 1 99231cb4 | original 1.1 dedicated server 81d884e1922c | 48482009 | Proven | sent or passed on the same way by both (tools/message_audit.py) |
| <a id="run-jw-48-1"></a>jw-48-1<br><a id="run-jw-48-2"></a>jw-48-2<br><a id="run-jw-48-3"></a>jw-48-3 | 2026-12-30 | packets | controls 2 d438f5d5 | original 1.1 dedicated server 81d884e1922c | 48482009 | Proven | sent or passed on the same way by both (tools/message_audit.py) |

## What changed since

- e23d8b2 Relay: a shot must name a weapon of the sender's ship
- 04a8af8 Relay: a state message must name a system of a ship
- e0e4c86 Who did damage and then left is still credited when the ship dies
- 9d1766b A newcomer is not started in a seat whose wreck still burns
