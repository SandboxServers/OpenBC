# Ramming and contacts

Your game detects a collision and reports it, and the server works out the damage to the ship that reports.

*Player summary.* Ramming ignores shields. Each ship is hurt by its own game's report.

*Scope.* Ships in a game with collisions on, dedicated server with the registry loaded. Code read at `b1a00877`. Tests were read, not run. Numbers and order checked against ed287389; what has changed since was read at `9abd876d`.

## Vocabulary and state

A report names a target (the reporter's ship), a source (the other object, or none for the world), a force and up to 8 contact points.

## Who decides

The reporter detects. The server checks and damages (`apply_collision_report` in [`server_dispatch.c`](../../../src/server/server_dispatch.c)). It also pushes its own copies of the two ships apart (`bc_ships_bounce` in [`collision.c`](../../../src/shared/game/collision.c)). Others see it through health updates; the report itself is not relayed. `--no-collision` turns off both the damage and the pushing.

## Order

1. The sender must own the source or the target; only reports about its own ship do damage. A report on a ship at the dock, or between two ships in different places of the map, is ignored.
2. If another ship is named, the two must be less than 26 units apart after their sizes.
3. The force is limited to 0 to 100000; a contact without a direction is taken as straight ahead.
4. Each contact hurts the hull and every working system within 1.5 units. The next contact only does what the earlier ones' systems had no health for.
5. Nobody is credited, and the Mission5 starbase takes none. A burning wreck is still hurt.

A hole is noted at each contact and sent to players who join later.

## Numbers

`damage = force ÷ mass ÷ contacts × 900 + 500`, or just the first term's raw value when it is 0.01 or less.

*Example, Galaxy* (mass 120), force 480 on 2 contacts: 480/120/2 = 2, so 2300 points. `contacts_share_the_force` in [`test_collision_damage.c`](../../../tests/test_collision_damage.c) checks it, and that a force of 24 does 590.

## Why

The report-driven damage follows the original, whose host cannot tell what a player's ship ran into (noted in the code). The 26 unit and force limits are defences (decision). A function for a second damage formula exists (`bc_combat_collision_damage_path1`) but the server does not call it.

## Evidence

- Tests: [`test_collision_damage.c`](../../../tests/test_collision_damage.c) (`stock_hits_destroy_the_same_systems`, `collisions_never_touch_the_shields`, `same_report_gives_same_damage_anywhere`, `a_wreck_is_still_hurt_by_what_it_touches`); `a_ship_too_large_for_the_grid_still_collides` in [`test_combat_damage.c`](../../../tests/test_combat_damage.c).
- Checks: [CONTACT-02](../../validation/pages/checks/CONTACT-02.md), [CONTACT-03](../../validation/pages/checks/CONTACT-03.md), [CONTACT-05](../../validation/pages/checks/CONTACT-05.md), [CONTACT-06](../../validation/pages/checks/CONTACT-06.md) are In progress; [CONTACT-01](../../validation/pages/checks/CONTACT-01.md), [CONTACT-04](../../validation/pages/checks/CONTACT-04.md), [CONTACT-07](../../validation/pages/checks/CONTACT-07.md) to [CONTACT-11](../../validation/pages/checks/CONTACT-11.md) are open.
- Recorded in CONTACT-03: a ram at a turning ship is often reported by the rammer only, on the original too.

## Related contacts, limits and maintenance

Flying into a planet or sun destroys the ship and credits nobody, whatever the collision setting (`bc_world_step`), except for a while just after it comes out of warp. Suns and atmospheres burn: see the flight papers. Untried: head-on and high speed, piles of three, ramming the starbase. Next experiment: CONTACT-04. Reopen on changes to the report handling, the damage formula or the collision grid.
