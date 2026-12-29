# END-06: Credit for an attacker who dies or leaves first now matches. Changing team or ship first is not tried.

[All checks](../README.md) > [Death, scoring and next round](../categories/death-scoring-and-next-round.md) > END-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Contributor leaves, switches team, changes ship or dies before victim

**It passes when:** Compare retained credit, player numbers, score restoration and next life ledger reset

## Proof

Version 2 of contribdies and contribleaves, nine pairs each (three drawn, three undrawn, three at 4x; read from the wire). Damager dies first: same credit. Damager leaves first: the original credits them when the victim dies, ours did not; fixed on fix/leaver-credit and flown again, nine of nine. The version 1 pairs stay withdrawn. Not tried: changing team or ship first, team scores of one who left, a damager who returns before the death. contribleaves at 4x (limit 1250 ms): three pairs the same; a fourth is left out, the original's server halted 1383 ms.

**Test or tool:** tests/test_networked_battle.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | damager-leaves-fixed | contribleaves 2 e558f7c1 | e0e4c86 leaver-credit 707011c15474 | Inconclusive | undrawn: with the fix (branch fix/leaver-credit) ours credits the one who left too (111-116) |
| 2026-12-28 | damager-leaves-before-fix | contribleaves 2 e558f7c1 | d2df0ab next2 6a8d48da74b1 | Inconclusive | undrawn: DIFFERENT: the damager leaves, then the victim dies: the original credits them (80-115), ours nobody |
| 2026-12-28 | damager-dies | contribdies 2 2e3a3b07 | d2df0ab next2 6a8d48da74b1 | Inconclusive | undrawn: the damager dies first, then the victim: the damager is credited the same on both (about 112) |
| 2026-12-28 | damager-leaves-fixed | contribleaves 2 e558f7c1 | e0e4c86 leaver-credit 707011c15474 | Inconclusive | undrawn: with the fix (branch fix/leaver-credit) ours credits the one who left too (111-116) |
| 2026-12-28 | damager-leaves-before-fix | contribleaves 2 e558f7c1 | d2df0ab next2 6a8d48da74b1 | Inconclusive | undrawn: DIFFERENT: the damager leaves, then the victim dies: the original credits them (80-115), ours nobody |
| 2026-12-28 | damager-dies | contribdies 2 2e3a3b07 | d2df0ab next2 6a8d48da74b1 | Inconclusive | undrawn: the damager dies first, then the victim: the damager is credited the same on both (about 112) |
| 2026-12-28 | damager-leaves-fixed | contribleaves 2 e558f7c1 | e0e4c86 leaver-credit 707011c15474 | Inconclusive | undrawn: with the fix (branch fix/leaver-credit) ours credits the one who left too (111-116) |
| 2026-12-28 | damager-leaves-before-fix | contribleaves 2 e558f7c1 | d2df0ab next2 6a8d48da74b1 | Inconclusive | undrawn: DIFFERENT: the damager leaves, then the victim dies: the original credits them (80-115), ours nobody |
| 2026-12-28 | damager-dies | contribdies 2 2e3a3b07 | d2df0ab next2 6a8d48da74b1 | Inconclusive | undrawn: the damager dies first, then the victim: the damager is credited the same on both (about 112) |
| 2026-12-28 | contribleaves | contribleaves 1 d0887051 | 52952ba starbase-cloak c73f692363da | Inconclusive | WITHDRAWN, closes nothing: Beta never hit Alpha (shields 100 throughout, no contributor in any score message), so no damage by anybody was there to score |
| 2026-12-28 | contribdies | contribdies 1 ca6d7e57 | 52952ba starbase-cloak c73f692363da | Inconclusive | WITHDRAWN, closes nothing: Beta never hit Alpha (shields 100 throughout, no contributor in any score message), so no damage by anybody was there to score |
| 2026-12-28 | contribleaves | contribleaves 1 d0887051 | 52952ba starbase-cloak c73f692363da | Inconclusive | WITHDRAWN, closes nothing: Beta never hit Alpha (shields 100 throughout, no contributor in any score message), so no damage by anybody was there to score |
| 2026-12-28 | contribdies | contribdies 1 ca6d7e57 | 52952ba starbase-cloak c73f692363da | Inconclusive | WITHDRAWN, closes nothing: Beta never hit Alpha (shields 100 throughout, no contributor in any score message), so no damage by anybody was there to score |
| 2026-12-28 | contribleaves | contribleaves 1 d0887051 | 52952ba starbase-cloak c73f692363da | Inconclusive | WITHDRAWN, closes nothing: Beta never hit Alpha (shields 100 throughout, no contributor in any score message), so no damage by anybody was there to score |
| 2026-12-28 | contribdies | contribdies 1 ca6d7e57 | 52952ba starbase-cloak c73f692363da | Inconclusive | WITHDRAWN, closes nothing: Beta never hit Alpha (shields 100 throughout, no contributor in any score message), so no damage by anybody was there to score |
| 2026-12-28 | contribleaves-4x | contribleaves 2 e558f7c1 | cbeb244 leaver-wreck 9201df1490ad | Inconclusive | 4x undrawn: the leaver is credited under its number on both |
| 2026-12-28 | contribleaves-4x | contribleaves 2 e558f7c1 | cbeb244 leaver-wreck 9201df1490ad | Inconclusive | 4x undrawn: the leaver is credited under its number on both |
| 2026-12-28 | contribleaves-4x | contribleaves 2 e558f7c1 | cbeb244 leaver-wreck 9201df1490ad | Inconclusive | 4x undrawn: the leaver is credited under its number on both |
| 2026-12-28 | damager-leaves-fixed | contribleaves 2 e558f7c1 | e0e4c86 leaver-credit 707011c15474 | Inconclusive | fast: with the fix (branch fix/leaver-credit) ours credits the one who left too (111-116) |
| 2026-12-28 | damager-leaves-before-fix | contribleaves 2 e558f7c1 | d2df0ab next2 6a8d48da74b1 | Inconclusive | fast: DIFFERENT: the damager leaves, then the victim dies: the original credits them (80-115), ours nobody |
| 2026-12-28 | damager-dies | contribdies 2 2e3a3b07 | d2df0ab next2 6a8d48da74b1 | Inconclusive | fast: the damager dies first, then the victim: the damager is credited the same on both (about 112) |
| 2026-12-28 | damager-leaves-fixed | contribleaves 2 e558f7c1 | e0e4c86 leaver-credit 707011c15474 | Inconclusive | fast: with the fix (branch fix/leaver-credit) ours credits the one who left too (111-116) |
| 2026-12-28 | damager-leaves-before-fix | contribleaves 2 e558f7c1 | d2df0ab next2 6a8d48da74b1 | Inconclusive | fast: DIFFERENT: the damager leaves, then the victim dies: the original credits them (80-115), ours nobody |
| 2026-12-28 | damager-dies | contribdies 2 2e3a3b07 | d2df0ab next2 6a8d48da74b1 | Inconclusive | fast: the damager dies first, then the victim: the damager is credited the same on both (about 112) |
| 2026-12-28 | damager-leaves-fixed | contribleaves 2 e558f7c1 | e0e4c86 leaver-credit 707011c15474 | Inconclusive | fast: with the fix (branch fix/leaver-credit) ours credits the one who left too (111-116) |
| 2026-12-28 | damager-leaves-before-fix | contribleaves 2 e558f7c1 | d2df0ab next2 6a8d48da74b1 | Inconclusive | fast: DIFFERENT: the damager leaves, then the victim dies: the original credits them (80-115), ours nobody |
| 2026-12-28 | damager-dies | contribdies 2 2e3a3b07 | d2df0ab next2 6a8d48da74b1 | Inconclusive | fast: the damager dies first, then the victim: the damager is credited the same on both (about 112) |
| 2026-12-28 | damager-leaves-fixed | contribleaves 2 e558f7c1 | e0e4c86 leaver-credit 707011c15474 | Inconclusive | drawn: with the fix (branch fix/leaver-credit) ours credits the one who left too (111-116) |
| 2026-12-28 | damager-leaves-before-fix | contribleaves 2 e558f7c1 | d2df0ab next2 6a8d48da74b1 | Inconclusive | drawn: DIFFERENT: the damager leaves, then the victim dies: the original credits them (80-115), ours nobody |
| 2026-12-28 | damager-dies | contribdies 2 2e3a3b07 | d2df0ab next2 6a8d48da74b1 | Inconclusive | drawn: the damager dies first, then the victim: the damager is credited the same on both (about 112) |
| 2026-12-28 | damager-leaves-fixed | contribleaves 2 e558f7c1 | e0e4c86 leaver-credit 707011c15474 | Inconclusive | drawn: with the fix (branch fix/leaver-credit) ours credits the one who left too (111-116) |
| 2026-12-28 | damager-leaves-before-fix | contribleaves 2 e558f7c1 | d2df0ab next2 6a8d48da74b1 | Inconclusive | drawn: DIFFERENT: the damager leaves, then the victim dies: the original credits them (80-115), ours nobody |
| 2026-12-28 | damager-dies | contribdies 2 2e3a3b07 | d2df0ab next2 6a8d48da74b1 | Inconclusive | drawn: the damager dies first, then the victim: the damager is credited the same on both (about 112) |
| 2026-12-28 | damager-leaves-fixed | contribleaves 2 e558f7c1 | e0e4c86 leaver-credit 707011c15474 | Inconclusive | drawn: with the fix (branch fix/leaver-credit) ours credits the one who left too (111-116) |
| 2026-12-28 | damager-leaves-before-fix | contribleaves 2 e558f7c1 | d2df0ab next2 6a8d48da74b1 | Inconclusive | drawn: DIFFERENT: the damager leaves, then the victim dies: the original credits them (80-115), ours nobody |
| 2026-12-28 | damager-dies | contribdies 2 2e3a3b07 | d2df0ab next2 6a8d48da74b1 | Inconclusive | drawn: the damager dies first, then the victim: the damager is credited the same on both (about 112) |
