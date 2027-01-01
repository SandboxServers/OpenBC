# Torpedoes and pulse weapons

Your game fires the shot, the server flies its own copy of it and decides what it hits.

*Player summary.* Torpedoes that can steer follow their target for a few seconds. Pulse shots fly straight.

*Scope.* Stock projectiles, dedicated server with the registry loaded. Code read at `b1a00877`. Tests were read, not run. Numbers and order checked against ed287389; what has changed since was read at `9abd876d`.

## Vocabulary and state

A projectile type (`data/vanilla-1.1/projectiles/`) has damage, launch speed, guidance time, turn rate, lifetime and blast size. A shot in flight (`bc_torpedo_t` in [`torpedo_tracker.h`](../../../include/openbc/torpedo_tracker.h)) has position, direction, speed, target, aim point, time left and guidance left. There is room for 512 at once.

## Who decides

| Step | Who |
|---|---|
| Choose ammunition | The player; the server rejects a type the ship does not carry. |
| Fire | The player's game. The server relays each shot to the others; a game that counts its shots may get a shot as a named object instead. |
| Tube readiness, reload, ammunition count | The player's game only. The server keeps its own reload figure but does not use it to refuse a shot. |
| Rate limit | The server: torpedoes 0.3 s apart on average, with 8 allowed at once; pulse shots 0.25 s per cannon. These hold for stock ships; a class whose tubes load more or faster, or a cannon ready again in under 0.2 s, is allowed its own figures. A shot over the limit is still shown to others, but does no damage. A flood far past it (over 512 at once, then 12 a second) is not passed on at all. |
| Damage | The server, from its copy in flight ([`server_dispatch.c`](../../../src/server/server_dispatch.c), `bc_torpedo_hit`). |

A pulse shot also needs a living pulse weapon on the server's copy. The same test is not applied to torpedo tubes.

## Order

1. A torpedo starts at its tube, with launch speed plus the ship's own speed.
2. A guided one turns toward a lead point. An unguided one is aimed at launch.
3. A cloaked target is chased to where it was last seen. A destroyed target is still steered to while its wreck burns; one that's gone, replaced by a new ship, or in another place of the map, is not.
4. Each step, the first thing on the path wins: a ship (not the shooter) in the same place, or a planet, sun or rock, which uses it up.
5. It ends on a hit, or when its lifetime is over (60 s if the data gives none).
6. A torpedo that gets through a shield but misses the hull flies on with what is left of its damage and a smaller blast.

When a player leaves, shots already flying keep flying and are credited to that player's number.

## Numbers

A pulse does half its script's damage. Guided torpedoes are given 1.25 times their guidance time and 1.5 times their turn rate (`BC_TORPEDO_GUIDANCE_FACTOR`, `BC_TORPEDO_TURN_FACTOR`); the turn rate then falls off in proportion to guidance left.

*Derived example, photon* (damage 500, speed 19, guidance 6 s, turn 0.15): guided for 7.5 s, turning at first 0.225 rad/s, half that after 3.75 s. Over the whole guidance at most about 0.84 rad (48°) of turn. In 60 s it covers about 1140 units plus the ship's share.

## Why

Trusting the client for tube state follows from a stock host accepting every shot it is told of (recorded in ORD-10, not tested). The rate limits are our defence (decision).

## Evidence

- Tests: `guided_torpedo_turns_to_its_target`, `guided_torpedo_flies_on_after_its_guidance_ends`, `torpedoes_lead_a_moving_target`, `torpedoes_lead_a_target_that_speeds_up`, `torpedoes_do_not_fly_for_ever`, `torpedoes_leave_from_their_tube`, `torpedo_with_damage_left_flies_on` in [`test_held_weapons.c`](../../../tests/test_held_weapons.c); `pulse_fire_weapons_destroyed_skips_damage` in [`test_subsystem_anticheat.c`](../../../tests/test_subsystem_anticheat.c).
- Checks: [ORD-01](../../validation/pages/checks/ORD-01.md), [ORD-05](../../validation/pages/checks/ORD-05.md), [ORD-06](../../validation/pages/checks/ORD-06.md) are In progress; [ORD-02](../../validation/pages/checks/ORD-02.md) to [ORD-04](../../validation/pages/checks/ORD-04.md) and [ORD-07](../../validation/pages/checks/ORD-07.md) to [ORD-10](../../validation/pages/checks/ORD-10.md) are open.
- ORD-06 records, from reading the code, that our torpedoes stopped homing when the target died. The code has changed
  since: they now home on a burning wreck. That comparison needs renewing.
- The per-weapon checks named `SHOT-…` say speed, steering and lifetime are not yet compared one by one.

## Limits and maintenance

Untried: skew fire, partly ready tubes, running out of ammunition, shots through gaps or past friends. Next experiment: ORD-10. Reopen on changes to the tracker, the fire handlers or projectile data.
