# END-13: Points for kills match, including the original's own two different totals. Single kinds of scoring are not yet tried one by one.

[All checks](../README.md) > [Death, scoring and next round](../categories/death-scoring-and-next-round.md) > END-13

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Score one thing at a time: shields only, part through a shield, a system only, a destroyed system again, far too much damage, two attackers, damage repaired before the kill, own team, fractions, and a collision after shots

**It passes when:** Points after each hit agree with the original, not only the total for a kill

## Proof

The points are for the full damage of every hit, also for what a lost system had no health for, which hits again. With that, kills pay as on the original in three pairs of deaths and frags (a-). To do: the cases of this check one at a time. The original's points for one and the same kill fall in two groups some 250 apart (teams: 1439 to 1455 and 1628 to 1702). In eight runs with the host's hits written down (scene teamshits) the points are the hits' damage over ten, without the killing torpedo's 1400 in the low runs; in the high runs that torpedo hit a second time with what was left over and both counted. Ours was in the low group three times of three. The cause is which torpedo kills: a hit event counts while the ship lives, the explosion event is queued, so a ship that survives the first torpedo of the last pair adds the second and its overflow. Ours counts the same way; over teams runs ours was high in 2 of 9, the original in 7 of 20. Teams and mates v2 grade points by group (mates matched 6 of 6 pairs, g1 to g6) On 53602b3 (scene deaths, speed 4, 12 originals and 12 of ours): set judge DIFFERENT, 10 matched and 2 not, confirmed by a rule fixed before flying (superseded 29 Dec, see next). Not settled, needs an original from the same machine: our 12 runs were split over two machines, so neither has 12 of each, and the original itself comes out otherwise on some machines; a difference now counts only machine by machine. Open. Flown again on one machine (29 Dec, 06b76540, scene deaths 3, speed 1, undrawn, drawn clock starts, 12 originals and 12 of ours): set judge MATCHED, 10 matched and 2 inconclusive, none different and nothing different by how often. Speed 4, where the old set differed, was not flown again. One run: player 2 on 1666 points after the first kill (the original reaches it, 6 of 384 recordings at or above). The other: player 3 one death short, only one ship dying in the last ramming; originals do that 8 of 370 times, ours 16 of 298 over all builds (seen after looking, mixed builds: a lead, not a finding). The originals were flown new with the built clock helper: the earlier originals' helper cannot fly on the farm's seats.

**Finding:** checked

**Note:** Astra's review of 6683ce6

**Test or tool:** tests/test_combat_damage.c

**Fixed or seen in:** d751882

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-a3-frags"></a>a3-frags | 2026-12-27 |  | frags 1 812d0494 | original 1.1 dedicated server | d751882 (bin26) | Inconclusive | 9 steps. 11239 points when the round ends, 11181 to 11254 on the original; its spread is wider than the limit of 35 |
| <a id="run-a1-deaths"></a>a1-deaths<br><a id="run-a2-deaths"></a>a2-deaths<br><a id="run-a3-deaths"></a>a3-deaths | 2026-12-27 |  | deaths 1 a2e23536 | original 1.1 dedicated server | d751882 (bin26) | Matched | 7 steps. |
| <a id="run-a2-frags"></a>a2-frags | 2026-12-27 |  | frags 1 812d0494 | original 1.1 dedicated server | d751882 (bin26) | Different | 9 steps, the first that differs is 'do attack until Beta'. 11208 points when the round ends, 11181 to 11254 on the original. Beta was back 8 s after the kill, on the original not: a wreck burns for 5 to 15 s by chance, so version 2 waits longer |
| <a id="run-a1-frags"></a>a1-frags | 2026-12-27 |  | frags 1 812d0494 | original 1.1 dedicated server | d751882 (bin26) | Inconclusive | 9 steps. 11204 points when the round ends, 11181 to 11254 on the original; its spread is wider than the limit of 35 |
