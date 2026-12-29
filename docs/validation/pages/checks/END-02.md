# END-02: Deaths by torpedo, phaser and a leaving player's wreck now match. Death by the environment is checked elsewhere.

[All checks](../README.md) > [Death, scoring and next round](../categories/death-scoring-and-next-round.md) > END-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Kill by each weapon, critical system, collision, self-destruct and environmental hit

**It passes when:** Track lethal event through explosion, debris, hulk removal, kill feed and return

## Proof

The original leaves no hulk or wreck in multiplayer (DamageableObject.cpp#L1108) Torpedoes alone: nine pairs, three drawn, three undrawn, three at 4x (killtorpedo 2, read from the wire): same kill, death and points. Self-destruct and ramming are covered elsewhere (END-06, END-05). Not yet: critical system, environment, the wreck and return timed. Phasers alone: six pairs (killphaser 3: one drawn, three undrawn, two at 4x), same kill and points; in three further flights of 18 the phasers did not finish in time, on either server. A leaver's wreck: the original goes on sending its health for as long as it burns (every 0.1 s in 24 stock flights with packets, 5 to 14 s); ours stopped, so the other screen kept its hull. Fixed (fix/leaver-wreck cbeb244): five leave and rejoin scenes, three pairs each, alike. Death by a critical system: the same systems at zero at death in 17 pairs of kills (gi-, gk-). Environmental hit: CONTACT-05. Caveat (M0, 2026-12-28): the lab's clients join again with the same connect key, a real player with a new one, so results on rejoining are not yet proof of real play.

**Test or tool:** tests/test_networked_battle.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | leavers-wreck-takeoverfull | takeoverfull 1 e06f1df1 | cbeb244 leaver-wreck 9201df1490ad | Inconclusive | A leaver's wreck on the other screen: zero hull and the main systems at zero on both (undrawn) |
| 2026-12-28 | leavers-wreck-takeoverfull | takeoverfull 1 e06f1df1 | cbeb244 leaver-wreck 9201df1490ad | Inconclusive | A leaver's wreck on the other screen: zero hull and the main systems at zero on both (undrawn) |
| 2026-12-28 | leavers-wreck-takeoverfull | takeoverfull 1 e06f1df1 | cbeb244 leaver-wreck 9201df1490ad | Inconclusive | A leaver's wreck on the other screen: zero hull and the main systems at zero on both (undrawn) |
| 2026-12-28 | leavers-wreck-takeoverfire | takeoverfire 1 6d35884d | cbeb244 leaver-wreck 9201df1490ad | Inconclusive | A leaver's wreck on the other screen: zero hull and the main systems at zero on both (undrawn) |
| 2026-12-28 | leavers-wreck-takeoverfire | takeoverfire 1 6d35884d | cbeb244 leaver-wreck 9201df1490ad | Inconclusive | A leaver's wreck on the other screen: zero hull and the main systems at zero on both (undrawn) |
| 2026-12-28 | leavers-wreck-takeoverfire | takeoverfire 1 6d35884d | cbeb244 leaver-wreck 9201df1490ad | Inconclusive | A leaver's wreck on the other screen: zero hull and the main systems at zero on both (undrawn) |
| 2026-12-28 | leavers-wreck-takeover | takeover 1 fa8424be | cbeb244 leaver-wreck 9201df1490ad | Inconclusive | A leaver's wreck on the other screen: zero hull and the main systems at zero on both (undrawn) |
| 2026-12-28 | leavers-wreck-takeover | takeover 1 fa8424be | cbeb244 leaver-wreck 9201df1490ad | Inconclusive | A leaver's wreck on the other screen: zero hull and the main systems at zero on both (undrawn) |
| 2026-12-28 | leavers-wreck-takeover | takeover 1 fa8424be | cbeb244 leaver-wreck 9201df1490ad | Inconclusive | A leaver's wreck on the other screen: zero hull and the main systems at zero on both (undrawn) |
| 2026-12-28 | leavers-wreck-leaving | leaving 1 1baad916 | cbeb244 leaver-wreck 9201df1490ad | Inconclusive | A leaver's wreck on the other screen: zero hull and the main systems at zero on both (undrawn) |
| 2026-12-28 | leavers-wreck-leaving | leaving 1 1baad916 | cbeb244 leaver-wreck 9201df1490ad | Inconclusive | A leaver's wreck on the other screen: zero hull and the main systems at zero on both (undrawn) |
| 2026-12-28 | leavers-wreck-leaving | leaving 1 1baad916 | cbeb244 leaver-wreck 9201df1490ad | Inconclusive | A leaver's wreck on the other screen: zero hull and the main systems at zero on both (undrawn) |
| 2026-12-28 | leavers-wreck-contribleaves | contribleaves 2 e558f7c1 | cbeb244 leaver-wreck 9201df1490ad | Inconclusive | A leaver's wreck on the other screen: zero hull and the main systems at zero on both (undrawn) |
| 2026-12-28 | leavers-wreck-contribleaves | contribleaves 2 e558f7c1 | cbeb244 leaver-wreck 9201df1490ad | Inconclusive | A leaver's wreck on the other screen: zero hull and the main systems at zero on both (undrawn) |
| 2026-12-28 | leavers-wreck-contribleaves | contribleaves 2 e558f7c1 | cbeb244 leaver-wreck 9201df1490ad | Inconclusive | A leaver's wreck on the other screen: zero hull and the main systems at zero on both (undrawn) |
| 2026-12-28 | killed-by-torpedoes | killtorpedo 2 fba2c63b | a461862 leaver-credit 707011c15474 | Inconclusive | undrawn: a kill by torpedoes alone: the same score message (a kill, a death, about 406 points, or about 1014 when a system is lost, on both) |
| 2026-12-28 | killed-by-torpedoes | killtorpedo 2 fba2c63b | a461862 leaver-credit 707011c15474 | Inconclusive | undrawn: a kill by torpedoes alone: the same score message (a kill, a death, about 406 points, or about 1014 when a system is lost, on both) |
| 2026-12-28 | killed-by-torpedoes | killtorpedo 2 fba2c63b | a461862 leaver-credit 707011c15474 | Inconclusive | undrawn: a kill by torpedoes alone: the same score message (a kill, a death, about 406 points, or about 1014 when a system is lost, on both) |
| 2026-12-28 | killed-by-phasers | killphaser 3 ff5497a0 | 46ff965 leaver-credit 707011c15474 | Inconclusive | undrawn: a kill by phasers alone: the same score message (a kill, a death, 435 to 449 points on both) |
| 2026-12-28 | killed-by-phasers | killphaser 3 ff5497a0 | 46ff965 leaver-credit 707011c15474 | Inconclusive | undrawn: a kill by phasers alone: the same score message (a kill, a death, 435 to 449 points on both) |
| 2026-12-28 | killed-by-phasers | killphaser 3 ff5497a0 | 46ff965 leaver-credit 707011c15474 | Inconclusive | undrawn: a kill by phasers alone: the same score message (a kill, a death, 435 to 449 points on both) |
| 2026-12-28 | killed-by-phasers | killphaser 3 ff5497a0 | 46ff965 leaver-credit 707011c15474 | Inconclusive | fast: a kill by phasers alone: the same score message (a kill, a death, 435 to 449 points on both) |
| 2026-12-28 | killed-by-phasers | killphaser 3 ff5497a0 | 46ff965 leaver-credit 707011c15474 | Inconclusive | fast: a kill by phasers alone: the same score message (a kill, a death, 435 to 449 points on both) |
| 2026-12-28 | killed-by-phasers | killphaser 3 ff5497a0 | 46ff965 leaver-credit 707011c15474 | Inconclusive | drawn: a kill by phasers alone: the same score message (a kill, a death, 435 to 449 points on both) |
| 2026-12-28 | killed-by-torpedoes | killtorpedo 2 fba2c63b | a461862 leaver-credit 707011c15474 | Inconclusive | fast: a kill by torpedoes alone: the same score message (a kill, a death, about 406 points, or about 1014 when a system is lost, on both) |
| 2026-12-28 | killed-by-torpedoes | killtorpedo 2 fba2c63b | a461862 leaver-credit 707011c15474 | Inconclusive | fast: a kill by torpedoes alone: the same score message (a kill, a death, about 406 points, or about 1014 when a system is lost, on both) |
| 2026-12-28 | killed-by-torpedoes | killtorpedo 2 fba2c63b | a461862 leaver-credit 707011c15474 | Inconclusive | fast: a kill by torpedoes alone: the same score message (a kill, a death, about 406 points, or about 1014 when a system is lost, on both) |
| 2026-12-28 | killed-by-torpedoes | killtorpedo 2 fba2c63b | a461862 leaver-credit 707011c15474 | Inconclusive | drawn: a kill by torpedoes alone: the same score message (a kill, a death, about 406 points, or about 1014 when a system is lost, on both) |
| 2026-12-28 | killed-by-torpedoes | killtorpedo 2 fba2c63b | a461862 leaver-credit 707011c15474 | Inconclusive | drawn: a kill by torpedoes alone: the same score message (a kill, a death, about 406 points, or about 1014 when a system is lost, on both) |
| 2026-12-28 | killed-by-torpedoes | killtorpedo 2 fba2c63b | a461862 leaver-credit 707011c15474 | Inconclusive | drawn: a kill by torpedoes alone: the same score message (a kill, a death, about 406 points, or about 1014 when a system is lost, on both) |
