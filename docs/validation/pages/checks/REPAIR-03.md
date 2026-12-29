# REPAIR-03: Changing repair priorities works as on the original. An order given just as a repair finishes is not tried.

[All checks](../README.md) > [Damage control](../categories/damage-control.md) > REPAIR-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Promote waiting job, demote active one, repeat during completion

**It passes when:** Check front or tail position and actual next HP increases on each observer

## Proof

A Vor'cha with two crews and its hull, aft torpedo tube and aft tractor hurt is given four orders (scene repairs 3, en21 to en26, tools/repair_rates.py, build 5ce8f37): in all six runs each order does what the original's rule says, a part being healed goes to the end of the list and a waiting one to its front, and the next gains are those of the two now first, in three pairs. Which part waits before any order follows from which shot reached which first: the hull in all three runs of the original here and one of ours, in two of three and two of three in the earlier rh runs; three against three says nothing about a difference. Gains read on the damaged player's screen. To do: an order while a repair completes, the list as another player sees it

**Note:** b143b03 queue

**Test or tool:** tests/test_repair_completion_events.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | repairs 3 | repairs 3 43cd004b | 5ce8f37 (eng) d91c43c60f5c | Matched | Four orders, to the hull, the aft torpedo tube, the aft tractor and the hull again: each moves as in the original, to the end of the list when being healed, else to its front |
| 2026-12-28 | repairs 3 | repairs 3 43cd004b | 5ce8f37 (eng) d91c43c60f5c | Matched | Four orders, to the hull, the aft torpedo tube, the aft tractor and the hull again: each moves as in the original, to the end of the list when being healed, else to its front |
| 2026-12-28 | repairs 3 | repairs 3 43cd004b | 5ce8f37 (eng) d91c43c60f5c | Matched | Four orders, to the hull, the aft torpedo tube, the aft tractor and the hull again: each moves as in the original, to the end of the list when being healed, else to its front |
