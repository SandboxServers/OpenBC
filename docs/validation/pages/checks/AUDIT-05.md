# AUDIT-05: Every place a dedicated server can reach was read twice and has a check or a proof; two new checks came of it.

[All checks](../README.md) > [Coverage reconciliation](../categories/coverage-reconciliation.md) > AUDIT-05

> [!WARNING]
> **To renew, not final.** This check is shown another way, but we can't confirm it on the current build.

**How it is known:** By audit of sources or records.

## What is checked

**Do:** Follow the paths the source index left open: callees, event registrations, role guards and timers of each relevant function

**It passes when:** Every reachable dedicated branch links to a case or new ID. Record proof for local, unreachable or duplicate paths

## Proof

Shown by `audit`: audit-05.md with audit-05-code.csv and audit-05-scripts.csv: every place read twice blind, differences settled from source, one blind 40 of each; callees one level

Split from AUDIT-01 on 2026-12-28, whose inventory is done 2 January: 1,008 places read twice, blind; 115 differences settled from source; a last blind 40 agrees on 39. No pause in multiplayer had no check: HOST-14 added. The server machine's own music and sound (17 places) counts as local to that machine, since nobody in a game can see or hear it: no check; the owner may object. Still open: whether the index behind the tables covers every source file (callees were followed one level). The scripts multiplayer loads were indexed after that (503 places, lifecycle), second reading to come: the client's bad-connection notice had no check (NET-15 added); switching collisions in a match belongs to RX-COLLISION_ENABLED; music on the server machine is local, as the sound is. 2 January: scripts settled (42 differences) and sampled (2 of 40 differ). Closed on audit-05.md; callees one level only.

**Test or tool:** docs/protocol/protocol-reference.md
