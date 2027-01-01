# Damage propagation and ship loss

What gets through the shields hurts the hull and every system near the point of impact, each by the whole amount.

*Player summary.* One hit can damage several systems at once. You lose the ship when the hull, warp core or bridge is gone.

*Scope.* Damage after the shields, stock data, dedicated server with the registry loaded. Code read at `b1a00877`. Tests were read, not run. Numbers and order checked against ed287389; what has changed since was read at `9abd876d`.

## Vocabulary and state

A system is in reach when it can be targeted, has a size, and `distance to it < its radius × search factor + hit radius × class multiplier`. Critical parts (hull, warp core, bridge in the stock data) end the ship at zero.

## Who decides

The server (`hurt_ship` and `bc_combat_check_lost` in [`combat.c`](../../../src/shared/game/combat.c)). It tells everyone which systems it added to repair and, for a lost ship, that it exploded.

## Order

1. Shields take what they can ([settlement](../shield-settlement.md)).
2. Every working system in reach loses the full remaining amount. The hull loses it too. A system does not shield the hull.
3. Whatever those systems had no health for is added up. For a hit straight on the hull, that sum hits a second time, at the same point.
4. The ship is lost if the hull or a critical system is at zero. Weapon group entries are zeroed with it. For 2 s after coming out of warp a ship is not lost: the hull and critical systems are held at a hundredth.
5. Weapon groups cannot be targeted, and damage to a part does not pass to its parent.

## Numbers

*Example.* A shot of 100 lands on a Galaxy sensor array with 30 points left and no shields. The array takes 100 (70 wasted), the hull takes 100, and the 70 hit again: the hull loses 170. `damage_left_over_hits_again` in [`test_combat_damage.c`](../../../tests/test_combat_damage.c).

Points are counted for the full strength of each hit, not the health it removed, and the leftover counts even if the ship is already lost (`hits_count_with_their_full_strength`, `the_last_blow_counts_whole`). Who is credited is a separate question, covered by the match papers.

## Why

The double count of leftover damage follows the original (compatibility need). The original's reason is unknown.

## Evidence

- Tests: `hull_and_subsystem_each_take_the_whole_hit`, `weapon_that_breaks_a_critical_system_destroys_the_ship`, `no_parent_propagation`, `search_radius_expands_hit_set`, `damage_left_over_behind_a_shield` in [`test_combat_damage.c`](../../../tests/test_combat_damage.c); `ship_dies_with_its_first_critical_system`, `hidden_systems_are_never_hit` in [`test_collision_damage.c`](../../../tests/test_collision_damage.c); `a_sovereign_loses_what_it_lost_on_a_stock_server` in [`test_hit_places.c`](../../../tests/test_hit_places.c).
- Checks: [DAMAGE-01](../../validation/pages/checks/DAMAGE-01.md) is Different (one hit after a ram goes a little deeper on ours). [DAMAGE-03](../../validation/pages/checks/DAMAGE-03.md) and [DAMAGE-08](../../validation/pages/checks/DAMAGE-08.md) are In progress; [DAMAGE-02](../../validation/pages/checks/DAMAGE-02.md), [DAMAGE-04](../../validation/pages/checks/DAMAGE-04.md), [DAMAGE-07](../../validation/pages/checks/DAMAGE-07.md) are open.

## Interactions, limits and maintenance

Disabled systems stop firing and powering as described in [engineering](../engineering/README.md). Repair is different:
a repair system below its disabled threshold still works while it's switched on, has some health and the ship is alive
([`bc_repair_working`](../../../src/shared/game/combat.c)). Ramming uses the same function ([collisions](collisions.md)). Open in DAMAGE-08: after one ramming a rear tractor ends worse on ours, cause unknown.

A radius multiplier and an area flag for spreading shield damage over all facings exist for modules; no module behaviour is covered here. Reopen on changes to `hurt_ship`, the loss rule or system positions.
