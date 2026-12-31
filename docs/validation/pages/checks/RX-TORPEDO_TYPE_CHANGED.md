# RX-TORPEDO_TYPE_CHANGED: Passed on to the other player exactly as by the original. What a third player receives from the original is not compared.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-TORPEDO_TYPE_CHANGED

> [!WARNING]
> **To renew, not final.** This check is shown another way, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** torpedo type changed — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Shown by `packets`: A client's 2 per run, 18 bytes, the same bytes on both servers, passed on unchanged and reliably to the other player and not back to the sender. A stock client on each side gets the same message the same way, so what it does with it is the same stock code. Scene controls, 3 tapped runs on each server, build 92db09c (tap, flown by ship sweeps, compared 2026-12-28). Any counts and lossy-link remarks before this sentence are from the proof of 28 December and its builds, not from this one. Renewed 30 December on main 48482009 from 6 recordings of each server flown on that build (scenes controls and cloakorder, 3 pairs each, two stock clients; message_audit.py, listing in packets-audit.txt): this message goes the same way on both. Held in our suite by tests/test_relay_shapes.c (reaches two other players, reliably, in the order sent, never the sender). To fly again after a change to how this message is passed on. Renewed 31 December on main 846a6f8e from 12 recordings of each server flown on that build (scenes controls, cloakorder, chatfoes and starbasecloak, 3 pairs each, two stock clients; message_audit.py, listing packets-audit.txt): a client's order reaches the other player, reliably, never its sender, on both, as often on both (two players: what a third receives is not shown here). To fly again after a change to how this message is built, passed on or ordered.

A client's 2 per run, 18 bytes, the same bytes on both servers, passed on unchanged and reliably to the other player and not back to the sender. A stock client on each side gets the same message the same way, so what it does with it is the same stock code. Scene controls, 3 tapped runs on each server, build 92db09c (tap, flown by ship sweeps, compared 2026-12-28). Any counts and lossy-link remarks before this sentence are from the proof of 28 December and its builds, not from this one. Renewed 30 December on main 48482009 from 6 recordings of each server flown on that build (scenes controls and cloakorder, 3 pairs each, two stock clients; message_audit.py, listing in packets-audit.txt): this message goes the same way on both. Held in our suite by tests/test_relay_shapes.c (reaches two other players, reliably, in the order sent, never the sender). To fly again after a change to how this message is passed on. Renewed 31 December on main 846a6f8e from 12 recordings of each server flown on that build (scenes controls, cloakorder, chatfoes and starbasecloak, 3 pairs each, two stock clients; message_audit.py, listing packets-audit.txt): a client's order reaches the other player, reliably, never its sender, on both, as often on both (two players: what a third receives is not shown here). To fly again after a change to how this message is built, passed on or ordered.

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
