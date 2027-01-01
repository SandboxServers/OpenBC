# Who gets the kill and the points

Points are paid when a ship is destroyed, to everyone who damaged it. The kill is a separate entry for whoever finished
it.

In short for players: hurting a ship that survives the round earns nothing, and one point is about ten units of damage.

**Scope:** main branch, stock data, read at commit `b1a00877`. Numbers and order checked against ed287389; what has
changed since was read at `7fba138b`.

## State

| State | Meaning | Reset |
|---|---|---|
| Damage record | shield plus hull damage, per target and attacker | when that target's loss is scored, and each round |
| Score, kills, deaths | per player | each new round |
| Records of players who left | kept by player number and name | each new round |

Only the server writes these. Players' games receive score messages.

## Order at a ship loss

[`process_ship_kill`](../../../src/server/server_dispatch.c) does this:

1. Stop if the starbase has already been lost, or if it is burning and the victim is not the starbase. Stop too if the
   victim or the killer was warping when the round ended and has not been told of the end yet.
2. Count the victim's death.
3. Count the kill: for a killer who is not on the victim's team.
4. Pay damagers who have left, then damagers who are here.
5. Send the score message and team totals.
6. Clear that target's damage record.
7. Check the limit ([when a match ends](end.md)).

One loss skips all this: a ship the server takes because its player's game lost the ship's position counts for nobody,
unless it had been hit in the 30 seconds before the position was lost.

## Arithmetic

For each attacker and lost ship: points = damage / 10, with the remainder dropped. Damage to a teammate is negative.

Worked example (derived, not a recorded run): A did 1,234 damage and B did 400, and B fired the last shot. A gets 123
points. B gets 40 points and the kill. The victim gets a death.

The damage counted is what each hit did to shields and hull. It also includes the part of a hit that reached a system
with less health left than the hit, which hits the hull again. Because of that, the same kill can pay two different
totals on either server, depending on which torpedo ends the ship
([END-13](../../validation/pages/checks/END-13.md)).

## Victim reports

Your game can tell the server that your own ship was destroyed. The server accepts that only for the sender's own live
ship and only during a round. A named killer gets the kill only if the server has recorded damage from that player on
the ship. Otherwise the death counts and nobody gets the kill. See the `client-reported kill` path in
[`server_dispatch.c`](../../../src/server/server_dispatch.c), tested by
`a_reported_death_gives_a_kill_only_for_a_hit_we_saw` in [`test_late_join.c`](../../../tests/test_late_join.c).

## Departures

- Leaving while you have a ship counts as losing it.
- A damager who has left is still paid, and a torpedo of theirs can still take a kill
  ([JOIN-21](../../validation/pages/checks/JOIN-21.md), [END-06](../../validation/pages/checks/END-06.md)).
- A player who returns under the same name keeps the score. The original starts them at zero. This is a decided
  difference ([JOIN-22](../../validation/pages/checks/JOIN-22.md)).
- One who is back before the silent old seat is given up plays under a numbered name and gets the old score when the
  seat goes, on top of what they made since ([when that happens](../../play/return.md#lost-connection)). Not with a mod's
  mission script, which keeps the scores itself. Covered by [`test_server_door.c`](../../../tests/test_server_door.c);
  read at `5feecdcc`.
- Adding up all score entries after a return counts the old points twice, because the old entry stays on the list.

The full list of cases and how each is known is in [who scores what](../../validation/score-cases.md).

## Why

Damage-based points are a **compatibility need**. Keeping a returner's score is a **decision** of the project owner,
taken because the original's scripts indicate it was meant to be kept. Why the original pays by damage at death is
**unknown**.

## Open

Repairs between hits, changing ship before the victim dies, and a kill in the same instant as the time limit have not
been compared ([END-04](../../validation/pages/checks/END-04.md), [END-08](../../validation/pages/checks/END-08.md)).

**Next experiment:** hit a ship, let it repair fully, destroy it with another player, on both servers.

## Maintenance

Affects [game modes and scoring](../../reference/game-modes-and-scoring.md) and
[who decides what](../../how-it-works/who-decides-what.md). Reopen on any change to damage records, reported deaths or
rejoin handling.
