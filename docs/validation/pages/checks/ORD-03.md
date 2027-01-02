# ORD-03: Running out, broken and repaired tubes and low power behave the same as on the original.

[All checks](../README.md) > [Torpedoes, pulse weapons and tracking](../categories/torpedoes-pulse-weapons-and-tracking.md) > ORD-03

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but we can't confirm it on the current build.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Exhaust ammunition, repeat at low power, broken tube and repair

**It passes when:** Separate immediate and reload delays, ready limits, empty refusal and recovery

## Proof

**Undrawn, not proven the same as drawn:** 6 of the 9 runs listed here (scene deadtubes, exhaust) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Three pairs each on d93e8ea4: fights-m0 OA1-3 (deadtubes) and EX1-3 (exhaust), 60 quantum torpedoes to none.

**Test or tool:** tests/test_held_weapons.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-exhaust-EX1-ORD-03"></a>exhaust-EX1-ORD-03<br><a id="run-exhaust-EX2-ORD-03"></a>exhaust-EX2-ORD-03<br><a id="run-exhaust-EX3-ORD-03"></a>exhaust-EX3-ORD-03 | 2027-01-01 | run out of torpedoes | exhaust 1 73134e4e | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Matched | 60 quantum torpedoes to none in 18 salvos on both, then refused; salvo sizes differ by one here and there on either side (reload timing) |
| <a id="run-deadtubes-OD1-ORD-03"></a>deadtubes-OD1-ORD-03<br><a id="run-deadtubes-OD2-ORD-03"></a>deadtubes-OD2-ORD-03<br><a id="run-deadtubes-OD3-ORD-03"></a>deadtubes-OD3-ORD-03 | 2027-01-01 | broken tube, repaired, low power, drawn | deadtubes 1 0b3b4e51 | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Matched | drawn: same salvos as the original with a tube disabled, destroyed, repaired and power 0, 50 and 100; a salvo moves by one torpedo with reload timing, on either side |
| <a id="run-deadtubes-OA1-ORD-03"></a>deadtubes-OA1-ORD-03<br><a id="run-deadtubes-OA2-ORD-03"></a>deadtubes-OA2-ORD-03<br><a id="run-deadtubes-OA3-ORD-03"></a>deadtubes-OA3-ORD-03 | 2027-01-01 | broken tube, repaired, low power | deadtubes 1 0b3b4e51 | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Matched | same salvos from the same tubes with a tube disabled, destroyed, repaired and power 0, 50 and 100; in one pair one torpedo moved between two salvos (reload timing) |
