# Repair scheduling

Your repair teams each work on one system at a time, and every damaged system joins the queue by itself.

*Player summary.* Clicking a system in engineering moves it up or down the queue. Your teams do not repair a destroyed system.

*Scope.* Stock data, dedicated server with the registry loaded. Code read at `b1a00877`; what has changed since was read at `c64fb007`. Tests were read, not run. Numbers and order checked against ed287389.

## Vocabulary and state

| State | Meaning |
|---|---|
| repair queue | Health slots in the order they will be worked on (`repair_queue[]`). |
| teams | How many of the first queue entries are worked on at once (`num_repair_teams`). |
| repair points | Points per second the whole repair system provides (`max_repair_points`). |
| complexity | A divisor per part: higher means slower. |

## Who decides

The server queues and repairs on its copy, and tells everyone when a job is added, completed or cannot be done. A player's click moves one entry, and the server applies it (`bc_repair_toggle`) and passes it on.

## Order

1. After damage and on every update, every damaged system that is not listed is added in hit order, the hull last (`bc_repair_auto_queue` in [`combat.c`](../../../src/shared/game/combat.c), `bc_queue_repairs` in [`server_dispatch.c`](../../../src/server/server_dispatch.c)).
2. Three times a second (`bc_repair_tick`), if the repair system is switched on and not destroyed, the first entries, one per team, get an equal share of the points.
3. A full system is removed and announced. A destroyed one is removed with a "cannot be completed" event.
4. A click on a system a team is working on moves it to the end; on a waiting one, to the front.

## Numbers

`gain per second = repair points × repair system health ÷ (teams at work) ÷ complexity`

*Example.* With 50 points, three teams busy and a system of complexity 7, it gains 50/3/7, about 2.38 points a second; 71 points in 30 s. `the_hull_waits_for_a_free_team` in [`test_engineering.c`](../../../tests/test_engineering.c) asserts this figure, and that the hull waits while three systems occupy the teams.

With fewer jobs than teams, each gets more, because the points are shared among the jobs being worked.

## Why

Running three times a second keeps a burning ship from being repaired and reported on every frame (decision, noted in the code). The queue order was corrected to match the original (REPAIR-07).

## Evidence

- Tests: `repair_teams_rest_while_their_system_is_off`, `a_hit_lists_systems_in_order_and_the_hull_last` in [`test_engineering.c`](../../../tests/test_engineering.c); [`test_repair_completion_events.c`](../../../tests/test_repair_completion_events.c); [`test_death_repair_burst.c`](../../../tests/test_death_repair_burst.c).
- Checks: [REPAIR-02](../../validation/pages/checks/REPAIR-02.md), [REPAIR-03](../../validation/pages/checks/REPAIR-03.md), [REPAIR-04](../../validation/pages/checks/REPAIR-04.md), [REPAIR-06](../../validation/pages/checks/REPAIR-06.md), [REPAIR-07](../../validation/pages/checks/REPAIR-07.md) are In progress. [REPAIR-01](../../validation/pages/checks/REPAIR-01.md) and [REPAIR-05](../../validation/pages/checks/REPAIR-05.md) are open.

## Interactions, limits and maintenance

A repaired cloaking device can start a cloak that was waiting ([cloak](cloak.md)). With `--stations`, a ship lying still at the Starbase 12 dock that has for a while neither been hit nor fired is restored whole, destroyed systems included (`bc_dock_tick` in [`server_dock.c`](../../../src/server/server_dock.c)). A lost ship's destroyed systems are dropped from the queue, and the warp core and shield generator are added when the wreck finishes burning ([wrecks](../combat/wrecks.md)).

Read from the code, not compared: the repair system works while merely damaged below its disabled threshold (only destroyed or switched off stops it), slowed in proportion to its health, and it does not check whether it has power. Next experiment: damage the repair system below its threshold and compare progress on both servers.

Reopen on changes to the repair functions. Affected: [power and repair](../../how-it-works/power-and-repair.md), [repair system](../../game-systems/repair-system.md).
