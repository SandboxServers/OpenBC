# Ship data

The server takes every ship, weapon and map from the JSON files in `data/vanilla-1.1/`. This page lists what's in
them. For what they're for, see [How the server checks files and knows the ships](../how-it-works/file-checks-and-data.md).

Jump to: [ships](#ships) · [projectiles](#projectiles) · [files](#folder-layout). How the server loads them, and what
happens to a missing file, is in [Profile metadata and schema](profile-format.md).

## Ships

`--ship` of `openbc-bot` takes the name in the second column. Capital letters don't matter.

| Folder | Name | Species number | Faction | Players may fly it |
|---|---|---|---|---|
| `akira` | Akira | 1 | Federation | yes |
| `ambassador` | Ambassador | 2 | Federation | yes |
| `galaxy` | Galaxy | 3 | Federation | yes |
| `nebula` | Nebula | 4 | Federation | yes |
| `sovereign` | Sovereign | 5 | Federation | yes |
| `birdofprey` | BirdOfPrey | 6 | Klingon | yes |
| `vorcha` | Vorcha | 7 | Klingon | yes |
| `warbird` | Warbird | 8 | Romulan | yes |
| `marauder` | Marauder | 9 | Ferengi | yes |
| `galor` | Galor | 10 | Cardassian | yes |
| `keldon` | Keldon | 11 | Cardassian | yes |
| `cardhybrid` | CardHybrid | 12 | Cardassian | yes |
| `kessokheavy` | KessokHeavy | 13 | Kessok | yes |
| `kessoklight` | KessokLight | 14 | Kessok | yes |
| `shuttle` | Shuttle | 15 | Federation | yes |
| `cardfreighter` | CardFreighter | 16 | Cardassian | yes |
| `fedstarbase` | FedStarbase | 30 | Federation | no |
| `fedoutpost` | FedOutpost | 29 | Federation | no |
| `cardstation` | CardStation | 28 | Cardassian | no |
| `cardstarbase` | CardStarbase | 27 | Cardassian | no |
| `cardoutpost` | CardOutpost | 26 | Cardassian | no |
| `drydock` | DryDock | 22 | Federation | no |
| `commlight` | CommLight | 21 | Cardassian | no |
| `commarray` | CommArray | 20 | Federation | no |
| `spacefacility` | SpaceFacility | 19 | Federation | no |
| `biranustation` | BiranuStation | 36 | Neutral | no |

The ones players may not fly are Mission5's starbase and the stations and outposts of the single-player systems. Each was surveyed on the running game: a station that was not is left out of the data, as the data tool says when it runs, because wrong part numbers get a joining player's ship refused.

## Projectiles

| File | Name | Type number |
|---|---|---|
| `disruptor` | Disruptor | 1 |
| `photontorpedo` | Photon | 2 |
| `quantumtorpedo` | Quantum | 3 |
| `antimattertorpedo` | Antimatter | 4 |
| `cardassiantorpedo` | Photon | 5 |
| `klingontorpedo` | Adv. Photon | 6 |
| `positrontorpedo` | Positron | 7 |
| `pulsedisruptor` | Disruptor | 8 |
| `fusionbolt` | FusionBolt | 9 |
| `cardassiandisruptor` | Cardassian Disruptor | 10 |
| `kessokdisruptor` | Kessok Disruptor | 11 |
| `phasedplasma` | Phased | 12 |
| `positrontorpedo2` | Positron | 13 |
| `photontorpedo2` | Photon | 14 |
| `romulancannon` | Disruptor | 15 |

## Folder layout

| Path | Contents |
|---|---|
| `manifest.json` | `ships` and `projectiles`: which folders and files to load. `version` and the optional `timings`, [below](#timings). |
| `ships/<ship>/ship.json` | The ship's figures. |
| `ships/<ship>/subsystems.json` | Each system and weapon on the ship. |
| `ships/<ship>/serialization.json` | The order in which systems are sent to players. |
| `ships/<ship>/power.json` | Reactor and batteries. |
| `ships/<ship>/hull.json` | Shape of the hull. A ship without it is hit as a ball. |
| `ships/<ship>/hull.model` | Only in a mod's data: the hull as triangles, for where shots meet it. |
| `projectiles/<type>.json` | One kind of torpedo or pulse shot. |
| `maps/system-<n>.json` | What's in star system `<n>`, where the players start. |
| `maps/system-<n>-<k>.json` | The other places of a system that ships warp between (Albirea, Poseidon). |
| `gamemodes/<mission>.json` | What the server knows of a mission, [below](#mission-files). |

## ship.json

| Keys | What they describe |
|---|---|
| `name`, `species_id`, `faction`, `data_checksum` | Which ship it is. |
| `species`, `stationary`, `attack_script` | What a modded game's own scripts ask a ship for: its species number (another one than `species_id`), whether it stands still, as a station does, and the script it attacks with when the computer flies it. Only [`--scripts`](../modding/toml-reference.md) needs them. |
| `flyable` | `false` means only the server flies it. Without the key, players may. |
| `in_menu` | `false` means the game's or the mod's ship menu doesn't list it: computer captains never take it. Nor do they take a ship without weapons or one that can't move. |
| `hull_hp`, `radius`, `mass`, `rotational_inertia` | Hull strength and body. |
| `blast_damage`, `blast_reach` | The blast a ship of the server's ends in: its strength in the middle, and how far it goes. Only where a mod has a rule of its own. Without them it is the unmodded game's: a tenth of the hull, as far as twice the `radius`. |
| `max_speed`, `max_accel`, `max_angular_accel`, `max_angular_velocity` | Flight limits. |
| `shield_hp`, `shield_recharge` | Strength and recharge of the six shield faces. |
| `sensor_range` | How far the sensors reach. |
| `phaser_banks`, `torpedo_tubes`, `pulse_weapons`, `tractor_beams` | How many of each. |
| `phasers_single`, `pulses_single`, `can_cloak`, `has_tractor` | What the ship can do. |
| `pulses_aimed` | Whether a ship flown by a script fires its cannons only with the target ahead of one of them. Older data lacks it: they are aimed then. |
| `torpedoes_aimed` | What the ship's own file says, not used: the game aims every ship's torpedoes, and so does the server. |
| `torpedo_types`, `torpedo_store` | Torpedo types carried, and how many of each. |
| `max_repair_points`, `num_repair_teams` | Repair crews. |

## subsystems.json

Each entry has a `type`: `hull`, `shield`, `sensor`, `power`, `impulse_engine`, `warp_engine`, `repair`, `cloak`,
`phaser`, `pulse_weapon`, `torpedo_tube` or `tractor_beam`. A system has the keys that apply to it.

| Keys | What they describe |
|---|---|
| `name`, `type` | Which system it is. |
| `position`, `damage_point`, `radius` | Where it is and how big. |
| `max_condition`, `disabled_pct`, `repair_complexity` | Damage and repair. |
| `is_critical`, `is_targetable` | Whether losing it destroys the ship, and whether it can be aimed at. |
| `normal_power` | Power it draws. |
| `max_damage`, `max_charge`, `min_firing_charge`, `recharge_rate`, `discharge_rate`, `max_damage_distance`, `damage_radius_factor` | Beam weapons. The server drains every phaser bank by 1 a second and doesn't use `discharge_rate` for it. |
| `weapon_id`, `projectile`, `cooldown_time` | Which weapon it is, what it shoots and how often. |
| `forward`, `up`, `right`, `direction`, `arc_width`, `arc_height`, `length`, `width` | Where a weapon points and what it can reach. |
| `reload_delay`, `max_ready`, `immediate_delay` | Torpedo tubes. |
| `cloak_strength` | Cloaking device. |
| `max_repair_points`, `num_repair_teams` | Repair system. |

## serialization.json

The order and nesting of this list are part of the protocol. Don't reorder it for a stock ship.

| Keys | What they describe |
|---|---|
| `name`, `format`, `children` | The system, how its state is sent (`base`, `powered` or `power`) and its parts. |
| `max_condition`, `normal_power`, `power_mode` | Strength, power draw and which battery it draws from. |
| `part` | The number the game gives the system within its ship. |
| `weapons` | For a weapon group with no weapons in it, what it is for. |
| `position`, `damage_point`, `radius`, `disabled_pct`, `is_targetable`, `repair_complexity` | Of a pod or nacelle; of a weapon group only where a mod made it one that can be hit. |

## power.json

| Keys | What they describe |
|---|---|
| `power_output` | What the reactor makes. |
| `main_battery_limit`, `backup_battery_limit` | Battery sizes. |
| `main_conduit_capacity`, `backup_conduit_capacity` | How fast the batteries can be drawn. |

## hull.json

| Keys | What they describe |
|---|---|
| `low`, `high`, `cells` | The box around the hull and how it's divided. |
| `runs` or `filled` | Which cells the hull fills. |
| `surface` | Points of the hull in the filled cells. |
| `shield_low`, `shield_high` | The box the shields use. |

## hull.model

The hull of a mod's ship as triangles, which shots meet instead of the cells of `hull.json`.
[`mod_data.py`](../modding/README.md#make-the-data-from-your-install) writes it from the ship's own model.
The server looks for it only in a mod's data, and doesn't start on one that is damaged.

| Bytes | What they are |
|---|---|
| 8 | `OBCHULL1` |
| 4 and 4 | How many points and how many triangles, each at most 262,144. |
| 12 a point | Where it is on the ship, three floats. |
| 12 a triangle | The numbers of its three points, counted from 0. |

All numbers have the low byte first. Every point lies within the box `hull.json` names. All ships' models together
may take 256 MB of memory.

## Projectile files

| Keys | What they describe |
|---|---|
| `name`, `script`, `net_type_id`, `wire_kind` | Which projectile it is and how it's sent. |
| `damage`, `damage_radius_factor`, `power_cost` | Harm done and power used. |
| `launch_speed`, `lifetime`, `guidance_lifetime`, `max_angular_accel` | Flight and guidance. |

## Map files

| Keys | What they describe |
|---|---|
| `name` | The system's name. |
| `unfit` | Only in the file players start in: why this map can't be played by several people, for example because the mod places its planets at random on each machine. The server leaves such a map out of the list of maps and of `--all-maps` and says so in its log, and doesn't start on it. [`mod_data.py`](../modding/README.md#make-the-data-from-your-install) writes it. |
| `bodies` | Suns, planets and asteroids, each with `kind`, `name`, `position`, `radius`, `extent`, `atmosphere`, `shield_damage` and `hull_damage`. |
| `nebulae` | Each with `spheres`, `shield_damage`, `hull_damage` and `sensors`, the part (0 to 1) of their range sensors keep on a ship inside; 1 if absent. |
| `ships` | Ships and stations of the map that belong to no player, [below](#ships-of-a-map). The stock maps have none. |

### Ships of a map

The server makes these ships and tells every player of them. Up to 64 fit in one map with all its places. Each has:

| Key | What it says | Without it |
|---|---|---|
| `name` | Its name, up to 31 letters. | Must be there. |
| `species` | Which ship it is, a `species_id` of the ship data. | Must be there. |
| `position` | Where it stands: x, y, z. | Must be there. |
| `forward`, `up` | Which way it points and which way is up for it. | Along y, z is up. |
| `hull` | The part of its hull it starts with, above 0 up to 1. | 1 |
| `team` | Its side, 0 or 1. | None |
| `fires` | `never`, `when shot at` or `on sight`. It fires its phasers, at ships that aren't of its side. | `never` |
| `fires_after` | Seconds until it may fire. | 0 |
| `fires_within` | How near a ship must be. 0 is any distance. | 0 |
| `new_round` | `true`: each round starts with a new one. `false`: a damaged or lost one stays so until the map changes. | `false` |
| `ends_round` | `true`: the round ends when it is lost. It then comes back with each round. | `false` |
| `scores` | `true`: hurting and destroying it gives points, as with the starbase. | `false` |

These ships stand still. If a player's game builds the same ship from its own map script, the server tells that game to
remove its copy, so everybody has the same one. On the original each copy stays.

## Mission files

The server looks for `gamemodes/<mission>.json`, the last part of the mission's script name in lower case. The keys are
`script` (the whole mission name), `teams`, `starbase` (a species number, or none), `spectators`, `short_name` (for the
server list) and `unsupported` (a reason; the server then refuses to start it) and `by_script` (true: the mission's own script has the
rules, so the server wants `--scripts` for it). `side0_faction`, in a team game, names the faction whose ships the first side's computer captains fly, the other side's flying all the rest; `data/vanilla-1.1` has it for Mission3, as the original's ship menu does. The four stock missions are known without
a file, unless the data's `version` isn't `vanilla...`. Of the files in `data/vanilla-1.1/gamemodes` the server reads `mission3.json`; the others
have other names, so it doesn't.

## Timings

`timings` in `manifest.json` changes times for every ship: `cloak_seconds`, `shields_after_cloak_seconds`,
`wreck_burns_seconds` and `wreck_burns_longer_seconds`, each from 0 to 60. A key left out keeps the stock value.
[`mod_data.py`](../modding/README.md#make-the-data-from-your-install) writes it.

## Single-file data

`--data` also takes one JSON file with `ships` and `projectiles` lists. There a ship holds its `subsystems`,
`serialization_list` and power figures itself. It has no hull shapes or maps.

*Applies to the main branch. There are no releases yet.*
