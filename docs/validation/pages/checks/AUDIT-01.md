# AUDIT-01: Every function on the list from the original has been read and sorted.

[All checks](../README.md) > [Coverage reconciliation](../categories/coverage-reconciliation.md) > AUDIT-01

> [!NOTE]
> **Prefinal**: this check is shown another way, and the result still holds. It is ready for the next release, which makes it final.

**How it is known:** By audit of sources or records.

## What is checked

**Do:** Read every function of the source index and say what it is to a dedicated server

**It passes when:** Each function has a disposition with its proof, and each gap names a check. Following every branch is AUDIT-05

## Proof

Shown by `audit`: source-index.csv: all 1,598 functions of the reference have a disposition and a proof, and each of the 33 gaps names a check that exists. By function, not by every branch: that is AUDIT-05

All 1,598 functions read and given a disposition, 33 of them in gaps that are now checks. What is left of it is AUDIT-05

**Test or tool:** docs/protocol/protocol-reference.md
