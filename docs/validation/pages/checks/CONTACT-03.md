# CONTACT-03: Ramming repeatedly until death gives the same kills and scores. A ram at a turning ship is often reported by the rammer only, on the original too, and openbc-bot does about the same.

[All checks](../README.md) > [Ramming and environments](../categories/ramming-and-environments.md) > CONTACT-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Repeat single and multiple contacts, both clients reporting and one delayed

**It passes when:** Compare accepted contacts per tick, deduplication, transformed location and damage

## Proof

Repeated rams until both die, both clients reporting: deaths, kills and scores the same, in three pairs (scene deaths 1, a1-deaths to a3-deaths, build d751882). Who reports a ram (29 Dec, programs of e72ec1a; scenes ramfast to ramcirclebot): between two original players on an original server a ram is often reported by the rammer alone once the rammed ship is turning: 21 of 70 at a circling ship, 4 of 31 and none of 9 with both ramming each other, 7 of 164 rear-end at half speed; none seen in single straight rams at full speed, head-on or chasing, also with 100 to 140 ms of delay. openbc-bot as the rammed ship: 31 of 74 at a circling ship on the original server and 25 of 72 on ours (two original players on ours: 26 of 75); in straight rams it reported whenever a player in its seat did. So the missed reports of the play of 29 Dec are what the original does. Not told apart: whether the bot misses a little more often than a player (42 against 30 in 100 on the original server could be chance). To do: deduplication, one client alone delayed

**Note:** Known difference of our bots only (29 Dec): a rammed bot tips as a player's ship does but does not swing sideways (0 against 2 to 6 degrees), because the original puts the contact on the rammed Akira at -9,-126,-4 and the bot at 0,-125,-4; the hull grid is symmetric where the original's mesh is not. Waits for finer hull shapes. The heading was read from scene rammedheading 1 affa8da9; its wait step named the wrong answer, mended since (f8679263, not flown).

**Test or tool:** tests/test_collision_damage.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-deaths-VA1-CONTACT-03"></a>deaths-VA1-CONTACT-03<br><a id="run-deaths-VA2-CONTACT-03"></a>deaths-VA2-CONTACT-03<br><a id="run-deaths-VA3-CONTACT-03"></a>deaths-VA3-CONTACT-03 | 2027-01-02 | deaths, screening | deaths 3 ada31ee0 | original 1.1 dedicated server 81d884e1922c | af0b9d44 | Matched | matched, screening |
| <a id="run-a1-deaths"></a>a1-deaths<br><a id="run-a2-deaths"></a>a2-deaths<br><a id="run-a3-deaths"></a>a3-deaths | 2026-12-27 | repeated rams until both die, both clients reporting | deaths 1 a2e23536 | original 1.1 dedicated server | d751882 (bin26) | Matched | Deaths, kills and scores the same |
