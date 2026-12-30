# Subsystem identity and hierarchy

Every system on a ship has a place in a list, a health figure and an object number, and the server and the players must agree on all three.

*Player summary.* Damage lands on individual parts, such as one torpedo tube, and on the group they belong to. A part can stop working long before it is destroyed.

*Scope.* Stock ship data, dedicated server with the registry loaded. Code read at `b1a00877`. Tests were read, not run. Numbers and order checked against ed287389.

## Vocabulary and state

| Term | Meaning |
|---|---|
| list entry | One top-level item of a class's serialization list, in wire order (`bc_ss_list_t`). |
| child | A part under an entry, such as a tube under Torpedoes. |
| health slot | An index into the ship's `subsystem_hp[]`. Group entries without a part of their own, and engine pods, get slots past the plain parts. |
| object number | The ship's object id plus the part's number (`subsys_obj_id[]`). Messages name systems with it. |
| disabled | Health above zero but below the part's threshold. |
| destroyed | Health zero. |

The definitions live in [`ship_data.h`](../../../include/openbc/ship_data.h) (`bc_subsystem_def_t`, `bc_ss_entry_t`). The data is under `data/vanilla-1.1/ships/`, one folder per class, and is loaded by [`ship_data.c`](../../../src/shared/game/ship_data.c). On load, the shield generator's entry, which the data files call "base", is given its own wire format.

## Who decides

The data fixes the list and the numbers. The server assigns numbers to a new ship (`bc_ship_assign_subsystem_ids` in [`ship_state.c`](../../../src/shared/game/ship_state.c)) and owns the health. Each player's game holds its own copy and is told of changes.

## How it works

- **Names.** A number the data names is used as it is; a part without one gets the lowest free number.
- **Order.** A hit is worked through in serialization order, each entry followed by its children, then anything not listed, then the hull (`bc_ship_hit_order`). The same order is used for new repair jobs.
- **Disabled.** A part is disabled below `max_condition × disabled_pct`; exactly at the threshold it still works (`part_disabled` in [`ship_power.c`](../../../src/shared/game/ship_power.c)). A part made only of disabled children is disabled too. A weapon is judged by its own health times its group's (`weapon_disabled` in [`combat.c`](../../../src/shared/game/combat.c)).
- **Groups.** A weapon group cannot be hit (`weapon_groups_are_never_hit`). Damaging a child does not damage the parent (`no_parent_propagation`).

## Numbers

A health update sends one byte per item: `byte = trunc(health / maximum × 255)`, limited to 0 to 255.

*Derived example.* A Galaxy's Sensor Array has 8000 points. At 4000 points it sends 127. A Galaxy hull of 15000 points at 14999 sends 254, so one lost point is visible.

A health update carries a window of at least one entry and stops once it has written 10 bytes, then carries on from there next time (`bc_ship_write_health`). The other limits are one byte of list position and fixed room per ship: see the `BC_MAX_*` constants in `ship_data.h`.

A charging rule uses a slightly different test from the firing rule: a bank charges only while its group is **above** the threshold (`charge_banks`), while disabled means **below** it. At exactly the threshold the two disagree. This is read from the code; it has not been tried.

## Why

The list order is a compatibility need: a stock game reads the bytes by position, so a different order would show the wrong system's health. Keeping pods and group entries in extra slots is an engineering tradeoff (inference).

## Evidence

- Tests: `ser_entry_max_condition_matches_flat_subsystem` in [`test_power_collision.c`](../../../tests/test_power_collision.c); `whole_cycle_round_trips` in [`test_power_replication.c`](../../../tests/test_power_replication.c); `no_parent_propagation` in [`test_combat_damage.c`](../../../tests/test_combat_damage.c); `weapon_groups_are_never_hit`, `pods_and_nacelles_are_hit_at_their_place` in [`test_hit_places.c`](../../../tests/test_hit_places.c); [`test_subsystem_types.c`](../../../tests/test_subsystem_types.c).
- Checks: [REPAIR-06](../../validation/pages/checks/REPAIR-06.md) (a newcomer's view of damaged systems), [DAMAGE-04](../../validation/pages/checks/DAMAGE-04.md) (parent against weapon losses, open).

## Interactions, limits and maintenance

[Power](power.md) and [repair](repair.md) walk the same list; [damage propagation](../combat/systems-hit.md) picks what a hit reaches. Mods can have far larger lists than stock ships; the limits above are the only promise, and no mod is covered here. To reproduce without the lab, read a class's `serialization.json` and run the tests named above.

Reopen this page when the list format, number assignment or disabled rule changes. Related: [wire format of subsystems](../../wire-formats/per-ship-subsystem-wire-format/README.md), [ship subsystems](../../game-systems/ship-subsystems/README.md).
