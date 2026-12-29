# JOIN-04: Players with the same name are renamed as on the original. Whose score line a renamed player gets after a round is not checked.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Join three identical names, preoccupied suffix and mixed case

**It passes when:** Compare chosen unique names, rename indicator, returned string and score ownership

## Proof

test_world_convergence: Rook, rook, Rook become Rook, rook1, Rook2, the rule of the reference. Original clients: fights-m1-names, three pairs of each of two sets (tools/stock_roster.py --names): Rook, rook, ROOK become Rook, rook1, ROOK2 and Rook1, Rook, rook become Rook1, Rook, rook2 on both servers; every client is told the same names in the same order, and the browser is answered the same. Not done: whose score row a renamed player has after a round

**Note:** Prior c483f14 duplicate names

**Test or tool:** tests/test_join_flow.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | Rook1,Rook,rook |  | work/m1-host name fix (likely f54abe2) | Matched | the same names, numbers and order, and the same browser answer |
| 2026-12-28 | Rook1,Rook,rook |  | work/m1-host name fix (likely f54abe2) | Matched | the same names, numbers and order, and the same browser answer |
| 2026-12-28 | Rook1,Rook,rook |  | work/m1-host name fix (likely f54abe2) | Matched | the same names, numbers and order, and the same browser answer |
| 2026-12-28 | Rook,rook,ROOK |  | work/m1-host name fix (likely f54abe2) | Matched | the same names, numbers and order, and the same browser answer |
| 2026-12-28 | Rook,rook,ROOK |  | work/m1-host name fix (likely f54abe2) | Matched | the same names, numbers and order, and the same browser answer |
| 2026-12-28 | Rook,rook,ROOK |  | work/m1-host name fix (likely f54abe2) | Matched | the same names, numbers and order, and the same browser answer |
