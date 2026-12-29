# JOIN-04: Players with the same name are renamed as on the original. Whose score line a renamed player gets after a round is not checked.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Join three identical names, preoccupied suffix and mixed case

**It passes when:** Compare chosen unique names, rename indicator, returned string and score ownership

## Proof

test_world_convergence: Rook, rook, Rook become Rook, rook1, Rook2, the rule of the reference. Original clients: fights-m1-names, three pairs of each of two sets (tools/stock_roster.py --names): Rook, rook, ROOK become Rook, rook1, ROOK2 and Rook1, Rook, rook become Rook1, Rook, rook2 on both servers; every client is told the same names in the same order, and the browser is answered the same. Not done: whose score row a renamed player has after a round

**Note:** Prior c483f14 duplicate names

**Test or tool:** tests/test_join_flow.c

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-names-s1"></a>names-s1<br><a id="run-names-s2"></a>names-s2<br><a id="run-names-s3"></a>names-s3 | 2026-12-28 | Rook1,Rook,rook |  | original 1.1 dedicated server 81d884e1922c | work/m1-host name fix (likely f54abe2) | Matched | the same names, numbers and order, and the same browser answer |
| <a id="run-names-m1"></a>names-m1<br><a id="run-names-m2"></a>names-m2<br><a id="run-names-m3"></a>names-m3 | 2026-12-28 | Rook,rook,ROOK |  | original 1.1 dedicated server 81d884e1922c | work/m1-host name fix (likely f54abe2) | Matched | the same names, numbers and order, and the same browser answer |
