# END-06: Credit for an attacker who dies or leaves first now matches. Changing team or ship first is not tried.

[All checks](../README.md) > [Death, scoring and next round](../categories/death-scoring-and-next-round.md) > END-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Contributor leaves, switches team, changes ship or dies before victim

**It passes when:** Compare retained credit, player numbers, score restoration and next life ledger reset

## Proof

**Undrawn, not proven the same as drawn:** 15 of the 36 runs listed here (scene contribleaves) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Version 2 of contribdies and contribleaves, nine pairs each (three drawn, three undrawn, three at 4x; read from the wire). Damager dies first: same credit. Damager leaves first: the original credits them when the victim dies, ours did not; fixed on fix/leaver-credit and flown again, nine of nine. The version 1 pairs stay withdrawn. Not tried: changing team or ship first, team scores of one who left, a damager who returns before the death. contribleaves at 4x (limit 1250 ms): three pairs the same; a fourth is left out, the original's server halted 1383 ms.

**Test or tool:** tests/test_networked_battle.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-undrawn1-damager-leaves-fixed"></a>undrawn1-damager-leaves-fixed<br><a id="run-undrawn2-damager-leaves-fixed"></a>undrawn2-damager-leaves-fixed<br><a id="run-undrawn3-damager-leaves-fixed"></a>undrawn3-damager-leaves-fixed | 2026-12-28 | damager-leaves-fixed | contribleaves 2 e558f7c1 | 81d884e1922c | e0e4c86 leaver-credit 707011c15474 | Inconclusive | undrawn: with the fix (branch fix/leaver-credit) ours credits the one who left too (111-116) |
| <a id="run-undrawn1-damager-leaves-before-fix"></a>undrawn1-damager-leaves-before-fix<br><a id="run-undrawn2-damager-leaves-before-fix"></a>undrawn2-damager-leaves-before-fix<br><a id="run-undrawn3-damager-leaves-before-fix"></a>undrawn3-damager-leaves-before-fix | 2026-12-28 | damager-leaves-before-fix | contribleaves 2 e558f7c1 | 81d884e1922c | d2df0ab next2 6a8d48da74b1 | Inconclusive | undrawn: DIFFERENT: the damager leaves, then the victim dies: the original credits them (80-115), ours nobody |
| <a id="run-undrawn1-damager-dies"></a>undrawn1-damager-dies<br><a id="run-undrawn2-damager-dies"></a>undrawn2-damager-dies<br><a id="run-undrawn3-damager-dies"></a>undrawn3-damager-dies | 2026-12-28 | damager-dies | contribdies 2 2e3a3b07 | 81d884e1922c | d2df0ab next2 6a8d48da74b1 | Inconclusive | undrawn: the damager dies first, then the victim: the damager is credited the same on both (about 112) |
| <a id="run-sa-contribleaves"></a>sa-contribleaves<br><a id="run-sb-contribleaves"></a>sb-contribleaves<br><a id="run-sc-contribleaves"></a>sc-contribleaves | 2026-12-28 | contribleaves | contribleaves 1 d0887051 | 81d884e1922c | 52952ba starbase-cloak c73f692363da | Inconclusive | WITHDRAWN, closes nothing: Beta never hit Alpha (shields 100 throughout, no contributor in any score message), so no damage by anybody was there to score |
| <a id="run-sa-contribdies"></a>sa-contribdies<br><a id="run-sb-contribdies"></a>sb-contribdies<br><a id="run-sc-contribdies"></a>sc-contribdies | 2026-12-28 | contribdies | contribdies 1 ca6d7e57 | 81d884e1922c | 52952ba starbase-cloak c73f692363da | Inconclusive | WITHDRAWN, closes nothing: Beta never hit Alpha (shields 100 throughout, no contributor in any score message), so no damage by anybody was there to score |
| <a id="run-leaves4x1-contribleaves-4x"></a>leaves4x1-contribleaves-4x<br><a id="run-leaves4x2-contribleaves-4x"></a>leaves4x2-contribleaves-4x<br><a id="run-leaves4x3-contribleaves-4x"></a>leaves4x3-contribleaves-4x | 2026-12-28 | contribleaves-4x | contribleaves 2 e558f7c1 | 81d884e1922c | cbeb244 leaver-wreck 9201df1490ad | Inconclusive | 4x undrawn: the leaver is credited under its number on both |
| <a id="run-fast1-damager-leaves-fixed"></a>fast1-damager-leaves-fixed<br><a id="run-fast2-damager-leaves-fixed"></a>fast2-damager-leaves-fixed<br><a id="run-fast3-damager-leaves-fixed"></a>fast3-damager-leaves-fixed | 2026-12-28 | damager-leaves-fixed | contribleaves 2 e558f7c1 | 81d884e1922c | e0e4c86 leaver-credit 707011c15474 | Inconclusive | fast: with the fix (branch fix/leaver-credit) ours credits the one who left too (111-116) |
| <a id="run-fast1-damager-leaves-before-fix"></a>fast1-damager-leaves-before-fix<br><a id="run-fast2-damager-leaves-before-fix"></a>fast2-damager-leaves-before-fix<br><a id="run-fast3-damager-leaves-before-fix"></a>fast3-damager-leaves-before-fix | 2026-12-28 | damager-leaves-before-fix | contribleaves 2 e558f7c1 | 81d884e1922c | d2df0ab next2 6a8d48da74b1 | Inconclusive | fast: DIFFERENT: the damager leaves, then the victim dies: the original credits them (80-115), ours nobody |
| <a id="run-fast1-damager-dies"></a>fast1-damager-dies<br><a id="run-fast2-damager-dies"></a>fast2-damager-dies<br><a id="run-fast3-damager-dies"></a>fast3-damager-dies | 2026-12-28 | damager-dies | contribdies 2 2e3a3b07 | 81d884e1922c | d2df0ab next2 6a8d48da74b1 | Inconclusive | fast: the damager dies first, then the victim: the damager is credited the same on both (about 112) |
| <a id="run-drawn1-damager-leaves-fixed"></a>drawn1-damager-leaves-fixed<br><a id="run-drawn2-damager-leaves-fixed"></a>drawn2-damager-leaves-fixed<br><a id="run-drawn3-damager-leaves-fixed"></a>drawn3-damager-leaves-fixed | 2026-12-28 | damager-leaves-fixed | contribleaves 2 e558f7c1 | 81d884e1922c | e0e4c86 leaver-credit 707011c15474 | Inconclusive | drawn: with the fix (branch fix/leaver-credit) ours credits the one who left too (111-116) |
| <a id="run-drawn1-damager-leaves-before-fix"></a>drawn1-damager-leaves-before-fix<br><a id="run-drawn2-damager-leaves-before-fix"></a>drawn2-damager-leaves-before-fix<br><a id="run-drawn3-damager-leaves-before-fix"></a>drawn3-damager-leaves-before-fix | 2026-12-28 | damager-leaves-before-fix | contribleaves 2 e558f7c1 | 81d884e1922c | d2df0ab next2 6a8d48da74b1 | Inconclusive | drawn: DIFFERENT: the damager leaves, then the victim dies: the original credits them (80-115), ours nobody |
| <a id="run-drawn1-damager-dies"></a>drawn1-damager-dies<br><a id="run-drawn2-damager-dies"></a>drawn2-damager-dies<br><a id="run-drawn3-damager-dies"></a>drawn3-damager-dies | 2026-12-28 | damager-dies | contribdies 2 2e3a3b07 | 81d884e1922c | d2df0ab next2 6a8d48da74b1 | Inconclusive | drawn: the damager dies first, then the victim: the damager is credited the same on both (about 112) |
