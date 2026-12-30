# SPAWN-09: A ship appearing on a leftover wreck is thrown off course on both; ours now removes the wreck first, on purpose. Other hulls and delays are untried.

[All checks](../README.md) > [World, lifecycle and recovery](../categories/world-lifecycle-and-recovery.md) > SPAWN-09

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Respawn same and different hulls immediately and after delay

**It passes when:** Compare timer, selection UI, reset resources, new identity, old tracks and queued events

## Proof

**Undrawn, not proven the same as drawn:** 14 of the 22 runs listed here (scene match, respawnbot, seatbot) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

A new ship that appears on a wreck a screen still holds is thrown off on that screen for the rest of its life, on both (8 runs each of the recordings with more than 40 units for 20 s or more); per respawn in scenes flown on both, a client's copy flew off 3 times in 2,448 on the original and 10 in 2,714 on ours (old builds among them), too few to call a difference. Identity: after a restart in scene starbase the original gives the new starbase and the first player's new ship one number (5 of 14 runs; ours 0 of 17; original-defects.md). With today's server (35068fb; scenes deaths x8 and match x6 on each, speed 2): a new ship thrown after 1 of 170 respawns on ours and 0 of 168 on the original, and no hull, shield, system or missing-ship disagreement on either. To do: different hulls, delays On unless --keep-wrecks, a wanted difference (decided 2026-12-28): removing the wreck before the new ship is announced: forced by freezing the viewer over a death, thrown 8 of 8 without, 0 of 8 with (fights-world/k*). A newcomer in a seat whose wreck burns now waits for it: with the number given again at once, the stock watcher's game crashed 6 of 10 (ours, --keep-wrecks), 0 of 10 with the wait, 0 of 34 on the original (world-consistency.md) 29 December, scene match 2 without a drawn screen, 6 runs a side on one machine (ours e2d1978): UNDECIDED, one run of ours had other points and nothing confirms it. The scene is not proven the same undrawn, so this closes nothing; a drawn second set waits for the lab PC's restart.

**Test or tool:** tests/test_ship_init_parity.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-life-vs"></a>life-vs | 2026-12-30 | a newcomer in a just-left seat | seatbot 1 c2e10f89 | original 1.1 dedicated server 81d884e1922c | 5583d1d9 | Inconclusive | Ours only, a bot as the other player: 36 removals in 6 flights, the leaver no longer targeted at any, no client lost |
| <a id="run-life-vb"></a>life-vb | 2026-12-30 | a ship back on its own wreck | respawnbot 1 7e3fa722 | original 1.1 dedicated server 81d884e1922c | 5583d1d9 | Inconclusive | Ours only, a bot as the other player: 39 removals in 6 flights, the wreck targeted at 13, no client lost |
| <a id="run-u1-match"></a>u1-match<br><a id="run-u2-match"></a>u2-match<br><a id="run-u3-match"></a>u3-match<br><a id="run-u4-match"></a>u4-match<br><a id="run-u5-match"></a>u5-match<br><a id="run-u6-match"></a>u6-match | 2026-12-29 | match | match 2 40465b72 | original 1.1 dedicated server 81d884e1922c | main e2d1978 83731002c962 | Inconclusive | flown without a drawn screen; the scene is not proven the same undrawn, so this closes nothing. Set verdict (6 originals, 6 ours): UNDECIDED. One run of ours had other points (1784 against 1688 to 1738); Beta died in the ram step in 3 of 6 on the original and 1 of 6 on ours. Thrown ships were not looked for in these runs. |
| <a id="run-world-s1-deaths"></a>world-s1-deaths<br><a id="run-world-s2-deaths"></a>world-s2-deaths<br><a id="run-world-s3-deaths"></a>world-s3-deaths<br><a id="run-world-s4-deaths"></a>world-s4-deaths<br><a id="run-world-s6-deaths"></a>world-s6-deaths<br><a id="run-world-s7-deaths"></a>world-s7-deaths<br><a id="run-world-s8-deaths"></a>world-s8-deaths | 2026-12-28 | deaths | deaths 3 ada31ee0 | original 1.1 dedicated server 81d884e1922c | 35068fb world (bin1) 0ee730a219bd | In progress | no new ship thrown on either |
| <a id="run-world-s1-match"></a>world-s1-match<br><a id="run-world-s2-match"></a>world-s2-match<br><a id="run-world-s3-match"></a>world-s3-match<br><a id="run-world-s4-match"></a>world-s4-match<br><a id="run-world-s5-match"></a>world-s5-match<br><a id="run-world-s6-match"></a>world-s6-match | 2026-12-28 | match | match 2 40465b72 | original 1.1 dedicated server 81d884e1922c | 35068fb world (bin1) 0ee730a219bd | In progress | no new ship thrown on either |
| <a id="run-world-s5-deaths"></a>world-s5-deaths | 2026-12-28 | deaths | deaths 3 ada31ee0 | original 1.1 dedicated server 81d884e1922c | 35068fb world (bin1) 0ee730a219bd | In progress | ours: one new ship thrown on one screen for 71 s; original: none |
