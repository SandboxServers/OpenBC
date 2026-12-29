# BEAM-02: Every phaser bank of every ship reaches what it does on the original, and beams end at the same distance. Arc edges between moving ships are not tried.

[All checks](../README.md) > [Phasers and bank behavior](../categories/phasers-and-bank-behavior.md) > BEAM-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Sweep each arc edge, origin and aim point, including Akira firing at level Galaxy at range 28

**It passes when:** Match valid bank and start or rejection at either side of boundary

## Proof

Asked an original host what each of the 75 banks of all ships can hit in 2000 directions: OpenBC says the same in every one (tests/fixtures/phaser_arcs.txt, tests/test_held_weapons.c). To do: starting and stopping at the edge of an arc between two moving ships. The 700 units a beam is long (scene reach 1, three pairs drawn and three headless, work/pr-8 b33f053): from 690 both fire, from 720 neither starts. Where a beam starts (19b782b, in work/pr-11): each step of fire takes the point of the bank's arc facing the target, not the arc's middle; a Sovereign's beams at a Vor'cha meet it within 0.006 of the original's logged points (scene underfire). Every ship swept on f20c4fe, without the later hull guard 9e36265: no ship worse, 32 of 32 runs against the originals. The one new flag, a Sovereign target's bottom shield at step 30 in 3 of 8 runs, is chance: the original does the same in 3 of 15. Phaser button, 29 Dec (scenes phasertap 1 and phasertapedge 1 of work/phaser-tap, three drawn pairs each, fights-m4-phasertap; both sides are the original client, which decides the firing): just past the upper arc edge, at 72 to 74 degrees, a charged dorsal strip still fired in 6 of 11 presses on the original and 6 of 10 on ours, and past the lower edge in none of 12 on the original and 1 of 12 on ours. Side edges and a moving target are not tried.

**Test or tool:** tests/test_weapon_cadence.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | reach 1 | reach 1 e3d1641a | work/pr-8 b33f053 (bin19), b33f053 (bin19) 9a79ea287a54 | Matched | MATCHED: 13 steps, 3 runs of the original |
| 2026-12-28 | reach 1 | reach 1 e3d1641a | work/pr-8 b33f053 (bin19), b33f053 (bin19) 9a79ea287a54 | Matched | MATCHED: 13 steps, 3 runs of the original |
| 2026-12-28 | reach 1 | reach 1 e3d1641a | work/pr-8 b33f053 (bin19), b33f053 (bin19) 9a79ea287a54 | Matched | MATCHED: 13 steps, 3 runs of the original |
| 2026-12-27 |  | arcsbot 1 09f3f853 | 1b76482 (bin28) | Matched | 7 steps. Beta is a bot |
| 2026-12-27 |  | arcsbot 1 09f3f853 | 1b76482 (bin28) | Matched | 7 steps. Beta is a bot |
| 2026-12-27 |  | arcsbot 1 09f3f853 | 1b76482 (bin28) | Matched | 7 steps. Beta is a bot |
| 2026-12-27 |  | arcs 1 afc8624f | 1b76482 (bin28) | Inconclusive | 9 steps. One event is unclear: the original does not do it in every run |
| 2026-12-27 |  | arcs 1 afc8624f | 1b76482 (bin28) | Inconclusive | 9 steps. One event is unclear: the original does not do it in every run |
| 2026-12-27 |  | arcs 1 afc8624f | 1b76482 (bin28) | Inconclusive | 9 steps. One event is unclear: the original does not do it in every run |
| 2026-12-27 |  | arcs 1 afc8624f | 1b76482 (bin28) | Inconclusive | 9 steps. One event is unclear: the original does not do it in every run |
| 2026-12-27 |  | arcs 1 afc8624f | 1b76482 (bin28) | Inconclusive | 9 steps. One event is unclear: the original does not do it in every run |
| 2026-12-27 |  | arcs 1 afc8624f | 1b76482 (bin28) | Inconclusive | 9 steps. One event is unclear: the original does not do it in every run |
