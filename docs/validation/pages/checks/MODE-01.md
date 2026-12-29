# MODE-01: The missions on offer are listed and most have been started. Not every map has been tried with every mission.

[All checks](../README.md) > [Rules, social play and mission scripts](../categories/rules-social-play-and-mission-scripts.md) > MODE-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Inventory actual dedicated missions and map combinations including CLI-only choices

**It passes when:** Save labels, paths, restrictions, menu order and successful client entry. Reconcile duplicate Mission3 definitions

## Proof

Inventory (scripts and language file): the menu lists the folders of Multiplayer/Episode by title: Death Match (DM), Defend the Starbase! (DEF), Team Death Match (TDM), UFP vs. Non-UFP Death Match (UVN). Text for Turkey Shoot and The Border Skirmish has no script. Ours takes any script name with -m, and our data files name the modes their own way. Entry shown on all four: Mission1, 2, 5 in earlier scenes, Mission3 in three pairs (uvn 1), maps 1-9 on Mission1. Not tried: the other maps with other missions.

**Test or tool:** docs/planning/gamemode-system.md

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | mission3-entry | uvn 1 ca6eb8cf | 300dd43 next2 db897f169853 | Inconclusive | Mission3: both enter, one side each, see each other, chat and a death scored as on the original |
| 2026-12-28 | mission3-entry | uvn 1 ca6eb8cf | 300dd43 next2 db897f169853 | Inconclusive | Mission3: both enter, one side each, see each other, chat and a death scored as on the original |
| 2026-12-28 | mission3-entry | uvn 1 ca6eb8cf | 300dd43 next2 db897f169853 | Inconclusive | Mission3: both enter, one side each, see each other, chat and a death scored as on the original |
