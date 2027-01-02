# MODE-01: Every multiplayer mission can be entered on all nine maps, on ours as on the original.

[All checks](../README.md) > [Rules, social play and mission scripts](../categories/rules-social-play-and-mission-scripts.md) > MODE-01

> [!WARNING]
> **To renew, not final.** This check is shown another way, but we can't confirm it on the current build.

**How it is known:** By audit of sources or records.

## What is checked

**Do:** Inventory actual dedicated missions and map combinations including CLI-only choices

**It passes when:** Save labels, paths, restrictions, menu order and successful client entry. Reconcile duplicate Mission3 definitions

## Proof

Shown by `audit`: mode-inventory.md, audited 2 January 2027 by evidence engineering: 27 entries of Mission2, 3 and 5 on nine maps re-read from me1-* (build af0b9d44, original 81d884e1922c); Mission1 on nine maps in the MAP rows.

Inventory (scripts and language file): the menu lists the folders of Multiplayer/Episode by title: Death Match (DM), Defend the Starbase! (DEF), Team Death Match (TDM), UFP vs. Non-UFP Death Match (UVN). Text for Turkey Shoot and The Border Skirmish has no script. Ours takes any script name with -m, and our data files name the modes their own way. Entry shown on all four: Mission1, 2, 5 in earlier scenes, Mission3 in three pairs (uvn 1), maps 1-9 on Mission1. Not tried: the other maps with other missions. 2 January: inventory of missions and maps in mode-inventory.md (session lifecycle): labels, folders, menu order, restrictions, command-line choices and the second Mission3 file. Entry: Mission1 on maps 1 to 9 (scenes map1 to map9, rows MAP-*), Mission2, 3 and 5 on all nine (entrym*, me1-*, af0b9d44, one run a server each, undrawn). Audited by evidence engineering: the 27 entries read again from both games' logs, both flying on the same set with the same ships, no crash or hang; the reading of one Mission3 file checked in server_mode.c.

**Test or tool:** docs/planning/gamemode-system.md

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-ya-mission3-entry"></a>ya-mission3-entry<br><a id="run-yb-mission3-entry"></a>yb-mission3-entry<br><a id="run-yc-mission3-entry"></a>yc-mission3-entry | 2026-12-28 | mission3-entry | uvn 1 ca6eb8cf | 81d884e1922c | 300dd43 next2 db897f169853 | Inconclusive | Mission3: both enter, one side each, see each other, chat and a death scored as on the original |
