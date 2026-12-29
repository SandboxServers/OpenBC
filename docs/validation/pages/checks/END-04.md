# END-04: Two attackers get the same credit on both. Repairs in between and team games are not tried.

[All checks](../README.md) > [Death, scoring and next round](../categories/death-scoring-and-next-round.md) > END-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Two attackers contribute unequal and fractional damage, victim repairs, third lands final hit

**It passes when:** Compare each delta, rounding, assists, kills, team totals and credit cap

## Proof

Three pairs (assist 1, read from the wire): two damagers, unequal shares, the victim an idle program that dies or leaves: the same credit on both servers (362-371 and 300-305), a death and no kill, also when the damaged ship only leaves. Not tried: repairs between the hits, a kill by the last hitter, the credit cap, teams.

**Test or tool:** tests/test_networked_battle.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | two-damagers | assist 1 17cd59ff | a705a8d next2 db897f169853 | Inconclusive | Two players damage a third ship, which dies or leaves: no kill for anyone, points split about 364 to 303 on both servers. Which way it went differs from run to run on both, the split does not |
| 2026-12-28 | two-damagers | assist 1 17cd59ff | a705a8d next2 db897f169853 | Inconclusive | Two players damage a third ship, which dies or leaves: no kill for anyone, points split about 364 to 303 on both servers. Which way it went differs from run to run on both, the split does not |
| 2026-12-28 | two-damagers | assist 1 17cd59ff | a705a8d next2 db897f169853 | Inconclusive | Two players damage a third ship, which dies or leaves: no kill for anyone, points split about 364 to 303 on both servers. Which way it went differs from run to run on both, the split does not |
