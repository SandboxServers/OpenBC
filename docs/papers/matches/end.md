# When a match ends

A round ends on the clock, on a limit, on the starbase's loss or, if the host asks for it, on too much friendly fire.

In short for players: after the end you see the results, and the next round starts by itself after a while.

**Scope:** main branch, stock data, read at commit `b1a00877`. Numbers and order checked against ed287389; what has
changed since was read at `7fba138b`. Only the server ends a round.

## Conditions

| Cause | Threshold | End reason sent |
|---|---|---|
| Time | `time_limit` minutes; none by default | 1, time up |
| Score limit, Mission1 to 3 | a player or team reaches `frag_limit` × 10,000 points | 3, score limit |
| Kill limit, Mission1 to 3 | the same in kills, with `--kill-limit` | 3, also "score limit" |
| Kill limit, Mission5 | defenders' kills reach the limit | 2, frag limit |
| Starbase lost | it has burned out | 4, starbase destroyed |
| Friendly fire, `strict` only | the total reaches the tolerance | 0, over |
| The owner's `end` or `restart` [command](../../reference/console-commands.md) | any time | 0, over |

The numbers are in [`game_builders.h`](../../../include/openbc/game_builders.h). Reaching a limit exactly ends the
round in the code (at or above). Landing exactly on it has not been compared
([END-07](../../validation/pages/checks/END-07.md)).

Example (derived): with `--frag-limit 2`, a player at 19,999 points does not end the round. 20,000 does.

## Order

1. Limits are checked after each ship loss. The clock is checked every server tick (33 ms). While only computer
   captains are in, no limit ends the round, unless their rounds run on by themselves (a list of maps or every map at
   once, with `restart_after` above 0).
2. The server sends the end message once, stops letting newcomers into the round and logs the reason. A player whose
   ship is warping is sent it later, when the warp is over.
3. Later causes can make it send the end message again. The round stays over.
4. Ships destroyed after the end still score, except after the starbase's loss, and except what involves a player who
   has not been sent the end yet.
5. The server waits `restart_after` seconds (default 30, 0 turns it off), then starts the next round, not while anyone
   is [warping](../../reference/server-toml.md). The player who has been there longest can also send a restart.

While the starbase burns, the clock cannot end the round and no other loss is scored.

## Ties and simultaneous events

The server picks no winner. The end message carries a reason only. A time tie compared alike on both servers, with no
winner shown ([END-08](../../validation/pages/checks/END-08.md)). Two ships destroying each other are handled one after
the other. The second still counts when the first has reached the limit (step 4;
[`process_ship_kill`](../../../src/server/server_dispatch.c)). That both happen at once has never been produced in a
flight on the original.

## Empty server and restart

If everyone leaves after a round has ended, the server resets at once. If everyone leaves during a timed round, the
clock is held at its full length (with computer captains on and one map, what is left stays; with captains and a list of
maps, or every map at once, rounds end and begin with nobody there, as long as `restart_after` is above 0)
([`bc_keep_empty_server_open`](../../../src/server/server_dispatch.c)). The original stays locked until restarted, so
this is a deliberate difference ([END-09](../../validation/pages/checks/END-09.md),
[END-17](../../validation/pages/checks/END-17.md)). Ours also starts the first round's clock when the first player
joins, not at server start ([END-15](../../validation/pages/checks/END-15.md)).

A new round clears scores, kills, deaths, damage records, teams and torpedoes.

## Why

The end reasons are a **compatibility need**. The automatic restart and the open empty server are **decisions**:
original clients have no button for the next round, and a dedicated server should not need a restart to fill seats.

## Evidence and limits

- Limits: [END-07](../../validation/pages/checks/END-07.md). Results screen:
  [END-10](../../validation/pages/checks/END-10.md). Restart: [END-11](../../validation/pages/checks/END-11.md), with
  held beams and torpedoes in flight untried.
- That rounds restart alone has not been shown in the lab, whose scenes order each restart
  ([END-14](../../validation/pages/checks/END-14.md)).
- Tests: [`test_late_join.c`](../../../tests/test_late_join.c),
  [`test_restart_authorization.c`](../../../tests/test_restart_authorization.c).

**Next experiment:** a one-minute round with stock games left alone until the second round has begun, on both servers.

## Maintenance

Affects [game modes and scoring](../../reference/game-modes-and-scoring.md). Reopen on changes to limit checks, restart
handling or the clock.
