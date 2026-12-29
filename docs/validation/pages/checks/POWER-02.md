# POWER-02: Draining and refilling the batteries matches the original, tried with one ship type.

[All checks](../README.md) > [Engineering and resource accounting](../categories/engineering-and-resource-accounting.md) > POWER-02

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Run sustained overload to main depletion, backup depletion, then remove load

**It passes when:** Measure delivered effective power separately from deducted charge, exhaustion order and recovery

## Proof

A Vor'cha at 125% cloaked until both batteries are empty, then at 25% (scene drain, tools/power_rates.py, figures from the flying client, three pairs en11 to en16, build 43c8e6a): all 10 systems that take power want, get and are on alike in all three stretches, and the batteries fall and rise alike; 89 of 96 figures are the same number in all six runs. Until 2026-12-28 the pilot's row was cut after five systems, so earlier runs compared only those. OpenBC once charged a cloaked ship's shields when its client had not said they were off (p2-drain, p3-drain); fixed. One ship type only; what others see and a late joiner are POWER-03. How the lowered shields recharge (SHIELD-07, #223) is not measured by this Renewed on 53602b3 (scene drain, speed 4): 3 of 3 pairs matched. The originals were flown new with the built clock helper: the earlier originals' helper cannot fly on the farm's seats.

**Finding:** checked

**Test or tool:** tests/test_power_replication.c

**Fixed or seen in:** 43c8e6a

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | drain, with the cloak switching the shields | drain 1 50baf8e0 | 03aafc5 (combat) bc10fda97e33 | Matched | Reserve falls 590 a second and the main battery is full when it is empty (original 607); the cloaking device is switched off for the client at run-out on both (ours 167 s, original 162 s). Ours also sends the shields off at the cloak, which the original did not in this run |
| 2026-12-28 | drain | drain 1 50baf8e0 | 43c8e6a (eng) 2f103b64e569 | Matched | All 10 systems that take power: wanted, given and on alike with the batteries full, the reserve empty and after the cloak; battery rates alike |
| 2026-12-28 | drain | drain 1 50baf8e0 | 43c8e6a (eng) 2f103b64e569 | Matched | All 10 systems that take power: wanted, given and on alike with the batteries full, the reserve empty and after the cloak; battery rates alike |
| 2026-12-28 | drain | drain 1 50baf8e0 | 43c8e6a (eng) 2f103b64e569 | Matched | All 10 systems that take power: wanted, given and on alike with the batteries full, the reserve empty and after the cloak; battery rates alike |
| 2026-12-27 | recorded battle |  | not applicable | Inconclusive | Reserve of one ship down to 190 of 255, main battery to 226, over 888 reports |
| 2026-12-27 | Valentine replayed with draining batteries |  | e4d2dc3 | Inconclusive | Lowest main and reserve of 255, original \| ours: Sovereign 0/64 \| 0/73, Galaxy 56/165 \| 27/138, Vor'cha 226/190 \| 204/167, Nebula 214/254 \| 246/254. Shield loss 5369 \| 6155, systems lost 110 \| 93, deaths 10 \| 8 |
| 2026-12-27 | drain | drain 1 50baf8e0 | 32e87e7 (m0) 2c663d9d3279 | Matched | Backup falls 590 a second, then main 100; main rises about 580, then backup 600; main full when the backup is empty, as on the original |
| 2026-12-27 | drain | drain 1 50baf8e0 | 32e87e7 (m0) 2c663d9d3279 | Matched | Backup falls 590 a second, then main 100; main rises about 580, then backup 600; main full when the backup is empty, as on the original |
| 2026-12-27 | drain | drain 1 50baf8e0 | 32e87e7 (m0) 2c663d9d3279 | Matched | Backup falls 590 a second, then main 100; main rises about 580, then backup 600; main full when the backup is empty, as on the original |
| 2026-12-27 | drain | drain 1 50baf8e0 | 32e87e7 (m0) 2c663d9d3279 | Matched | Backup falls 590 a second, then main 100; main rises about 580, then backup 600; main full when the backup is empty, as on the original |
| 2026-12-27 | drain | drain 1 50baf8e0 | 96867fb (m0) 620b82e57ba1 | Different | Backup falls 801 a second and main is at 86% when it is empty (the original: 590 to 640, main full): the shields are charged while cloaked, as the client never said it switched them off; the cloak drops after 124 s instead of 166 |
| 2026-12-27 | drain | drain 1 50baf8e0 | 96867fb (m0) 620b82e57ba1 | Different | Backup falls 801 a second and main is at 86% when it is empty (the original: 590 to 640, main full): the shields are charged while cloaked, as the client never said it switched them off; the cloak drops after 124 s instead of 166 |
| 2026-12-27 | drain | drain 1 50baf8e0 | 96867fb (m0) 620b82e57ba1 | Matched | Backup falls 590 a second, then main 100; main rises about 580, then backup 600; main full when the backup is empty, as on the original |

## What changed since

- 8391fcc Hull shapes four times finer, packed
- 68d837d Hulls measured again, for the eleven ships that got better or stayed the same
- 0fb96c0 Hits, engines, bots and joining as in the original, with the runs that show it
- 845093e Sovereign hull: a measured point in each filled cell of the fine grid
