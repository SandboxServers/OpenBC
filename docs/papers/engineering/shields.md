# Charging and shield states

Each of the six shield facings fills by itself on a clock, and weapons judge your shields as they were at the last tick of that clock.

*Player summary.* Lowering or raising shields takes effect for weapons at the next charge, a fraction of a second later. A damaged generator takes the shields away.

*Scope.* Stock data, dedicated server with the registry loaded. How one hit is split between shield and hull is in [How much damage reaches the hull](../shield-settlement.md); this page covers charging and states. Code read at `b1a00877`; what has changed since was read at `c64fb007`. Tests were read, not run. Numbers and order checked against ed287389.

## Vocabulary and state

| State | Meaning |
|---|---|
| facings | Front, rear, top, bottom, left, right, each with points and a recharge rate (points per second). |
| switched on | The generator's switch (`bc_shields_switched_on`). A player sets it; a cloak also switches it off. |
| shields seen | Whether weapons meet shields, sampled at each charge (`shields_seen`). |
| drained | Points taken since the last charge, so hits between charges are judged alike (`shield_drained[]`). |

## Who decides

The player sends a switch message; the server applies it (`bc_ship_switch_system` in [`ship_power.c`](../../../src/shared/game/ship_power.c)) and passes it on. Only the server changes facing strength on its copy (`bc_combat_shield_tick` in [`combat.c`](../../../src/shared/game/combat.c)). Strengths a player sends are ignored (`bc_parse_state_update` does not read them). Everyone, the owner included, receives the server's facing bytes in health updates.

## Order

1. If the generator is disabled, all facings and the drained figures are zeroed.
2. Power gathers every update. About every 0.66 s (`BC_SHIELD_STEP`) the facings charge in one step, drained resets to zero, and "shields seen" is taken from the switch and the cloak.
3. Raised shields: each facing gains `rate × gathered × 0.85`, capped at full. Surplus is lost.
4. Lowered or cloaked shields charge too: each facing gets one second's worth of its rate per step, without the 0.85 factor. Under a cloak, or with the slider at 0, the power for it is taken straight from the batteries, and what a full facing does not need is returned. Shields a player lowered with the slider above 0 are paid for by the generator's ordinary draw ([power](power.md)).
5. Weapons ask what was seen at the last charge, so a switch takes effect for them at the next one. Burns and area damage ask whether shields are on now. Ramming ignores shields altogether ([collisions](../combat/collisions.md)).

## Numbers

Raised: `points per second = rate × 0.85 × slider / 100`.

*Derived example, Galaxy.* The rate is 11 on every facing. At 100% a facing gains about 6.2 points per step, about 9.35 a second. An empty 4000-point side fills in about 430 seconds, the 8000-point front in about 860.

Lowered: 11 points per 0.66 s, about 16.7 a second. So lowering shields refills faster. A test checks one step (`lowered_shields_charge_from_the_main_battery`); the per-second figure is derived.

## Why

The sampled switch and the charge steps follow what the code notes about the original: it works the strength out only at a charge. Our design tradeoff of keeping the drained figure is an inference; see [the settlement paper](../shield-settlement.md).

## Evidence

- Tests: `lowered_shields_charge_from_the_main_battery`, `lowered_shields_use_the_backup_battery_next`, `shields_charge_under_a_cloak`, `raised_shields_without_power_do_not_charge` in [`test_engineering.c`](../../../tests/test_engineering.c); `shields_hold_until_their_next_charge` in [`test_power_replication.c`](../../../tests/test_power_replication.c); `lowered_shields_stop_nothing`, `late_joiner_hears_that_a_system_is_off` in [`test_system_switch.c`](../../../tests/test_system_switch.c); `no_shields_without_a_working_generator` in [`test_combat_damage.c`](../../../tests/test_combat_damage.c).
- Checks: [SHIELD-03](../../validation/pages/checks/SHIELD-03.md) and [SHIELD-05](../../validation/pages/checks/SHIELD-05.md) to [SHIELD-08](../../validation/pages/checks/SHIELD-08.md) are In progress. [SHIELD-01](../../validation/pages/checks/SHIELD-01.md), [SHIELD-02](../../validation/pages/checks/SHIELD-02.md), [SHIELD-04](../../validation/pages/checks/SHIELD-04.md) are open.
- Recorded in SHIELD-05: a player's game can keep a switch to itself, and then neither server knows.

## Late join and interactions

A newcomer gets a ship's six facings and switch state with its introduction, as the server has them then (`bc_ship_build_spawn_health`), and later updates as normal. A ship's switched-off state is sent as a negative power figure there. See [cloaking](cloak.md) for what a cloak does to the switch and [geometry](../combat/geometry.md) for which facing a shot meets.

## Limits and maintenance

Untried: damaged generator in a paired game, reinforcing and balancing sides. Next experiment: cross the disabled threshold while under fire and compare both screens. Reopen on changes to `bc_combat_shield_tick`, the switch handling or power.
