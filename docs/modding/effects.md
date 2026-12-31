# Special effects and mission behavior

On a modded game, what a mod's weapons and missions do by script on the host does not happen on OpenBC.

## State on main

| Part | On OpenBC |
|---|---|
| Looks: effects, explosions, models, sounds, menus | the player's own game does these |
| Extra damage or drains a weapon applies by script on the host | not run |
| Mission rules of the mod, waves and computer ships | Remastered's Wave Defense runs from the mod's own script with `--scripts`, its ships fly and fire, and AI Deathmatch too; others are not run; without a script the server has only a [starbase](../papers/matches/station.md), where the mission's data names one |
| Messages a mod invents | not passed on to other players |
| Cloak and wreck-burning times | from the data's `timings` if `mod_data.py` could read them, else the stock ones |

## When something is missing

The server does not report that a mod's rule is absent. `mod_data.py` names in its report some of what it left out,
such as ships the computer flies, but not every rule. Otherwise you see it only as a difference: a special weapon that
does ordinary damage, or a mode that has no enemies. Compare against the original server with the same mod before you rely
on a mode.

## What has been observed

One pair of runs with an experimental build and BC Remastered destroyed a ship by torpedoes only. The kill paid 1,653
points on the original server and 980 on ours. This is one run each, not graded, and the cause has not been
established. The record is in the lab, not in the repository.

## Next step

Fly each special weapon by itself on both servers and record shields, hull and power on two screens.

*Applies to the main branch at `3d4c0b7f`; the observation is from an experimental build of 29 December 2026.*
