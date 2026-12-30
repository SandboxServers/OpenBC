# Hit geometry and hull representations

A shot meets your shields as an egg-shaped bubble around your ship, and your hull as a measured grid of cells.

*Player summary.* Which shield side takes a hit depends on where the shot meets the bubble. Gaps and odd angles can behave a little differently from the original.

*Scope.* Stock ships whose data has a hull shape. Code read at `b1a00877`. Tests were read, not run. Numbers and order checked against ed287389.

## Vocabulary and state

The ship's own frame: x to the right, y forward, z up, in game units. A world point becomes local by projecting onto the ship's `fwd × up`, `fwd` and `up` (`world_to_ship` in [`combat.c`](../../../src/shared/game/combat.c)).

| Shape | Used for |
|---|---|
| hull grid and measured points | Where a beam or torpedo stops on the hull (`bc_hull_trace`). |
| shield bubble | Where a shot meets a facing (`bc_shield_trace`). |
| solid cubes (0.15 units) | Whether two ships touch (`bc_hulls_touch`). |
| system spheres | What a hit damages. |
| plain ball | A class with no hull shape. |

Shapes are in each class's `hull.json`, written by [`tools/hull_shapes.py`](../../../tools/hull_shapes.py); shield boxes come from [`tools/shield_box.py`](../../../tools/shield_box.py).

## Who decides

The server traces every shot against its own copy of the target's position (`bc_combat_strike`). Each player's game draws its own.

## Order

1. A shot from inside the bubble meets the hull first.
2. Otherwise it meets the bubble. That facing counts if its sampled strength is at least 10% of full (above 10% when going out from inside).
3. Failing that, it may meet the hull; failing that, it misses.
4. A facing is chosen by the largest of the direction's six components (front, top, right, rear, bottom, left, in that order on ties).

## Numbers

The bubble's half-widths are the box's half-widths times √3.

*Derived example, Galaxy* (shield box about 4.64 × 6.44 × 1.41): half-widths about 4.02 across, 5.58 along, 1.22 up and down. So a shot from straight ahead meets the front facing about 5.6 units from the box's middle.

The 10% edge is covered by `a_facing_at_a_tenth_stops_shots_in_and_not_out` in [`test_combat_damage.c`](../../../tests/test_combat_damage.c).

## Why

The √3 bubble and the cube collision grid follow what was read from the original (compatibility need). The surveyed cells are our substitute for the model, which we do not ship.

## Evidence

- Tests: `lines_meet_the_hulls_where_the_original_says`, `shots_along_a_hull_meet_it_where_it_is`, `a_level_shot_meets_the_shuttles_nose` in [`test_hit_places.c`](../../../tests/test_hit_places.c); `shields_are_where_the_original_has_them`, `sides_as_near_as_each_other_are_taken_in_order` in [`test_combat_damage.c`](../../../tests/test_combat_damage.c).
- Checks: [SHIELD-01](../../validation/pages/checks/SHIELD-01.md) (facings, seams, corners) is open. [SHIELD-05](../../validation/pages/checks/SHIELD-05.md) records an open difference at a sharp hull edge where our trace answers about 0.04 units from the original's. [DAMAGE-01](../../validation/pages/checks/DAMAGE-01.md) is Different.

## Limits and maintenance

- The hull shape is a survey with gaps filled between cells, so it approximates.
- Holes blown in the hull do not change what the server's traces hit; [DAMAGE-05](../../validation/pages/checks/DAMAGE-05.md) is open.
- A wreck or a ship with no hull shape behaves differently; see [wrecks](wrecks.md).

Next experiment: the same shot at seams and corners on a flat and a tall hull, rotated. Reopen on changes to `hull.c` or the hull data.
