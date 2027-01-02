# Special effects and mission behavior

On a modded game, OpenBC runs only some of what a mod's weapons and missions do by script on the host, and only with
`--scripts`.

## State on main

| Part | On OpenBC |
|---|---|
| Looks: effects, explosions, models, sounds, menus | the player's own game does these |
| Extra damage or drains a weapon applies by script on the host | With `--scripts`: the hit scripts of Remastered's torpedoes, and [Orion Delta's seven](orion.md) with such scripts. Without it: not run |
| What such a hit puts off: systems that come back after some seconds, damage again and again | With `--scripts`: the server calls the mod's function when its time has come |
| Mission rules of the mod, waves and computer ships | Remastered's Wave Defense runs from the mod's own script with `--scripts`, its ships fly and fire, and AI Deathmatch too; others are not run; without a script the server has only a [starbase](../papers/matches/station.md), where the mission's data names one |
| Computer ships that run into each other | With `--scripts`: pushed apart and hurt, as on the original. Where the mod numbers them like players' ships (BC Remastered), its own script decides the harm. Stations aren't moved or hurt |
| Messages a mod invents | not passed on to other players |
| Cloak and wreck-burning times | from the data's `timings` if `mod_data.py` could read them, else the stock ones |

## What a hit puts off

A mod's hit can switch something off and have it come back later. The script tells a clock, the clock sends the ship a
message, and the ship calls the script's function. OpenBC keeps those clocks itself:

- They belong to the ship that was hit. When it dies, leaves or gets a new ship, they end with it.
- The server keeps a limited number of them in all. What goes beyond that isn't put off, and the log says so once.
- At the start every weapon's script is tried on made-up ships, with what it puts off. One that needs something OpenBC
  doesn't have is named in the log, and its hits do plain damage.
- A script that only fails on single ships, because the mod's own list doesn't have them, is used for all the others.

## When something is missing

At the start the log names every weapon whose script can't be used. For the rest:
the server does not report that a mod's rule is absent. `mod_data.py` names in its report some of what it left out,
such as ships the computer flies, but not every rule. Otherwise you see it only as a difference: a special weapon that
does ordinary damage, or a mode that has no enemies. Compare against the original server with the same mod before you rely
on a mode.

## Check it yourself

Fly a special weapon by itself on both servers and record shields, hull and power on two screens.
What has been compared for BC Remastered is in [its page](remastered.md).

*Applies to the main branch.*
