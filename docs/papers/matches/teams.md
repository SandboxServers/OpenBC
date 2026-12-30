# Teams and friendly fire

In team modes you choose a side, you can always hurt a teammate, and doing so costs you and your team points.

**Scope:** main branch, stock data, Mission2, Mission3 and Mission5, read at commit `b1a00877`. Numbers and order checked against ed287389.

## State and control

| State | Values | Written when | Reset |
|---|---|---|---|
| Player's team | 0, 1 or none | the player's team message arrives | to none at each new round |
| Team score and kills | numbers per team | at each ship loss | each new round |
| Friendly-fire total | damage units, all players | at each hit on a teammate | each new round |

The player's game requests a team. The server accepts it only for the sender's own player and only 0 or 1, then
passes it to everybody including the sender ([`BC_MSG_TEAM_MESSAGE`](../../../src/server/server_dispatch.c)). In
Mission5, team 0 attacks and team 1 defends. We found no server check that limits a faction to its own ships.

Team chat reaches your own side while you have a ship or your wreck is burning. Otherwise it reaches everyone who has a ship
([`send_team_chat`](../../../src/server/server_dispatch.c)).

## Order and arithmetic

1. A hit on a teammate is applied like any other hit.
2. Its shield and hull damage is added to the friendly-fire total.
3. It is stored in the damage record with a minus sign
   ([`record_damage_ledger`](../../../src/server/server_dispatch.c)).
4. When that ship is lost, the attacker gets one point off for each full 10 units, and so does the attacker's team.
5. Destroying a teammate gives no kill. The victim still gets a death.

Worked example (derived from the code, not a recorded run): you did 257 damage to a teammate who is then destroyed. You
lose 25 points (257 / 10, remainder dropped) and so does your team.

If the teammate survives the round, no points change. The friendly-fire total still counts the damage.

## Warnings and early end

Set with `friendly_fire_mode` in [server.toml](../../reference/server-toml.md). The total is one for all players, not
one per player ([`bc_ff_step`](../../../src/shared/game/combat.c)).

| Mode | What happens |
|---|---|
| `permissive` (default) | nothing more |
| `warning` | one chat warning when the total reaches `friendly_fire_warning_points` (default 100) |
| `strict` | the same, and the round ends at `friendly_fire_tolerance` (default 1000), with end reason 0 |

The older `friendly_fire = false` setting changes nothing.

## Why

The points penalty and kill rule are a **compatibility need**, taken from the original's scripts. The warning and
strict modes are an **OpenBC decision** as options; the default leaves the game as it was.

## Evidence

- A teammate's direct hits, team kill and ram compare as on the original:
  [END-05](../../validation/pages/checks/END-05.md). Splash and intercepted shots are untried.
- The kill-time team counts for damage done before a change of side:
  [MODE-02](../../validation/pages/checks/MODE-02.md).
- The warning and strict modes are covered by [`test_friendly_fire.c`](../../../tests/test_friendly_fire.c). They are
  ours, so there is nothing to compare.
- Three players in team modes and faction choice are open: [MODE-03](../../validation/pages/checks/MODE-03.md),
  [MODE-04](../../validation/pages/checks/MODE-04.md).

## Interactions and limits

A player who leaves keeps the team for points still pending. A player who rejoins under the same name gets the team
back with the score. A restart clears every team, so players choose again.

**Next experiment:** three players, one changing side between hitting and the kill, on both servers.

## Maintenance

Affects [game modes and scoring](../../reference/game-modes-and-scoring.md). Reopen on a change to the damage record,
team messages or friendly-fire settings.
