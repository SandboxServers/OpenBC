# MODE-07: A destroyed starbase ends the round as on the original, also when a team brings it down from full strength. Running out of time and near-simultaneous deaths are still to be tried.

[All checks](../README.md) > [Rules, social play and mission scripts](../categories/rules-social-play-and-mission-scripts.md) > MODE-07

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Defend to timeout, destroy just before expiry and destroy simultaneously with last player

**It passes when:** One correct winner and score, reset recreates exactly the initial objectives and AI

## Proof

**Undrawn, not proven the same as drawn:** 1 of the 6 runs listed here (scene siegetime) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Mission5, the starbase destroyed: end reason 4 after it has burned out and both sharers scored, on both (three pairs of starbaseshared, its hull first lowered). From full strength, 7 attackers against the starbase alone (siege flights campaign 0010, 0017, 0015; bots and tools b2e026b): destroyed and the round over on both, attackers 22300 and 24944 points on ours, 23389 and 23689 on the original. Times not compared; the reason code of the original was not read in these. To do: time up, a death just before it, the last player dying with it, and the objectives after a reset Ours in starbaseshared before 91559b6 flew with the starbase's maximum hull lowered: those runs do not count for its health, repair or points. Where the captains appeared: 150 from the starbase's place in those three sessions, and still on ours 13 of 37 captain lives (0010) ended against it within 3 s of appearing, none of the original's 13 (0017, 0015); our starbase stands at a random roll, the original's stood the same way in both. The later runner (10350ef) placed captains 30 to 75 from that place, inside the starbase, on both: the scores and times of its sieges say little.

**Test or tool:** docs/planning/gamemode-system.md

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-life-st2"></a>life-st2 | 2026-12-30 | Mission5 to its time limit twice | siegetime 2 75391a51 | original 1.1 dedicated server 81d884e1922c | 27ea3275 | Inconclusive | Three pairs, no difference; two steps of one could not be judged. Undrawn on a scene not proven undrawn |
| <a id="run-siege2"></a>siege2 | 2026-12-29 | siege |  | original 1.1 dedicated server | b2e026b (server 002e46f1e233, bot 626b9f898bfd) | Inconclusive | Destroyed and round over on both. Points, attackers against defenders: original 23689 against 2232, ours 24944 against 3244 (round 2 of one session) |
| <a id="run-siege1"></a>siege1 | 2026-12-29 | siege |  | original 1.1 dedicated server | b2e026b (server 002e46f1e233, bot 626b9f898bfd) | Inconclusive | Destroyed and round over on both. Points, attackers against defenders: original 23389 against 559, ours 22300 against 2874 (round 1 of one session) |
| <a id="run-w2-starbaseshared"></a>w2-starbaseshared | 2026-12-27 | starbaseshared | starbaseshared 2 64090016 | original 1.1 dedicated server 81d884e1922c | ab43789 (mission5) b3c149a722c4 | Inconclusive | Same messages and end reason 4. Points of the two attackers, original against ours: 500+301 against 500+263 |
| <a id="run-w1-starbaseshared"></a>w1-starbaseshared | 2026-12-27 | starbaseshared | starbaseshared 2 64090016 | original 1.1 dedicated server 81d884e1922c | ab43789 (mission5) b3c149a722c4 | Inconclusive | Same messages and end reason 4. Points of the two attackers, original against ours: 608+274 against 502+263 |
| <a id="run-u1-starbaseshared"></a>u1-starbaseshared | 2026-12-27 | starbaseshared | starbaseshared 2 64090016 | original 1.1 dedicated server 81d884e1922c | 96cd0e3 (mission5) 790a10b5ca13 | Inconclusive | Same messages and end reason 4. Points of the two attackers, original against ours: 448+280 against 497+268 |
