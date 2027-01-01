# Phaser bank selection and damage

While you hold the button, the server works out which banks can bear, drains their charge and applies damage in half-second lumps.

*Player summary.* A bank needs enough charge and a clear arc to open fire. Far away it hurts less.

*Scope.* Stock phaser banks on a dedicated server with the registry loaded. Code read at `b1a00877`. Tests were read, not run. Numbers and order checked against ed287389; what has changed since was read at `9abd876d`.

## Vocabulary and state

Per bank: charge (points of charge), least charge to open, recharge per second (the data's discharge figure is not used for beams), maximum damage per second, full-damage distance (units), arc width and height (radians). The ship has a phaser level (0 low, 1 medium, 2 high) and, for some classes, fires one bank at a time (`phasers_single`).

## Who decides

The player holds and releases ([commands](commands.md)). The server selects banks and damages the target on its copy (`bc_combat_phaser_hold_tick` in [`combat.c`](../../../src/shared/game/combat.c)). Each player's game draws its own beams.

## Why a bank may refuse

In order (`bank_refuses`): not a beam; empty; below the least charge to open; hidden by a planet or blind sensors; weapon down or ship cloaked; outside its arc; the power plant cannot feed it; farther than 700 units when opening. A firing bank keeps going past 700, but a beam longer than that does no damage.

A ship that fires one bank at a time asks them in turn from the last that fired. Others fire every bank that can.

## Order

A bank that opens takes about 0.35 s to charge up, then 0.25 s to grow; only after that does time on target count. Damage comes each half second, and the remainder when the beam stops. Every 0.33 s of firing takes charge. A beam hurts the first thing in its way: the target, another ship, or a rock (which takes it without harm to anyone).

## Numbers

`damage per second = max damage × weapon health × min(1, full distance ÷ distance) × level factor`

The distance is measured to where the beam meets the shield bubble or the hull. The level factor is 0.25 at low and 0.5 at medium and high. Low level drains charge at 0.35 of the normal rate. Weapon health is the bank's health times its group's.

*Example, Galaxy bank* (maximum damage 250, full distance 60): undamaged, at high level, within 60 units it does 125 a second, so 62.5 per lump; at 121 units, about half. `range_power_setting_and_wear_weaken_phasers` in [`test_held_weapons.c`](../../../tests/test_held_weapons.c) checks the range, level and wear ratios.

*Charge.* A full bank is 5. It recharges at `0.08 × health × slider × 1.25` a second (the server charges other people's banks a quarter faster, `only_anothers_phaser_banks_charge_a_quarter_faster`). So it gains 0.1 a second: from empty, 30 s to the least charge of 3 and 50 s to full. Firing uses 1 a second, so a full bank fires for about 5 s (derived).

If several banks fire at once, at release the banks after the first count as reaching past the shields (`bc_combat_release_past_shields`).

## Why

The 1.25 factor, the lumps and the past-the-shields release follow behaviour seen or read on the original (compatibility need). Why the original works this way is unknown.

## Evidence

- Tests: [`test_held_weapons.c`](../../../tests/test_held_weapons.c) (arcs, range, charge, lumps, `one_bank_does_what_it_did_on_a_stock_server`, `the_next_bank_takes_over`); [`test_weapon_cadence.c`](../../../tests/test_weapon_cadence.c); `past_the_first_bank_a_release_goes_through_the_shields` in [`test_combat_damage.c`](../../../tests/test_combat_damage.c).
- Checks: [BEAM-02](../../validation/pages/checks/BEAM-02.md), [BEAM-03](../../validation/pages/checks/BEAM-03.md), [BEAM-05](../../validation/pages/checks/BEAM-05.md), [BEAM-06](../../validation/pages/checks/BEAM-06.md), [BEAM-07](../../validation/pages/checks/BEAM-07.md), [BEAM-08](../../validation/pages/checks/BEAM-08.md), [BEAM-01](../../validation/pages/checks/BEAM-01.md) are In progress. [BEAM-04](../../validation/pages/checks/BEAM-04.md) matched in paired games and is to be renewed. [BEAM-09](../../validation/pages/checks/BEAM-09.md) is open.

## Interactions, limits and maintenance

The server charges banks on its own clock, so its charge may not equal the one on your screen. Untried: arc edges between moving ships, fractional damage remainders. Next experiment: renew BEAM-04. Reopen on changes to the hold tick, charge or arc code.
