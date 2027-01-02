# AUDIT-05: Every place read twice; two behaviours without a check and the callees are left.

[All checks](../README.md) > [Coverage reconciliation](../categories/coverage-reconciliation.md) > AUDIT-05

> [!WARNING]
> **Open. This is not final.** Not looked at yet. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Follow the paths the source index left open: callees, event registrations, role guards and timers of each relevant function

**It passes when:** Every reachable dedicated branch links to a case or new ID. Record proof for local, unreachable or duplicate paths

## Proof

Split from AUDIT-01 on 2026-12-28, whose inventory is done 2 January: 1,008 places read twice, blind; 115 differences settled from source; a last blind 40 agrees on 39. Still open: checks for the two behaviours found without one (no pause in multiplayer; the server machine's own sound), and callees were followed only one level.

**Test or tool:** docs/protocol/protocol-reference.md
