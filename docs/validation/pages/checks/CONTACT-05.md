# CONTACT-05: Hitting a planet or a star works as on the original. Other planets and slow landings are untried.

[All checks](../README.md) > [Ramming and environments](../categories/ramming-and-environments.md) > CONTACT-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Approach planet or star, dwell, leave, then impact if possible

**It passes when:** Compare hazard radii, atmosphere, hull versus shield loss, death and score

## Proof

Three pairs each on a planet and a star (z-planet, z-sun): shots stop at the planet, touching it destroys the ship, and the glow of the star burns shields as on the original. To do: other planets and stars, landing slowly

**Finding:** checked

**Test or tool:** tests/test_collision_damage.c

**Issue:** 218

**Fixed or seen in:** 3b2e4b5

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-27 |  |  | 3b2e4b5 (bin25) | Matched | Shields after every 5 s for a minute, at most 0.4 percent outside the three originals |
| 2026-12-27 |  |  | 3b2e4b5 (bin25) | Matched | Shots stop at the planet, in the open they hit alike; destroyed 112.7 from its centre on both, a death and nobody's kill |
| 2026-12-27 |  |  | 3b2e4b5 (bin25) | Matched | Shields after every 5 s for a minute, at most 0.4 percent outside the three originals |
| 2026-12-27 |  |  | 3b2e4b5 (bin25) | Matched | Shots stop at the planet, in the open they hit alike; destroyed 112.7 from its centre on both, a death and nobody's kill |
| 2026-12-27 |  |  | 3b2e4b5 (bin25) | Matched | Shields after every 5 s for a minute, at most 0.4 percent outside the three originals |
| 2026-12-27 |  |  | 3b2e4b5 (bin25) | Matched | Shots stop at the planet, in the open they hit alike; destroyed 112.7 from its centre on both, a death and nobody's kill |
