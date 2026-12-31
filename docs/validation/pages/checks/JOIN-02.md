# JOIN-02: Races for the last seat end as on the original, with graphics.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-02

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but we can't confirm it on the current build.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Race two joins for last seat, abandon one halfway, then refill

**It passes when:** Compare slot reservation, release timing and roster under duplicate arrival

## Proof

**Undrawn, not proven the same as drawn:** 15 of the 26 runs listed here flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Two seats, one taken (tools/stock_seats.py), three pairs of each: two clients started at once for the last seat (r1, r4, r5) - one gets it, the other is told Too many players, on both. A client ended as soon as its connect was answered (h2, h3, h4) still holds the seat 5 s later and no longer a minute later, on both; what the ended client had itself said was not captured, the statements rest on the next client and the browser. Pairs h1, r2 and r3 are withdrawn (two games in one folder), and with r2 the triple browser entry once reported. Not measured: the second after which the seat comes free, and the same connect arriving twice. fights-m1-seats, fights-m1-seats2 2026-12-29, farm (m0-checks, on 53602b3): three pairs each: at 10 and 20 s the seat is refused and listed, at 30 s refused though no longer listed, at 45 s taken; the same connect arriving twice behaves alike. m0a2 at 30 s does not count (the client was fully in), leaving two pairs there. Reopened 30 December: only 2 matching pairs of one kind were drawn, the rest flew undrawn (unproven); 1 drawn pair is missing. 30 December: drawn on 32c00b3e, three pairs of the race, one of the abandoned join and one of the double connect, all as the original (laptop-drawn).

**Test or tool:** tests/test_join_flow.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-dl-twice"></a>dl-twice | 2026-12-30 | the same connect twice |  | original 1.1 dedicated server 81d884e1922c | 32c00b3e | Matched | Beta quits and Gamma takes the seat |
| <a id="run-dl-race1"></a>dl-race1<br><a id="run-dl-race2"></a>dl-race2<br><a id="run-dl-race3"></a>dl-race3 | 2026-12-30 | two at once for the last seat |  | original 1.1 dedicated server 81d884e1922c | 32c00b3e | Matched | one gets the last seat, the other is told Too many players |
| <a id="run-dl-halfway"></a>dl-halfway | 2026-12-30 | one vanishes at the connect answer |  | original 1.1 dedicated server 81d884e1922c | 32c00b3e | Matched | the seat is still held 5 s later and free a minute later |
| <a id="run-m0a1-twice"></a>m0a1-twice<br><a id="run-m0a2-twice"></a>m0a2-twice<br><a id="run-m0a3-twice"></a>m0a3-twice | 2026-12-29 | the same connect twice |  | original 1.1 dedicated server 81d884e1922c | 53602b3 | Matched | Beta quits and Gamma takes the seat |
| <a id="run-m0a1-halfway45"></a>m0a1-halfway45<br><a id="run-m0a2-halfway45"></a>m0a2-halfway45<br><a id="run-m0a3-halfway45"></a>m0a3-halfway45 | 2026-12-29 | one vanishes at the connect answer, next 45 s later |  | original 1.1 dedicated server 81d884e1922c | 53602b3 | Matched | 45 s later the seat is taken |
| <a id="run-m0a1-halfway30"></a>m0a1-halfway30<br><a id="run-m0a3-halfway30"></a>m0a3-halfway30 | 2026-12-29 | one vanishes at the connect answer, next 30 s later |  | original 1.1 dedicated server 81d884e1922c | 53602b3 | Matched | 30 s later the list has one player but the seat is still refused |
| <a id="run-m0a3-halfway20"></a>m0a3-halfway20 | 2026-12-29 | one vanishes at the connect answer, next 20 s later |  | original 1.1 dedicated server 81d884e1922c | 53602b3 | Matched | the seat is refused and still listed 20 s later (the original: the second flight, the first one spoiled) |
| <a id="run-m0a1-halfway10"></a>m0a1-halfway10<br><a id="run-m0a2-halfway10"></a>m0a2-halfway10<br><a id="run-m0a3-halfway10"></a>m0a3-halfway10 | 2026-12-29 | one vanishes at the connect answer, next 10 s later |  | original 1.1 dedicated server 81d884e1922c | 53602b3 | Matched | the seat is refused and still listed 10 s later |
| <a id="run-m0a2-halfway30"></a>m0a2-halfway30 | 2026-12-29 | one vanishes at the connect answer, next 30 s later |  | original 1.1 dedicated server 81d884e1922c | 53602b3 | Inconclusive | the original's run does not count: the second client was fully in before its program ended |
| <a id="run-m0a1-halfway20"></a>m0a1-halfway20<br><a id="run-m0a2-halfway20"></a>m0a2-halfway20 | 2026-12-29 | one vanishes at the connect answer, next 20 s later |  | original 1.1 dedicated server 81d884e1922c | 53602b3 | Matched | the seat is refused and still listed 20 s later |
| <a id="run-seats2-r4"></a>seats2-r4<br><a id="run-seats2-r5"></a>seats2-r5 | 2026-12-28 | two at once for the last seat |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, a3e0e1a | Matched | one of the two gets the seat, the other is told "Disconnected: Too many players." |
| <a id="run-seats2-h4"></a>seats2-h4 | 2026-12-28 | one vanishes at the connect answer |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, a3e0e1a | Matched | the seat is held 5 s later and free a minute later |
| <a id="run-seats-r1"></a>seats-r1 | 2026-12-28 | two at once for the last seat |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, quiet line (likely e36f1a2) | Matched | one of the two gets the seat, the other is told "Disconnected: Too many players." |
| <a id="run-seats-h2"></a>seats-h2<br><a id="run-seats-h3"></a>seats-h3 | 2026-12-28 | one vanishes at the connect answer |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, quiet line (likely e36f1a2) | Matched | the seat is still taken 5 s later (Too many players) and free a minute later |
