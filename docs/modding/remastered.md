# BC Remastered compatibility

**Experimental.** In lab trials a BC Remastered game joined an experimental OpenBC build and got its ship. Main now has
the [tool that makes the mod's data](README.md#make-the-data-from-your-install), but the trials below were not repeated
with a main build, and no full match has been proven.

**Version tried:** BC Remastered 1.2.3. **Date:** 29 December 2026. The run records are in the lab, not in the
repository.

## Evidence by part

| Part | What was seen | Server |
|---|---|---|
| Join, ship choice, flying | 3 of 3 runs | original |
| Join with the stock file list | refused at a changed script | ours |
| Join with a list made from the mod | let in | ours |
| A renumbered ship with stock ship data | you fly on your screen, nobody else sees you | ours |
| Join and get a ship with data made from the mod | seen in single runs | ours, experimental build |
| Scripted deaths scene | one run each; all steps done on ours | both, experimental |
| Points for one kill | lower on ours; smaller gap after a fix, not decided | [study](../papers/studies/scoring-variance.md) |
| Kill by torpedoes only | very different points, one run each | [effects](effects.md) |

## Not covered

- The mod's own missions with computer ships. With `--scripts` the server runs both by the mod's own script, and their
  ships fly and fire. Wave Defense: original games, flown by our test pilot, went through whole rounds; people haven't
  tried it. AI Deathmatch: it starts and its ships fight each other; no game has joined it yet.
- Maps the mod adds, beyond loading the data.
- Special weapons and other rules run by scripts.
- Two people playing a whole match.
- Every ship class. Only a few have been flown.

Figures of one mission don't carry to another, because a mod may number ships differently per mission.

## Before you try

Use a separate copy of the game and keep the way back in [the overview](README.md#keep-a-way-back). Then follow
[prove a modded battle](validation.md).
