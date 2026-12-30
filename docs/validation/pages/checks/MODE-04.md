# MODE-04: Which ships a side may pick is limited only in the player's own menu; neither server refuses any. The faction mode itself has not been compared yet.

[All checks](../README.md) > [Rules, social play and mission scripts](../categories/rules-social-play-and-mission-scripts.md) > MODE-04

> [!WARNING]
> **Inconclusive. This is not final.** Tried, and the evidence does not settle it. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Mission3 faction selection with each side and ship class

**It passes when:** Compare legal hull lists, rejected choices, allegiance, team display, scoring and rejoin restrictions

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene sides) flew without a drawn screen, where that is not shown to read the same as a drawn one. It says nothing yet about players who see the game.

Read from the original's scripts, not flown: Mission3Menus builds the ship buttons of the chosen side only; nothing on the host checks the ship against the side, so no refusal is to be expected from either server. Scene sides 1 is written to fly it. Not run yet. Learned in Mission2: the original's team missions build a score line for the player at the host's own PC. A dedicated host has none, so the script fails when a player joins or leaves. In a window the original then opens a console and stands still until somebody types resume; on a full screen it should go on (from the source, not tried). That stopped every team scene in the lab. The lab's host now steps over the error, and two original clients played a team game to the end of the scene; three pairs of repeats have run since (MODE-03). Found on the way and fixed: a self-destruct gave the other team a kill, and the team choice did not come back to its sender

**Test or tool:** docs/planning/gamemode-system.md

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-life-sd"></a>life-sd | 2026-12-30 | Mission3 sides | sides 3 fbf571f2 | original 1.1 dedicated server 81d884e1922c | 27ea3275 | Inconclusive | Three pairs, all steps as on the original; one shield reading within the spread of the original itself. Undrawn on a scene not proven undrawn |
