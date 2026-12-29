# JOIN-02: Two players racing for the last seat, or one giving up halfway, behave alike. The exact time until the seat is free is not measured.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Race two joins for last seat, abandon one halfway, then refill

**It passes when:** Compare slot reservation, release timing and roster under duplicate arrival

## Proof

Two seats, one taken (tools/stock_seats.py), three pairs of each: two clients started at once for the last seat (r1, r4, r5) - one gets it, the other is told Too many players, on both. A client ended as soon as its connect was answered (h2, h3, h4) still holds the seat 5 s later and no longer a minute later, on both; what the ended client had itself said was not captured, the statements rest on the next client and the browser. Pairs h1, r2 and r3 are withdrawn (two games in one folder), and with r2 the triple browser entry once reported. Not measured: the second after which the seat comes free, and the same connect arriving twice. fights-m1-seats, fights-m1-seats2

**Test or tool:** tests/test_join_flow.c

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-seats2-r4"></a>seats2-r4<br><a id="run-seats2-r5"></a>seats2-r5 | 2026-12-28 | two at once for the last seat |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, a3e0e1a | Matched | one of the two gets the seat, the other is told "Disconnected: Too many players." |
| <a id="run-seats2-h4"></a>seats2-h4 | 2026-12-28 | one vanishes at the connect answer |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, a3e0e1a | Matched | the seat is held 5 s later and free a minute later |
| <a id="run-seats-r1"></a>seats-r1 | 2026-12-28 | two at once for the last seat |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, quiet line (likely e36f1a2) | Matched | one of the two gets the seat, the other is told "Disconnected: Too many players." |
| <a id="run-seats-h2"></a>seats-h2<br><a id="run-seats-h3"></a>seats-h3 | 2026-12-28 | one vanishes at the connect answer |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, quiet line (likely e36f1a2) | Matched | the seat is still taken 5 s later (Too many players) and free a minute later |
