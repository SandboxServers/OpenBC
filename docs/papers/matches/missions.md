# Dedicated mission rules

The mission name you give the server decides three things: whether there are teams, what can end a round, and whether
the server flies a starbase.

In short for players: deathmatch is everyone for themselves, two modes have two teams, and in Defenders vs Attackers
one team defends a starbase that the server flies.

**Scope:** openbc-server on the main branch, stock data, read at commit `3d4c0b7f`. Numbers and order checked against
ed287389; what has changed since was read at `7fba138b`. Experimental mods are not covered (see
[modding](../../modding/README.md)).

## State and who decides

| Item | Where it comes from | Who writes it |
|---|---|---|
| Mission name | `-m` or `map` in `server.toml` | the host, at start |
| Teams and starbase | the data's mission file, else built in for the stock missions | the server, at start |
| Player's team | the player's team message | the server, on the player's request |
| Scores, kills, deaths | server-side damage records | the server |

The server looks for `gamemodes/<mission>.json` in the data folder
([`bc_mode_load`](../../../src/server/server_mode.c), [mission files](../../reference/ship-data.md#mission-files)).
Without one, the stock missions are built in: `Mission2`, `Mission3` and `Mission5` are team games and `Mission5` has a
starbase. Of the files shipped in `data/vanilla-1.1/gamemodes` only `mission3.json` has a name the server reads: teams,
with the Federation as side 0's faction, which the server's computer captains keep to. For any other mission with
no file, or a data set that isn't the stock one, the server doesn't start.

## Mission to policy

| Mission | Teams | Score limit | Kill limit | Starbase |
|---|---|---|---|---|
| Mission1, deathmatch | no | any player | any player | no |
| Mission2, team deathmatch | yes | a team | a team | no |
| Mission3, faction deathmatch | yes | a team | a team | no |
| Mission5, defenders vs attackers | yes | none | defenders only | yes |

The shared path is [`check_limit_after_kill`](../../../src/server/server_dispatch.c). A mission with a starbase, in the
stock game Mission5, is the exception: a score limit is turned into a kill limit with a warning in the log
([`bc_mission_limit_rules`](../../../src/server/server_dispatch.c)), an attacker lost to nobody counts for the
defenders, and the starbase's loss ends the round.

## Why

- Following the original's mission scripts is a **compatibility need**: the rules were read from them and several were
  then flown, see [who scores what](../../validation/score-cases.md).
- Why the original's makers gave each mission its rule is **unknown**.

## Evidence and limits

| Question | Where |
|---|---|
| Which missions exist and have been started | [MODE-01](../../validation/pages/checks/MODE-01.md) |
| Free-for-all | [MODE-02](../../validation/pages/checks/MODE-02.md) |
| Team deathmatch | [MODE-03](../../validation/pages/checks/MODE-03.md) |
| Faction deathmatch | [MODE-04](../../validation/pages/checks/MODE-04.md) |
| Starbase mode | [MODE-05](../../validation/pages/checks/MODE-05.md), [MODE-07](../../validation/pages/checks/MODE-07.md) |

Not all maps have been tried with all missions. We found no check in the server that a ship fits its player's faction
in Mission3. Whether the stock game alone enforces that has not been tried.

**Next experiment:** fly MODE-04 on both servers, including a ship from the other faction.

## Reproduce

Start `openbc-server --no-master -m <mission name> --kill-limit --frag-limit 1`, join two stock games and destroy one
ship. The log's `EndGame` line names the reason. Without the game, the tests in
[`test_late_join.c`](../../../tests/test_late_join.c) cover the Mission5 rules.

## Maintenance

Update [game modes and scoring](../../reference/game-modes-and-scoring.md) with this page. Reopen on a change to
`bc_mode_load`, `check_limit_after_kill`, the mission files, or a new mission.
