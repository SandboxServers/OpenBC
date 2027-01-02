# BEAM-06: With shields down, phasers at every power level damage the hull and the parts in reach as on the original. At medium and full power ours may take a little more.

[All checks](../README.md) > [Phasers and bank behavior](../categories/phasers-and-bank-behavior.md) > BEAM-06

> [!NOTE]
> **Prefinal**: this check matches the original in paired games, and the result still holds. It is ready for the next release, which makes it final.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Hold phasers at the lowest level on a subsystem, then on bare hull, with the shields down

**It passes when:** On a dedicated server the hull takes the damage as well as every part in reach, at any power level, for every player's ship

## Proof

**Undrawn, not proven the same as drawn:** 11 of the 31 runs listed here (scene lowalone, lowphasers) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Aimed at the impulse engine of a Sovereign without shields (scene lowphasers 3 and 4): at low power the hull of the original loses health all the same (93.3 percent after the burst in both runs where the shields were down), where ours lost none; its host stores a remote player's level and never sets the banks (PhaserSystem.cpp#L462). Ours now spares no hull: three runs gave 93.3 and the engine 73.7, against 93.3 and 73.3 to 74.1. The expected result of this check was then what the engine does for the host's own ships, which a dedicated server has none of; it has since been rewritten for a dedicated server. To do: a part with nothing else in reach. Scene lowphasers 5, nine pairs on next2 322a169, shields up and down: all matched. To do: the beam aimed at bare hull Scene lowalone (30 December, three pairs, tags UJ, a Sovereign without shields): low-power beams aimed at an aft tractor with no other system in reach, then at the hull; 3 of 3 matched, those flown undrawn (drawn pairs followed on 31 December, below). In all six runs the burst hit: the aft tractor went to 0 and the hull to about 92 percent. 31 December: scene lowalone, three drawn pairs on main 846a6f8e (na846-la-1 to 3), matched; this is the bare-hull to-do. The other power levels rest on the drawn lowphasers 5 pairs on 322a169; three lowphasers 6 pairs on 846a6f8e were inconclusive, the original's own hull not falling at the low burst. The fix is 51dbbc4. Second reading (flight forensics, 31 December): medium power was never shown, since in lowphasers 6 the original's shields stayed up; to do: lowphasers 7 (shields removed by the host), three drawn pairs. 31 December: scene lowphasers 7 (shields removed by the host) on 846a6f8e, five pairs, flown undrawn (lowphasers is not proven the same undrawn, so they do not close): four matched; in pair 2 one reading of a part at the third, full-power burst was lower on ours (34 against 38 percent), which two further runs of ours did not repeat. Open: after the full-power burst the aimed engine reads 33.7 to 36.5 percent on ours against 36.9 to 37.7 on the original in all five pairs, inside the tolerance but one-sided. Second reading (flight forensics, 31 December): does not stand until drawn pairs are flown. 31 December: five drawn pairs of lowphasers 7 (re846-lp-1 to 5) matched against five runs of the original. Against only three originals pair 3 had read to be confirmed (engine 34.5 against 37.7 to 38.4 percent after one burst); two further pairs were flown, whose runs of ours did not repeat it. Open, inside the tolerance: the engine loses 35.3 to 36.1 points at medium on ours against 34.5 to 34.9, and 21.2 to 23.5 at full against 20.8 to 21.2 (combat damage, in the undrawn pairs); in the drawn pairs, counted per burst, the engine loses 25.1 to 25.9 at medium against 24.7 to 25.1 and 11.4 to 13.0 at full against 10.6 to 12.5. The rate a second is the same, cause not found. Second reading (flight forensics, 31 December): stands.

**Finding:** checked

**Note:** Found by the source audit of 2026-12-27

**Fixed or seen in:** 846a6f8e

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-j401-11-lowalone"></a>j401-11-lowalone<br><a id="run-j401-21-lowalone"></a>j401-21-lowalone<br><a id="run-j401-31-lowalone"></a>j401-31-lowalone | 2027-01-02 | lone part and hull, shields down | lowalone 2 6aa61d8d | original 1.1 dedicated server 81d884e1922c | af0b9d44 00fc2be6aaf3 | Matched | same on both (tools/stock_controls.py --compare --scatter, three runs of the original), re-flown with the beam stepping of #401 |
| <a id="run-re846-lp-1"></a>re846-lp-1<br><a id="run-re846-lp-2"></a>re846-lp-2<br><a id="run-re846-lp-3"></a>re846-lp-3<br><a id="run-re846-lp-4"></a>re846-lp-4<br><a id="run-re846-lp-5"></a>re846-lp-5 | 2026-12-31 | three power levels, shields removed by the host, drawn | lowphasers 7 310e5145 | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Matched | same on both (tools/stock_controls.py --compare --scatter, five runs of the original) |
| <a id="run-rb846-lp-1"></a>rb846-lp-1<br><a id="run-rb846-lp-3"></a>rb846-lp-3<br><a id="run-rb846-lp-4"></a>rb846-lp-4<br><a id="run-rb846-lp-5"></a>rb846-lp-5 | 2026-12-31 | three power levels, shields removed by the host | lowphasers 7 310e5145 | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Matched | same on both (tools/stock_controls.py --compare --scatter, the original's runs of the same scene) |
| <a id="run-rb846-lp-2"></a>rb846-lp-2 | 2026-12-31 | three power levels, shields removed by the host | lowphasers 7 310e5145 | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Inconclusive | one reading at the third (full power) burst differed and two further runs of ours did not repeat it |
| <a id="run-nb846-lp-1"></a>nb846-lp-1<br><a id="run-nb846-lp-2"></a>nb846-lp-2<br><a id="run-nb846-lp-3"></a>nb846-lp-3 | 2026-12-31 | three power levels on a subsystem | lowphasers 6 8b78fa5a | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Inconclusive | the hull did not fall at the low burst on the original either; the other steps the same |
| <a id="run-na846-la-1"></a>na846-la-1<br><a id="run-na846-la-2"></a>na846-la-2<br><a id="run-na846-la-3"></a>na846-la-3 | 2026-12-31 | lone part and hull, shields down | lowalone 2 6aa61d8d | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Matched | same on both (tools/stock_controls.py --compare --scatter, three runs of the original) |
| <a id="run-UJ3-lowalone"></a>UJ3-lowalone | 2026-12-30 | aimed at a tractor alone in reach, then at the hull | lowalone 1 b490bc10 | original 1.1 dedicated server 81d884e1922c | 0bf80ace (lowalone) 55508a5d4a9a | Matched | Original 91.76 [(0, '91.76'), (1, '0.00'), (26, '41.96'), (30, '82.35'), (31, '82.35')]; ours 91.76 [(0, '91.76'), (1, '0.00'), (26, '40.39'), (30, '81.96'), (31, '81.96')]. |
| <a id="run-UJ2-lowalone"></a>UJ2-lowalone | 2026-12-30 | aimed at a tractor alone in reach, then at the hull | lowalone 1 b490bc10 | original 1.1 dedicated server 81d884e1922c | 0bf80ace (lowalone) 55508a5d4a9a | Matched | Victim's hull at the end: original 91.76, ours 91.76 percent; every other part alike. |
| <a id="run-UJ1-lowalone"></a>UJ1-lowalone | 2026-12-30 | aimed at a tractor alone in reach, then at the hull | lowalone 1 b490bc10 | original 1.1 dedicated server 81d884e1922c | 0bf80ace (lowalone) 55508a5d4a9a | Matched | Original 92.16 [(0, '92.16'), (1, '0.00'), (26, '41.18'), (30, '81.96'), (31, '81.96')]; ours 91.76 [(0, '91.76'), (1, '0.00'), (26, '40.00'), (30, '81.57'), (31, '81.57')]. |
| <a id="run-mn4"></a>mn4<br><a id="run-mn8"></a>mn8<br><a id="run-mn9"></a>mn9 | 2026-12-28 | lowphasers 5 | lowphasers 5 405cbdca | original 1.1 dedicated server 81d884e1922c | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Matched | MATCHED: 11 steps, 5 runs of the original |
| <a id="run-mn1"></a>mn1<br><a id="run-mn2"></a>mn2<br><a id="run-mn3"></a>mn3<br><a id="run-mn5"></a>mn5<br><a id="run-mn6"></a>mn6<br><a id="run-mn7"></a>mn7 | 2026-12-28 | lowphasers 5 | lowphasers 5 405cbdca | original 1.1 dedicated server 81d884e1922c | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Matched | MATCHED: 11 steps, 4 runs of the original |
