# CLOAK-04: A hidden ship is forced into view alike when its power runs out or its cloaking device is damaged, and hides again once mended. A lost message of the change is not tried.

[All checks](../README.md) > [Cloaking and visibility](../categories/cloaking-and-visibility.md) > CLOAK-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Exhaust power or destroy device while hidden, repair and re-engage

**It passes when:** Compare forced reveal, host and observer recovery including lost owner transition

## Proof

**Undrawn, not proven the same as drawn:** 3 of the 6 runs listed here (scene cloakhurt) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Power exhausted while cloaked: both batteries empty at the same rates and the cloak drops after 166 s, in three pairs (scene drain 1, q1-drain to q3-drain, build 32e87e7). Farm 2026-12-31, scene cloakhurt, three pairs (ch21, ch31, ch41): the host damages the hidden Vor'cha's cloaking device to 200 of 2000 (disabled, not destroyed): both screens show it at once, a request to cloak is held, a newcomer sees the same, and once the host sets the device whole again the ship cloaks by itself, then decloaks on order. Matched in 14 steps with three originals. To do: a lost owner transition.

**Test or tool:** tests/test_cloak_shield_delay.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-ch21-cloakhurt"></a>ch21-cloakhurt<br><a id="run-ch31-cloakhurt"></a>ch31-cloakhurt<br><a id="run-ch41-cloakhurt"></a>ch41-cloakhurt | 2026-12-31 | the cloaking device is damaged while hidden, somebody joins, it is repaired | cloakhurt 1 46ca1183 | original 1.1 dedicated server 81d884e1922c | ac26bb5b df67e1cccc62 | Matched | All 14 steps matched: forced reveal, held request, newcomer and re-engage alike. |
| <a id="run-q1-drain"></a>q1-drain<br><a id="run-q2-drain"></a>q2-drain<br><a id="run-q3-drain"></a>q3-drain | 2026-12-27 | power exhausted while cloaked | drain 1 50baf8e0 | original 1.1 dedicated server 81d884e1922c | 32e87e7 (m0) 2c663d9d3279 | Matched | Both batteries empty at the same rates and the cloak drops after 166 s |
