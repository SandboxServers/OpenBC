# Death, explosion and wreck removal

A destroyed ship is announced as exploding and keeps burning for several seconds before it is gone.

*Player summary.* Your wreck can still be shot and run into. It hurts nobody when it blows up.

*Scope.* Player ships and the Mission5 starbase, dedicated server with the registry loaded. Scoring is only touched where it matters. Code read at `3d4c0b7f`. Tests were read, not run. Numbers and order checked against ed287389.

## Vocabulary and state

A wreck has `dying_time` (seconds left) and keeps its object id. The server stops treating its seat as having a ship at once.

## Who decides

The server, on a hit, collision, world body, burn, self-destruct request or a player leaving (`lose_ship` in [`server_dispatch.c`](../../../src/server/server_dispatch.c)). A player's own report of its ship exploding is used as a fallback, only for its own ship.

## Order

1. Everyone is told of the explosion with a burn time, then the score, then systems not already on the repair list. No separate explosion or delete message is sent; the next ship replaces the wreck.
2. Weapon systems go at once. The hull falls by 5% of its maximum every 0.58 s.
3. A wreck still drifts and is still hurt by collisions, beams and torpedoes. Torpedoes still home on it, a held beam
   stays on it and the starbase still aims at it. A hit on a wreck gives no points, events or second death
   (`find_hit_ship` and `apply_weapon_damage` in [`server_dispatch.c`](../../../src/server/server_dispatch.c)). The hit
   must name the lost ship's own number, so a seat's next ship isn't struck in its place.
4. When the burn ends, the warp core and shield generator are added to the repair list, as recorded from the original.
5. A wreck in the way of its seat's next ship, or a seat given to someone else, is removed for the others (`--keep-wrecks` turns this off).

A self-destruct or a leaving player's ship credits nobody for the kill. A leaver's flying torpedoes are still credited ([ordnance](ordnance.md)).

## Numbers

Burn time is 5.0 to 14.9 s (`5 + (0..99)/10`); a data set's `timings` can change it ([ship data](../../reference/ship-data.md#timings)). The server allows 3 s after it for a player who heard late.

*Derived example.* A ship lost through its warp core with 3000 of 15000 hull left loses 750 each step: the hull reaches zero on the fourth step, under 2 s after the first. `dying_ship_burns_down_like_stock` in [`test_collision_damage.c`](../../../tests/test_collision_damage.c) checks the step.

## Explosions

Player ships do no damage when they explode, on either server: [DAMAGE-06](../../validation/pages/checks/DAMAGE-06.md) records source reading and runs on the original. The Mission5 starbase's explosion does carry damage on the original's host, but the end of the game takes every ship away at the same moment, so no player sees it, and ours leaves it out.

The starbase's loss ends the round ([`server_ships.c`](../../../src/server/server_ships.c), `bc_server_ships_tick`).

## Why

Removing a wreck early protects a stock game that could otherwise crash or not see the next ship right (noted by `--keep-wrecks` help). The 5 to 14.9 s range is the game's own explosion script, as noted in the code.

## Evidence

- Tests: `dying_ship_burns_down_like_stock`, `a_wreck_is_still_hurt_by_what_it_touches`, `weapon_groups_go_with_the_ship` in [`test_collision_damage.c`](../../../tests/test_collision_damage.c); [`test_self_destruct.c`](../../../tests/test_self_destruct.c); [`test_hit_ship.c`](../../../tests/test_hit_ship.c); [`test_death_repair_burst.c`](../../../tests/test_death_repair_burst.c).
- Checks: [END-01](../../validation/pages/checks/END-01.md), [END-02](../../validation/pages/checks/END-02.md), [END-03](../../validation/pages/checks/END-03.md), [END-11](../../validation/pages/checks/END-11.md), [END-12](../../validation/pages/checks/END-12.md) are In progress. END-03 records that shots into a dying ship damaged more on the original. Step 3 above is what our code does since then; the comparison hasn't been repeated.

## Limits and maintenance

Untried: held beams and torpedoes across a restart, cancelling a self-destruct countdown. Next experiment: shoot a burning wreck on both servers (END-03). Reopen on changes to `lose_ship`, the wreck removal or the starbase.
