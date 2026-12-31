# MODE-08: Joining late into a mode works on ours in single runs; the original lets nobody in after a round ends, so it cannot be compared there.

[All checks](../README.md) > [Rules, social play and mission scripts](../categories/rules-social-play-and-mission-scripts.md) > MODE-08

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Join each mode before spawn and midway through a scored round

**It passes when:** Compare mission initialization, species limits, time remaining, player rows, team membership and totals

## Proof

**Undrawn, not proven the same as drawn:** 11 of the 13 runs listed here (scene latejoin2, latejoin3, latejoin5, stationsfollow) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

A newcomer after a restart with shots in flight, Mission5 and Mission1: one run each, ours only (starbaselate 1, torpedolate 1), read from the logs. The original admits nobody once a round has ended, also after a restart (reopen, three runs), so these scenes cannot be flown on it; our letting them in is a wanted difference.

**Test or tool:** docs/planning/gamemode-system.md

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-life-g4-1-latejoin5"></a>life-g4-1-latejoin5<br><a id="run-life-g4-2-latejoin5"></a>life-g4-2-latejoin5<br><a id="run-life-g4-3-latejoin5"></a>life-g4-3-latejoin5 | 2026-12-30 | midway through a round, leave and return, Mission5 | latejoin5 1 497b0970 | original 1.1 dedicated server 81d884e1922c | 5dd40776 | Matched | Joining a running team round, being killed, leaving and coming back: as on the original, three pairs |
| <a id="run-life-g4-1-latejoin3"></a>life-g4-1-latejoin3<br><a id="run-life-g4-2-latejoin3"></a>life-g4-2-latejoin3<br><a id="run-life-g4-3-latejoin3"></a>life-g4-3-latejoin3 | 2026-12-30 | midway through a round, leave and return, Mission3 | latejoin3 1 478c8ad2 | original 1.1 dedicated server 81d884e1922c | 5dd40776 | Matched | Joining a running team round, being killed, leaving and coming back: as on the original, three pairs |
| <a id="run-life-g4-1-latejoin2"></a>life-g4-1-latejoin2<br><a id="run-life-g4-2-latejoin2"></a>life-g4-2-latejoin2<br><a id="run-life-g4-3-latejoin2"></a>life-g4-3-latejoin2 | 2026-12-30 | midway through a round, leave and return, Mission2 | latejoin2 1 e8acf956 | original 1.1 dedicated server 81d884e1922c | 5dd40776 | Matched | Joining a running team round, being killed, leaving and coming back: as on the original, three pairs |

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-sf22-stationsfollow"></a>sf22-stationsfollow | 2026-12-31 | station-systems-captains-follow | stationsfollow 1 7522a4a0 | none: ours only | 1931c155 051a940ade58 | Inconclusive | Every map and station system, 8 captains. They followed both players to Starbase 12 and Vesuvi 6 and both games showed them there (6 and 3 captains); a game that joined again saw them; after both players left, all 8 came back. No game crashed. The pilot's course to Starbase 12 answered 'no such set' while the game warped there: the pilot's fault, a system of one set has no list. Ours only |
| <a id="run-sf21-stationsfollow"></a>sf21-stationsfollow | 2026-12-31 | station-systems-captains-follow | stationsfollow 1 7522a4a0 | none: ours only | 1931c155 051a940ade58 | Inconclusive | Every map and station system, 8 captains. They followed both players to Starbase 12 and Vesuvi 6 and both games showed them there (7 and 3 captains); a game that joined again saw them; after both players left, all 8 came back. No game crashed. The pilot's course to Starbase 12 answered 'no such set' while the game warped there: the pilot's fault, a system of one set has no list. Ours only |
| <a id="run-la-newcomer-mission5"></a>la-newcomer-mission5 | 2026-12-28 | newcomer-mission5 | starbaselate 1 0b317490 | none: ours only | cea821e next a0cc9877c952 | Inconclusive | A newcomer 26 s after the restart, torpedoes and pulses flying: every number told once, torpedoes in the unused seat's range, all received, the starbase's hull the same on both screens and still falling. One run, ours only |
| <a id="run-la-newcomer-mission1"></a>la-newcomer-mission1 | 2026-12-28 | newcomer-mission1 | torpedolate 1 729d3b14 | none: ours only | cea821e next a0cc9877c952 | Inconclusive | As newcomer-mission5 in Mission1: every number told once, all torpedoes received. One run, ours only |
