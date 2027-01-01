# Joining an active battle

A newcomer is checked first, then told about the fight as it stands, and only after that may bring a ship into it.

For a player: you connect, your game files are compared, you get the mission and the ships already there, and then
you choose your own ship. A refusal can come at several of these points.

Read at commit `b1a00877`; what has changed since was read at `9abd876d`. The code and tests named here were read, not run, for this page.
Numbers and order checked against ed287389.

## Scope

This follows one stock game joining openbc-server, from its first packet until the other players see its ship. It
doesn't cover how the original server does each step inside, or the lobby's server list.

The plainer account is [a player joins](../how-it-works/a-player-joins.md).

## Stages

The server keeps one stage per seat ([peer.h](../../include/openbc/peer.h), `peer_state_t`):

| Stage | Meaning |
|---|---|
| Connecting | Seat taken, nothing checked |
| Waiting | A round is ending or starting, so the file check has not begun |
| Checking files | The rounds of the file check, then a final one |
| Refused | Told why, and expected to leave |
| Lobby | Files accepted; mission settings sent |
| In game | The game said it is ready. It may still have no ship |

"In game" does not mean "has a ship". That is a separate flag.

## The path

| Step | Game sends | Server does | Code |
|---|---|---|---|
| 1 | Connect | Ban list and password first. No seat is taken for these refusals | [server_dispatch.c](../../src/server/server_dispatch.c), `may_join`; [server_door.c](../../src/server/server_door.c) |
| 2 | | Ignores a very quick reconnect, or a fifth unfinished join, from one address; then gives a seat and a player number, or refuses a full server (first asking the name of who may be a silent player coming back) | [bc_handle_connect](../../src/server/server_handshake.c), [bc_peers_add_player](../../src/server/network/peer.c) |
| 3 | Its name | Numbers a name already in use, and introduces players to each other | [bc_learn_identity](../../src/server/server_handshake.c) |
| 4 | File check answers | Four rounds and a final one against the manifest, within time limits; a server may first offer its own file | [bc_handle_checksum_response](../../src/server/server_handshake.c) |
| 5 | | Sends mission settings and game start. If the seat's last ship is still burning, this waits | [server_handshake.c](../../src/server/server_handshake.c), `send_settings_and_gameinit` |
| 6 | Ready (`0x2A`) | Sends the mission, scores, every ship as it is now, torpedoes in flight, holes in hulls, and announces the newcomer | [server_dispatch.c](../../src/server/server_dispatch.c), `BC_OP_NEW_PLAYER_IN_GAME`; [bc_send_late_join_state](../../src/server/server_handshake.c) |
| 7 | Its ship | Checks it, then stores it and passes it on | [server_dispatch.c](../../src/server/server_dispatch.c), `BC_OP_OBJ_CREATE_TEAM` |
| 8 | Its position, again and again | Follows the ship and sends others updates built from its own copy | [server_updates.c](../../src/server/server_updates.c) |

A second ready message is answered with the mission again. The state of the fight is sent again only if enough time
has passed.

### What a newcomer is not given

The server sends a snapshot, not a replay. Torpedoes and pulse bolts in flight are sent as objects. Held phaser beams
and tractor beams are not sent by the late-join code. [SPAWN-04](../validation/pages/checks/SPAWN-04.md) lists held
beams, tractor beams and pulse shots as still to be tried. A ship in warp is told when it arrives. A ship is sent with its present position, facing, speed
and health, patched into the message its owner first sent.

## Refusal after the game has already built its ship

The stock game builds its own ship before the server has judged it. The server drops a ship message that:

- puts the ship at a position that is not a number, or absurdly far out,
- uses the number of a ship the server owns,
- repeats a ship the player already has,
- names a ship type the server's data lacks, or one that no player may fly,
- describes systems that the type does not have,
- names another player as the owner.

The server writes a warning to its log (once for a repeat) and passes the message to nobody. It does not tell the
player. So, from the code, that player would see a ship that nobody else sees, and their position reports are not
used, because the server holds no ship for them. What a stock game shows in this state has not been observed.

Separately, a ship whose figures were changed after the file check is thrown out
([JOIN-14](../validation/pages/checks/JOIN-14.md)).

## World convergence

The newcomer's screen becomes right in two ways: the snapshot at step 6, and later state updates. Updates are sent
without retransmission, repeated at least about once a second, and less often for distant ships
([viewer_update.c](../../src/shared/game/viewer_update.c), [server_updates.c](../../src/server/server_updates.c)).
So one lost update is corrected by a later one. A player gets updates only once they have a ship.

## Evidence

| Test | Expects |
|---|---|
| [test_stock_checksums.c](../../tests/test_stock_checksums.c) `server_admits_a_stock_client` | Recorded answers of a stock game are accepted |
| [test_join_flow.c](../../tests/test_join_flow.c) `players_are_introduced_before_they_are_named` | Order of introductions |
| `test_join_flow.c` `existing_ships_come_after_the_mission` | Order of step 6 |
| [test_late_join.c](../../tests/test_late_join.c) `a_ship_is_made_only_in_its_senders_name`, `a_client_creates_nothing_but_its_ship` | Refusals at step 7 |
| `test_late_join.c` `a_newcomer_waits_for_the_seats_wreck` | The wait at step 5 |
| [test_server_door.c](../../tests/test_server_door.c) `between_rounds_a_player_waits`, `wrong_password_is_told_nothing_but_to_go` | Step 1 and waiting |

Comparison with the original:

| Check | Status | About |
|---|---|---|
| [JOIN-05](../validation/pages/checks/JOIN-05.md), [JOIN-18](../validation/pages/checks/JOIN-18.md) | Matched | Data sent on joining; file check |
| [JOIN-07](../validation/pages/checks/JOIN-07.md), [JOIN-17](../validation/pages/checks/JOIN-17.md) | Matched | Settings; names and numbers |
| [JOIN-10](../validation/pages/checks/JOIN-10.md), [JOIN-11](../validation/pages/checks/JOIN-11.md) | Matched | Waiting before choosing a ship; leaving |
| [JOIN-06](../validation/pages/checks/JOIN-06.md), [JOIN-20](../validation/pages/checks/JOIN-20.md) | Deviation | Missing or changed scripts are refused |
| [JOIN-09](../validation/pages/checks/JOIN-09.md) | Deviation | Joining after a restart |
| [JOIN-08](../validation/pages/checks/JOIN-08.md) | Different | A second ready message |
| [SPAWN-01](../validation/pages/checks/SPAWN-01.md), [SPAWN-02](../validation/pages/checks/SPAWN-02.md) | Open | Spawning |
| [SPAWN-03](../validation/pages/checks/SPAWN-03.md), [SPAWN-04](../validation/pages/checks/SPAWN-04.md), [SPAWN-05](../validation/pages/checks/SPAWN-05.md) | In progress | Scores, torpedoes, holes for a late joiner |

A matched check covers what its page says was tried, not every join.

## Why

| Choice | Kind |
|---|---|
| Missing scripts refused | Decision, to stop cheating ([deliberate differences](../validation/deliberate-differences.md)) |
| Snapshot after ready | Compatibility |
| Seat rests after use; wreck cleared before the next ship | Decision, so that the newcomer is not hidden ([SPAWN-08](../validation/pages/checks/SPAWN-08.md)) |
| Silent drop of a refused ship | Unknown whether intended. Inference: it follows the other message refusals |

## Next experiment

Make a stock game send a ship the server's data lacks (a mod ship against the standard data is one way), with a
second player watching. Record what each screen shows, and what happens when the first player chooses again.

## Keeping this right

Reopened by changes to the handshake, the refusals at step 7, or the late-join sender. Related:
[identity](identity.md), [tick order](tick-order.md), [why was I refused](../play/why-was-i-refused.md).
