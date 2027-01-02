# ORD-03: Broken and repaired tubes and running out look alike in the recordings; running out has not been flown with the picture drawn, and the drawn tube runs are not yet a match.

[All checks](../README.md) > [Torpedoes, pulse weapons and tracking](../categories/torpedoes-pulse-weapons-and-tracking.md) > ORD-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Exhaust ammunition, repeat at low power, broken tube and repair

**It passes when:** Separate immediate and reload delays, ready limits, empty refusal and recovery

## Proof

**Undrawn, not proven the same as drawn:** 6 of the 15 runs listed here (scene deadtubes, exhaust) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

fights-m0 OA1-3 and OD1-3 (deadtubes), EX1-3 (exhaust, undrawn) on d93e8ea4. Still needed: 3 drawn exhaust pairs and the deadtubes repeats, or a rule for reload timing agreed before new flights. 1 January, second reading by evidence engineering: does not hold as closed. The run-out half (exhaust) was flown only undrawn, and the scene is not shown to be the same undrawn; the three drawn deadtubes pairs, judged with the other two originals as scatter, are inconclusive (OD1, OD2) and to be confirmed (OD3). To close: three drawn exhaust pairs, and the deadtubes pairs brought to a match or a rule for reload timing committed before new flights. 2 January: fights-m0 XD1-3 (exhaust, drawn) matched on all three. fights-m0 OD1-3 (deadtubes, drawn) with OE4, OE5: not matched; needs a rule for reload timing, committed before further flights.

**Test or tool:** tests/test_held_weapons.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-exhaust-XD1-ORD-03"></a>exhaust-XD1-ORD-03<br><a id="run-exhaust-XD2-ORD-03"></a>exhaust-XD2-ORD-03<br><a id="run-exhaust-XD3-ORD-03"></a>exhaust-XD3-ORD-03 | 2027-01-01 | run out of torpedoes, drawn | exhaust 1 73134e4e | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Matched | drawn; graded with all three originals: matched on all three |
| <a id="run-exhaust-EX1-ORD-03"></a>exhaust-EX1-ORD-03<br><a id="run-exhaust-EX2-ORD-03"></a>exhaust-EX2-ORD-03<br><a id="run-exhaust-EX3-ORD-03"></a>exhaust-EX3-ORD-03 | 2027-01-01 | run out of torpedoes | exhaust 1 73134e4e | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Matched | 60 quantum torpedoes to none in 18 salvos on both, then refused; salvo sizes differ by one here and there on either side (reload timing) |
| <a id="run-deadtubes-OD1-ORD-03"></a>deadtubes-OD1-ORD-03<br><a id="run-deadtubes-OD2-ORD-03"></a>deadtubes-OD2-ORD-03<br><a id="run-deadtubes-OD3-ORD-03"></a>deadtubes-OD3-ORD-03 | 2027-01-01 | broken tube, repaired, low power, drawn | deadtubes 1 0b3b4e51 | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Inconclusive | drawn: same salvos as the original with a tube disabled, destroyed, repaired and power 0, 50 and 100; a salvo moves by one torpedo with reload timing, on either side |
| <a id="run-deadtubes-OD1-ORD-03-2"></a>deadtubes-OD1-ORD-03<br><a id="run-deadtubes-OD2-ORD-03-2"></a>deadtubes-OD2-ORD-03<br><a id="run-deadtubes-OD3-ORD-03-2"></a>deadtubes-OD3-ORD-03 | 2027-01-01 | broken tube, repaired, low power, drawn | deadtubes 1 0b3b4e51 | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Inconclusive | drawn, three originals and two repeats of ours (OE4, OE5): two pairs inconclusive, the third to be confirmed; one torpedo moves between salvos (reload timing) |
| <a id="run-deadtubes-OA1-ORD-03"></a>deadtubes-OA1-ORD-03<br><a id="run-deadtubes-OA2-ORD-03"></a>deadtubes-OA2-ORD-03<br><a id="run-deadtubes-OA3-ORD-03"></a>deadtubes-OA3-ORD-03 | 2027-01-01 | broken tube, repaired, low power | deadtubes 1 0b3b4e51 | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Matched | same salvos from the same tubes with a tube disabled, destroyed, repaired and power 0, 50 and 100; in one pair one torpedo moved between two salvos (reload timing) |
