# BC Remastered compatibility

**BC Remastered Deathmatch can be played on OpenBC.** It has been compared with the original server running the same mod.
It isn't identical. AI Deathmatch can be tried; the mod's other modes aren't ready.

**Version needed:** BC Remastered 1.2.3, on the host's PC and on every player's. **Date:** 31 December 2026. The run
records are in the lab, not in the repository.

## Host it

Make the server's data from your own modded game, as [the overview](README.md#make-the-data-from-your-install) says, and
start the server with `--scripts` and the game's folder. Without `--scripts`, what the mod's special torpedoes do to a
ship by script doesn't happen. Players need the same mod version
([if they're refused](../play/why-was-i-refused.md#the-server-plays-with-bc-remastered)).

### AI Deathmatch

Two sides fight, each with ships that nobody flies. Start the server with `--scripts` and the mission
`Multiplayer.Episode.Mission4.Mission4`, and name the ships in [`server.toml`](../reference/server-toml.md):

```toml
[game]
team1_ships = ["Galaxy", "Sovereign"]
team2_ships = ["Warbird", "BirdOfPrey"]
```

**Set a time limit.** Only the clock ends a round of this mode. The mod shows a kill limit too, but nothing in it ever
looks at it. That is so on the original server as well, and we leave it as the mod has it.

**Play it full screen.** At the end of a round the mod's own menu script makes an error in every player's game, on the
original server too. A game in a window then stands still, with a script console open. As we read it, a full-screen game
writes the error down and goes on; we haven't tried that yet.

## What was compared

Stock games with the mod, on the original server and on ours. Battles were flown by the lab's test pilot, mostly two
players on one map. Some runs used builds that aren't on the main branch yet.

| Part | What was seen |
|---|---|
| Whole Deathmatch rounds, twelve pairs | In nine, every death, respawn, leaving and coming back, the end by score and the restart matched; in the other three one server fitted in a kill more. The three newest pairs, on a build that isn't on the main branch yet, agreed in every step. Points at the end can differ, mostly by which shield is hit first. |
| Ships | The figures of 99 ships, read off an original server with the mod, match; 96 sizes are exact. |
| Maps | Besides the one the rounds were flown on: one fight on each server on each of the game's other eight maps and the mod's seven new ones. Hull, shields and kills came out the same, apart from what a ram breaks off. |
| Team Deathmatch, Federation and Starbase Assault | Three pairs of games each: start, sides, ship list, scores, end of round and restart alike. Compared much less than Deathmatch; what the starbase's guns do wasn't compared. |
| AI Deathmatch | Three pairs of games, one round and a restart each, with two players and four computer ships. On both servers the computer ships fight each other, and those left over turn on the player of the other side, in every one of them. |
| Joining | Up to 16 players, with real games and test clients. A player whose files differ is refused with the same message. |

## Known differences

| What | Where |
|---|---|
| Phasers take a little more off a shield than on the original, about 4 % on average, so some ships die a little sooner. The plain game has this too. | All ships |
| Some weapon groups that the original lets you shoot away can't be hit, so those weapons keep working. Seen on the Danubes and the Delta Flyer. | Eleven ships: both Danubes, Founder, Deep Space Nine, the Borg cubes, sphere, diamond and rectangle, the Delta Flyer |
| Some shots start in the wrong place, by at most 1.6 units, which can change which system they hit. | Deep Space Nine, the Cardassian starbase and outpost, the Krenim timeship |
| In AI Deathmatch the computer ships come back with every round. On the original no new ones come. One left over from the round before stays on the server alone: the players don't see it, and the player of the other side loses shields and hull to it ([DIFF-43](../validation/deliberate-differences.md)). | AI Deathmatch |
| The Borg rectangle's steering pulse bolts always hit; the original loses some of them. Kept on purpose ([DIFF-26](../validation/deliberate-differences.md)). | Borg rectangle |

## Not ready

- **AI Deathmatch:** flown by test pilots only, on one map with one choice of ships. People haven't tried it.
- **Wave Defense:** with `--scripts` the server runs it by the mod's own script. It has been flown a little, with test
  pilots, and isn't shown to play as on the original.
- **Orion Delta over Remastered:** [tried much less](orion.md).

## Before you try

Install the mod over a complete GOG installation of the game, not over the mod's download alone. If your game shows
**Retry** or **Quit Game** after `Connection completed. Loading...`, look for `texture.dat` beside `stbc.exe`: GOG's
installation brings it, the mod's download doesn't. We saw this once, and the game joined with the file in place.

**The game closes a few seconds after it starts?** We saw this with BC Remastered at 1920x1080 on two PCs, every time on
the one we tested further. It happens as the first film starts. Open `options.cfg` in the game's folder and set
`Display Width|1280` and `Display Height|720`. With that it started, both times we tried. It doesn't happen on every PC.

**To keep 1920x1080 full screen**, put the small films in place of three large ones. In the game's `data/Movies` folder:

1. Rename `BCLogo1080.bik`, `Opening1080.bik` and `Back1080.bik`, for example by adding `.large` to each name.
2. Copy `BCLogo480.bik`, `Opening480.bik` and `Back480.bik`, and give the copies the three names you just freed.

To undo it, delete the copies and rename the large files back. We tried this twice on one laptop, as far as the main menu
for five minutes each, without a crash, where that laptop had crashed six times out of six. No round has been played that
way yet. Don't use 1600x900: the mod lacks an icon file for it, and the game crashed both times we tried.

Use a separate copy of the game and keep the way back in [the overview](README.md#keep-a-way-back). To check your own
setup, follow [prove a modded battle](validation.md).
