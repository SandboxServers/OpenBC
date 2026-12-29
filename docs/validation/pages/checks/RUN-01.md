# RUN-01: Cold boot to first kill. Discover with stock UI, join two stock clients, choose ships, move, talk, fire, die and return

[All checks](../README.md) > [Full match acceptance](../categories/full-match-acceptance.md) > RUN-01

> [!WARNING]
> **Open. This is not final.** Not looked at yet. What follows is the proof so far.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Cold boot to first kill. Discover with stock UI, join two stock clients, choose ships, move, talk, fire, die and return

**It passes when:** Both can play without assisted clock or manual server action. Compare every visible transition and score

## Proof

None yet.

**Test or tool:** docs/guides/staged-fights.md

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-d1-match"></a>d1-match<br><a id="run-d2-match"></a>d2-match<br><a id="run-d3-match"></a>d3-match | 2026-12-27 |  | match 1 62818460 | original 1.1 dedicated server | 1b76482 (bin28) | Different | 26 steps, the first that differs is 'do attack until Beta'. The ram costs more than on the original, so Beta dies later. Flown before contact by the original's method |
| <a id="run-b1-match"></a>b1-match<br><a id="run-b2-match"></a>b2-match<br><a id="run-b3-match"></a>b3-match | 2026-12-27 |  | match 1 62818460 | original 1.1 dedicated server | 884d789 (bin27) | Different | 26 steps, the first that differs is 'do attack until Beta'. All events as on the original. The ram is about 10 % harder, so Beta spins further and dies some 45 s later, with more points for the kill |
