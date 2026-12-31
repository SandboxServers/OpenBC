# MOTION-02: Turning looks the same on both, standing and at full speed with a whole ship. Rolling and banking could not be measured.

[All checks](../README.md) > [Helm and host simulation](../categories/helm-and-host-simulation.md) > MOTION-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Pitch, yaw and roll both ways, diagonal turn, bank through 180 degrees

**It passes when:** Compare basis, rates, acceleration, overshoot and turn radius while stopped and moving

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene turns, turnsclear) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Scene turns, 3 flights each (fights-world/r7c*, bin10): pitch and yaw both ways, roll both ways and all three at once, standing and at full ahead. How far the nose has turned after 2, 4 and 7 s agrees on the flying player's screen with a median difference of 0 degrees and at most 4 (first command); on the watching player's screen median 0, at most 9, in steps under way. Not measured: roll and banking through 180 degrees, because the pilot records only where the nose points Correction, 30 December: in every recording of scene turns, on both servers, the flying ship rams the other one about 11 s after 'fly 100' (hull 66.67, part of its impulse engines lost, speed 7.6 to 3.8), so every 'at full ahead' turn above is that of a damaged ship at half speed, which turns at about half the rate; what was shown alike is a damaged ship. A whole ship at full speed (one pair, Beta far off; now scene turns version 2 on 48482009, campaign/4848200/tc-4848200-1-turnsclear-*): turns as far as when standing, on both (pitch 98 or 85 degrees in the same watch times, yaw alike). One pair; three are needed. Three more pairs of scene turns version 2 on 48482009 (campaign/4848200/tv-4848200-*-turns-*): the ship is whole and keeps speed 7.6; tools/stock_controls.py --compare finds all 29 steps matched in each pair against three runs of the original (one original run differs from the other two in one of three).

**Test or tool:** tests/test_world_convergence.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-tv-48-1"></a>tv-48-1<br><a id="run-tv-48-2"></a>tv-48-2<br><a id="run-tv-48-3"></a>tv-48-3 | 2026-12-30 | whole ship at full speed | turns 2 719777e6 | original 1.1 dedicated server 81d884e1922c | 48482009 | Matched | all 29 steps matched against three runs of the original (tools/stock_controls.py --compare --scatter) |
| <a id="run-tc-48-1"></a>tc-48-1 | 2026-12-30 | whole ship at full speed | turnsclear 1 c457b7ce | original 1.1 dedicated server 81d884e1922c | 48482009 | Inconclusive | one original only, too few for the tool; the ship is whole and the angles turned agree with the original |
