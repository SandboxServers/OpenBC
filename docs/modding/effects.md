# Special effects and mission behavior

On a modded game, OpenBC runs only some of what a mod's weapons and missions do by script on the host, and only with
`--scripts`.

## State on main

| Part | On OpenBC |
|---|---|
| Looks: effects, explosions, models, sounds, menus | the player's own game does these |
| Extra damage or drains a weapon applies by script on the host | With `--scripts`: the hit scripts of Remastered's torpedoes. Some of Orion Delta's are not run. Without it: not run |
| Mission rules of the mod, waves and computer ships | Remastered's Wave Defense runs from the mod's own script with `--scripts`, its ships fly and fire, and AI Deathmatch too; others are not run; without a script the server has only a [starbase](../papers/matches/station.md), where the mission's data names one |
| Messages a mod invents | not passed on to other players |
| Cloak and wreck-burning times | from the data's `timings` if `mod_data.py` could read them, else the stock ones |

## When something is missing

The server does not report that a mod's rule is absent. `mod_data.py` names in its report some of what it left out,
such as ships the computer flies, but not every rule. Otherwise you see it only as a difference: a special weapon that
does ordinary damage, or a mode that has no enemies. Compare against the original server with the same mod before you rely
on a mode.

## Check it yourself

Fly a special weapon by itself on both servers and record shields, hull and power on two screens.
What has been compared for BC Remastered is in [its page](remastered.md).

*Applies to the main branch.*
