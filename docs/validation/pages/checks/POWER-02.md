# POWER-02: Draining and refilling the batteries matches the original, tried with one ship type. Waiting for the pilot's proof.

[All checks](../README.md) > [Engineering and resource accounting](../categories/engineering-and-resource-accounting.md) > POWER-02

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Run sustained overload to main depletion, backup depletion, then remove load

**It passes when:** Measure delivered effective power separately from deducted charge, exhaustion order and recovery

## Proof

A Vor'cha at 125% cloaked until both batteries are empty, then at 25% (scene drain, tools/power_rates.py, figures from the flying client, three pairs en11 to en16, build 43c8e6a): all 10 systems that take power want, get and are on alike in all three stretches, and the batteries fall and rise alike; 89 of 96 figures are the same number in all six runs. Until 2026-12-28 the pilot's row was cut after five systems, so earlier runs compared only those. OpenBC once charged a cloaked ship's shields when its client had not said they were off (p2-drain, p3-drain); fixed. One ship type only; what others see and a late joiner are POWER-03. How the lowered shields recharge (SHIELD-07, #223) is not measured by this Renewed on 53602b3 (scene drain, speed 4): 3 of 3 pairs matched. The originals were flown new with the built clock helper: the earlier originals' helper cannot fly on the farm's seats. 2 January: waiting for the pilot's proof. Its runs flew pilot c136b1, 152be8, 8eaabb, never the farm's reference and with no proof found (no proofs; to be flown anew); both servers of each pair flew the same one.

**Finding:** checked

**Test or tool:** tests/test_power_replication.c

**Fixed or seen in:** 43c8e6a

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-rw1"></a>rw1 | 2026-12-28 | drain, with the cloak switching the shields | drain 1 50baf8e0 | original 1.1 dedicated server 81d884e1922c | 03aafc5 (combat) bc10fda97e33 | Matched | Reserve falls 590 a second and the main battery is full when it is empty (original 607); the cloaking device is switched off for the client at run-out on both (ours 167 s, original 162 s). Ours also sends the shields off at the cloak, which the original did not in this run |
| <a id="run-en11-drain"></a>en11-drain<br><a id="run-en13-drain"></a>en13-drain<br><a id="run-en15-drain"></a>en15-drain | 2026-12-28 | drain | drain 1 50baf8e0 | original 1.1 dedicated server 81d884e1922c | 43c8e6a (eng) 2f103b64e569 | Matched | All 10 systems that take power: wanted, given and on alike with the batteries full, the reserve empty and after the cloak; battery rates alike |
| <a id="run-q1-drain"></a>q1-drain<br><a id="run-q2-drain"></a>q2-drain<br><a id="run-q3-drain"></a>q3-drain<br><a id="run-q4-drain"></a>q4-drain | 2026-12-27 | drain | drain 1 50baf8e0 | original 1.1 dedicated server 81d884e1922c | 32e87e7 (m0) 2c663d9d3279 | Matched | Backup falls 590 a second, then main 100; main rises about 580, then backup 600; main full when the backup is empty, as on the original |
| <a id="run-p2-drain"></a>p2-drain<br><a id="run-p3-drain"></a>p3-drain | 2026-12-27 | drain | drain 1 50baf8e0 | original 1.1 dedicated server 81d884e1922c | 96867fb (m0) 620b82e57ba1 | Different | Backup falls 801 a second and main is at 86% when it is empty (the original: 590 to 640, main full): the shields are charged while cloaked, as the client never said it switched them off; the cloak drops after 124 s instead of 166 |
| <a id="run-p1-drain"></a>p1-drain | 2026-12-27 | drain | drain 1 50baf8e0 | original 1.1 dedicated server 81d884e1922c | 96867fb (m0) 620b82e57ba1 | Matched | Backup falls 590 a second, then main 100; main rises about 580, then backup 600; main full when the backup is empty, as on the original |

## Runs of the original alone

openbc-server was not in these. They show what the original does, not that ours does the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-valentine-trace"></a>valentine-trace | 2026-12-27 | recorded battle |  | original 1.1 dedicated server | not applicable | Inconclusive | Reserve of one ship down to 190 of 255, main battery to 226, over 888 reports |

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-valentine-run7"></a>valentine-run7 | 2026-12-27 | Valentine replayed with draining batteries |  | recorded three-player game | e4d2dc3 | Inconclusive | Lowest main and reserve of 255, original \| ours: Sovereign 0/64 \| 0/73, Galaxy 56/165 \| 27/138, Vor'cha 226/190 \| 204/167, Nebula 214/254 \| 246/254. Shield loss 5369 \| 6155, systems lost 110 \| 93, deaths 10 \| 8 |

## What changed since

- 8391fcc Hull shapes four times finer, packed
- 0fb96c0 Hits, engines, bots and joining as in the original, with the runs that show it
- 1f03eb8 Finer hulls for every ship, odd ships put out, wrong settings refused
- 3679cd8 Ship data: each ship's sensor base range, from its hardpoint script
