# Defending the station

In Defenders vs Attackers the server flies the starbase itself. The round ends when it has burned out.

In short for players: the starbase shoots at attackers only, and destroying it wins for the attackers.

**Scope:** main branch, stock data, `Mission5`, read at commit `3d4c0b7f`. Numbers and order checked against ed287389. With a mod's data, any mission whose file
names a `starbase` is run the same way (experimental).

## Vocabulary and ownership

The starbase is a ship the server owns: no player, no player's seat, player number 0, on the defenders' team
(team 1). It needs ship data with the starbase (species 30 in the stock game). Without it the log says
`No starbase in this mission: the data has no ship 30`. Code:
[`server_ships.c`](../../../src/server/server_ships.c).

## Order

1. **Placement.** From the middle of the map it walks in random steps of up to 20 units on each axis until it is more
   than 381 units away, and takes a random orientation.
2. **Announcement.** Players, late joiners included, are told of it.
3. **Waiting.** It waits 7 seconds, then looks every 3 seconds for ships of team 0.
4. **Targeting.** Each attacker it finds stays a target, even if that player changes team, until the ship dies. If it
   cannot see, it stops firing and looks again as soon as it can.
5. **Loss.** It burns. When the burning is over, the round ends with end reason 4.
6. **Restart.** Players get the restart message, the old starbase is removed and a new one is made with a new number.

## Scoring around it

Whoever damages the starbase earns points for it, a defender too, and whoever finishes it gets a kill. While it burns,
no other loss is scored and the clock cannot end the round. After its loss nothing more is counted that round. A limit
in this mode counts the defenders' kills only ([when a match ends](end.md)).

## The blast

When the starbase explodes, the original damages ships nearby. **OpenBC does not.** In one run on the original, the
host's copy of a ship 160 to 230 units away lost 60 of 100 hull while the player's own screen did not; other runs ended
their recording too early to show anything ([DAMAGE-06](../../validation/pages/checks/DAMAGE-06.md)). The rule behind
the blast is not measured.

## Why

The placement, including its lean toward one side of the map, copies what the original's script does with its random
numbers: a **compatibility need**, checked against measured places. The timings come from the original's starbase AI
scripts. Why the original's makers chose them is **unknown**.

## Evidence and limits

- Compared in pairs: placement, late join, firing on attackers, cloaked and multiple attackers, restart, and the end by
  destruction, also from full strength with seven computer captains
  ([MODE-05](../../validation/pages/checks/MODE-05.md), [MODE-07](../../validation/pages/checks/MODE-07.md)).
- Open: repair, ceasing fire when blind in a game, no players, running out of time, a death just before the end, and a
  whole match between people ([MODE-06](../../validation/pages/checks/MODE-06.md)).
- Lab trials also showed how easily a setup distorts this mode, see [the study](../studies/station-trials.md).
- Tests: the `starbase` tests in [`test_late_join.c`](../../../tests/test_late_join.c).

## Reproduce

Start `openbc-server --no-master -m Multiplayer.Episode.Mission5.Mission5` and join with one stock game on the
attackers. The log prints `Starbase at x y z`.

## Maintenance

Affects [differences from the original](../../play/differences-from-the-original.md). Reopen when a blast is added, or
on changes to starbase placement, targeting or scoring.
