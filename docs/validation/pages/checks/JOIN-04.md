# JOIN-04: Three equal names are told apart as the original does it, with graphics.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-04

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but we can't confirm it on the current build.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Join three identical names, preoccupied suffix and mixed case

**It passes when:** Compare chosen unique names, rename indicator, returned string and score ownership

## Proof

**Undrawn, not proven the same as drawn:** 3 of the 12 runs listed here flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

test_world_convergence: Rook, rook, Rook become Rook, rook1, Rook2, the rule of the reference. Original clients: fights-m1-names, three pairs of each of two sets (tools/stock_roster.py --names): Rook, rook, ROOK become Rook, rook1, ROOK2 and Rook1, Rook, rook become Rook1, Rook, rook2 on both servers; every client is told the same names in the same order, and the browser is answered the same. 2026-12-29, farm (m0-checks m0r1 to m0r3, on 53602b3): Rook, Rook, rook become Rook, Rook1, rook2; the third destroys itself and every one of the three is told the death on the line of rook2, alike in all six. Only a death was scored; a renamed player's kill was not. Reopened 30 December: the three pairs of one build (Rook,Rook,rook) flew undrawn (unproven) and the older drawn pairs are of single kinds; 2 drawn pairs are missing. 30 December: three drawn pairs on 32c00b3e, Rook, Rook1, rook2 and the same score rows (laptop-drawn).

**Note:** Prior c483f14 duplicate names

**Test or tool:** tests/test_join_flow.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-dl-names1"></a>dl-names1<br><a id="run-dl-names2"></a>dl-names2<br><a id="run-dl-names3"></a>dl-names3 | 2026-12-30 | Rook, Rook, rook; the third destroys itself; score table as each is told it |  | original 1.1 dedicated server 81d884e1922c | 32c00b3e | Matched | Rook, Rook1, rook2; the death is counted on the line of rook2; all three are told the same |
| <a id="run-m0r1-names"></a>m0r1-names<br><a id="run-m0r2-names"></a>m0r2-names<br><a id="run-m0r3-names"></a>m0r3-names | 2026-12-29 | Rook, Rook, rook; the third destroys itself; score table as each is told it |  | original 1.1 dedicated server 81d884e1922c | 53602b3 | Matched | Rook, Rook1, rook2; the death is counted on the line of rook2; all three are told the same |
| <a id="run-names-s1"></a>names-s1<br><a id="run-names-s2"></a>names-s2<br><a id="run-names-s3"></a>names-s3 | 2026-12-28 | Rook1,Rook,rook |  | original 1.1 dedicated server 81d884e1922c | work/m1-host name fix (likely f54abe2) | Matched | the same names, numbers and order, and the same browser answer |
| <a id="run-names-m1"></a>names-m1<br><a id="run-names-m2"></a>names-m2<br><a id="run-names-m3"></a>names-m3 | 2026-12-28 | Rook,rook,ROOK |  | original 1.1 dedicated server 81d884e1922c | work/m1-host name fix (likely f54abe2) | Matched | the same names, numbers and order, and the same browser answer |
