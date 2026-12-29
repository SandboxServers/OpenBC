# MODE-08: Joining late into a mode works on ours in single runs; the original lets nobody in after a round ends, so it cannot be compared there.

[All checks](../README.md) > [Rules, social play and mission scripts](../categories/rules-social-play-and-mission-scripts.md) > MODE-08

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Join each mode before spawn and midway through a scored round

**It passes when:** Compare mission initialization, species limits, time remaining, player rows, team membership and totals

## Proof

A newcomer after a restart with shots in flight, Mission5 and Mission1: one run each, ours only (starbaselate 1, torpedolate 1), read from the logs. The original admits nobody once a round has ended, also after a restart (reopen, three runs), so these scenes cannot be flown on it; our letting them in is a wanted difference.

**Test or tool:** docs/planning/gamemode-system.md

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-la-newcomer-mission5"></a>la-newcomer-mission5 | 2026-12-28 | newcomer-mission5 | starbaselate 1 0b317490 | none: ours only | cea821e next a0cc9877c952 | Inconclusive | A newcomer 26 s after the restart, torpedoes and pulses flying: every number told once, torpedoes in the unused seat's range, all received, the starbase's hull the same on both screens and still falling. One run, ours only |
| <a id="run-la-newcomer-mission1"></a>la-newcomer-mission1 | 2026-12-28 | newcomer-mission1 | torpedolate 1 729d3b14 | none: ours only | cea821e next a0cc9877c952 | Inconclusive | As newcomer-mission5 in Mission1: every number told once, all torpedoes received. One run, ours only |
