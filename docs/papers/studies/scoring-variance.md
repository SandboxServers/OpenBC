# When six points are not a verdict

A first pair of kills with an experimental mod differed by 6 points, which looked like agreement. A test of the kill
alone then showed a gap of more than 100.

**Scope:** BC Remastered 1.2.3, an experimental server build that is **not on main**, one PC, 29 December 2026. Numbers and order checked against ed287389. The
recordings and run records are in the lab, **not in the repository**. Nothing here says anything about the stock game.

## The first pair

| Run | Points for the first kill |
|---|---|
| Original server | 944 |
| Ours | 938 |

Further runs of the same scene on the original alone ranged from 916 to 964. One run of ours inside that range shows
only that it was not an outlier. The starting state of each run is recorded as unknown, the scene also contains
self-destruct and rams, and the runs had pauses of several seconds.

## The isolated test

A new scene did one kill from fresh ships and nothing else.

| Pair | Ours, before the fix | Original |
|---|---|---|
| 1 | 812 | 960 |
| 2 | 815 | 932 |
| 3 | 817 | 965 |

The ranges don't touch. The cause found: ships without a hull shape, which this mod's ships were in our data, counted
only the health lost. What passes a shield counts there and again at the hull on the original.

## After the fix

Ours scored 909, 903 and 922 in three more runs. No new runs of the original were flown beside them. Against the three
above (932 to 965) the ranges still don't overlap, so **a smaller gap may remain**. It is not decided.

Why the first pair scored 938 on ours when the isolated test gave about 815 is not explained. The builds differ.

## Lessons

- One pair close together is not a match. Ask how much each side varies alone.
- Put the single event in its own scene before judging a number.
- State the build of every number.
- The original's own scoring also varies: the same kill pays two different totals on stock data
  ([END-13](../../validation/pages/checks/END-13.md), [stock scatter](../../validation/stock-scatter.md)).

## Still unknown and next experiment

Whether the remaining difference is real. Fly the isolated scene at least 10 times on each server, in turns, on one
build.

## Maintenance

The fix has reached main (`bc_combat_count_hit` in [`combat.c`](../../../src/shared/game/combat.c)); the trials above
were not repeated with a main build. Reopen when a newer build is flown. Affects
[Remastered compatibility](../../modding/remastered.md).
