# MODE-06: The starbase stands, fires and dies as on the original. Repair, holding fire when blind, no players and many attackers are still to be tried.

[All checks](../README.md) > [Rules, social play and mission scripts](../categories/rules-social-play-and-mission-scripts.md) > MODE-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** For each objective mode test absent players, defenses, AI acquisition, attack and repair

**It passes when:** Compare objective identity, autonomy, team ownership, damage and late join

## Proof

Mission5: the starbase stands where the original's does, a late joiner is told of it, a restart makes a new one, it fires on attackers only (three pairs of starbasefires, the pace varies on the original), its death scores and ends the round. To do: repair, ceasing when blind in a game, no players, several attackers at once

**Test or tool:** docs/planning/gamemode-system.md

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-w2-starbasefires"></a>w2-starbasefires | 2026-12-27 | starbasefires | starbasefires 1 f8ac4424 | original 1.1 dedicated server 81d884e1922c | ab43789 (mission5) b3c149a722c4 | Inconclusive | Attacker shields lost in 80 s, percent points of six facings, original against ours: 44 against 88. The defender lost none on both |
| <a id="run-w1-starbasefires"></a>w1-starbasefires | 2026-12-27 | starbasefires | starbasefires 1 f8ac4424 | original 1.1 dedicated server 81d884e1922c | ab43789 (mission5) b3c149a722c4 | Inconclusive | Attacker shields lost in 80 s, percent points of six facings, original against ours: 89 against 96. The defender lost none on both |
| <a id="run-v1-starbasefires"></a>v1-starbasefires | 2026-12-27 | starbasefires | starbasefires 1 f8ac4424 | original 1.1 dedicated server 81d884e1922c | 3a0f51b (mission5) b3c149a722c4 | Inconclusive | Attacker shields lost in 80 s, percent points of six facings, original against ours: 90 against 91. The defender lost none on both |
