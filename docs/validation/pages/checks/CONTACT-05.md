# CONTACT-05: Hitting a planet or a star works as on the original, fast or slow. Other stars and other maps are untried.

[All checks](../README.md) > [Ramming and environments](../categories/ramming-and-environments.md) > CONTACT-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Approach planet or star, dwell, leave, then impact if possible

**It passes when:** Compare hazard radii, atmosphere, hull versus shield loss, death and score

## Proof

**Undrawn, not proven the same as drawn:** 6 of the 12 runs listed here (scene slowlanding) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Three pairs each on a planet and a star (z-planet, z-sun): shots stop at the planet, touching it destroys the ship, and the glow of the star burns shields as on the original. Landing slowly (scene slowlanding, fights-m0 SM1 to SM3, 31 December): at a fifth of full impulse into Planet 8 of Multi2, radius 149, the ship is destroyed 151.5 from the centre on both servers, shields and hull whole until then, one death and no kill; about 80 seconds inside its atmosphere before that cost nothing. To do: other stars and maps. Note for scenes: a ship that the pilot moves a long way also hits what lies on the straight line between.

**Finding:** checked

**Test or tool:** tests/test_collision_damage.c

**Issue:** 218

**Fixed or seen in:** fb9dea44

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-slowlanding-VF1-CONTACT-05"></a>slowlanding-VF1-CONTACT-05<br><a id="run-slowlanding-VF2-CONTACT-05"></a>slowlanding-VF2-CONTACT-05<br><a id="run-slowlanding-VF3-CONTACT-05"></a>slowlanding-VF3-CONTACT-05 | 2027-01-02 | slow landing, screening | slowlanding 1 f86d5c40 | original 1.1 dedicated server 81d884e1922c | af0b9d44 | Matched | matched, screening |
| <a id="run-slowlanding-SM1"></a>slowlanding-SM1<br><a id="run-slowlanding-SM2"></a>slowlanding-SM2<br><a id="run-slowlanding-SM3"></a>slowlanding-SM3 | 2026-12-31 | slow approach into a planet | slowlanding 1 f86d5c40 | original 1.1 dedicated server 81d884e1922c | fb9dea44 | Matched | destroyed 151.5 from the centre of the radius-149 planet on both, shields and hull whole until then; one death, no kill |
| <a id="run-z1-sun"></a>z1-sun<br><a id="run-z2-sun"></a>z2-sun<br><a id="run-z3-sun"></a>z3-sun | 2026-12-27 |  |  | original 1.1 dedicated server | 3b2e4b5 (bin25) | Matched | Shields after every 5 s for a minute, at most 0.4 percent outside the three originals |
| <a id="run-z1-planet"></a>z1-planet<br><a id="run-z2-planet"></a>z2-planet<br><a id="run-z3-planet"></a>z3-planet | 2026-12-27 |  |  | original 1.1 dedicated server | 3b2e4b5 (bin25) | Matched | Shots stop at the planet, in the open they hit alike; destroyed 112.7 from its centre on both, a death and nobody's kill |
