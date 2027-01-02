# AUDIT-05: Every place read twice and settled; the coverage of the source index is left to show.

[All checks](../README.md) > [Coverage reconciliation](../categories/coverage-reconciliation.md) > AUDIT-05

> [!WARNING]
> **Open. This is not final.** Not looked at yet. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Follow the paths the source index left open: callees, event registrations, role guards and timers of each relevant function

**It passes when:** Every reachable dedicated branch links to a case or new ID. Record proof for local, unreachable or duplicate paths

## Proof

Split from AUDIT-01 on 2026-12-28, whose inventory is done 2 January: 1,008 places read twice, blind; 115 differences settled from source; a last blind 40 agrees on 39. No pause in multiplayer had no check: HOST-14 added. The server machine's own music and sound (17 places) counts as local to that machine, since nobody in a game can see or hear it: no check; the owner may object. Still open: whether the index behind the tables covers every source file (callees were followed one level). The scripts multiplayer loads were indexed after that (503 places, lifecycle), second reading to come: the client's bad-connection notice had no check (NET-15 added); switching collisions in a match belongs to RX-COLLISION_ENABLED; music on the server machine is local, as the sound is.

**Test or tool:** docs/protocol/protocol-reference.md
