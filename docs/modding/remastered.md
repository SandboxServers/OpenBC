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

**Leave map 7 (Multi7) out.** The mod's script finds no free place for computer ships there, it seems because the sun covers the middle of the map.
The original server stands still at the start; ours doesn't start and says so in its log.

**Set a time limit.** Only the clock ends a round of this mode. The mod shows a kill limit too, but nothing in it ever
looks at it. That is so on the original server as well, and we leave it as the mod has it.

**Keep the rounds short, about eight minutes.** A computer ship that is lost comes back with the next round only. In
trials with four a side and one player, the battle was over three to five minutes after it began. Whoever comes to an
empty server gets a new round with all ships: they fight on while nobody is there.

**Tell your players to play in full screen.** When a round ends, the mod's own menu script fails in every player's game,
with the original server as with ours. A full-screen game goes on into the next round. A game in a window stands still,
with an error console open. Typing `resume` there and pressing Enter brings it back only sometimes; if it doesn't, its
player has to close the game and join again. With eight-minute rounds and four ships a side, all four tries in full
screen on OpenBC went on into the next round, and the one in a window stopped. We don't change the mod's files. Where you
offer [the players' file](../play/long-battles-file.md#the-end-of-a-round-with-bc-remastered), it keeps this error away
from the games that take it.

## What was compared

Stock games with the mod, on the original server and on ours. Battles were flown by the lab's test pilot, mostly two
players on one map. Some runs used earlier builds.

| Part | What was seen |
|---|---|
| Whole Deathmatch rounds, twelve pairs | In nine, every death, respawn, leaving and coming back, the end by score and the restart matched; in the other three one server fitted in a kill more. The three newest pairs agreed in every step. Points at the end can differ, mostly by which shield is hit first. |
| Ships | The figures of 99 ships, read off an original server with the mod, match; 96 sizes are exact. |
| Maps | Besides the one the rounds were flown on: one fight on each server on each of the game's other eight maps and the mod's seven new ones. Hull, shields and kills came out the same, apart from what a ram breaks off. |
| Team Deathmatch, Federation and Starbase Assault | Three pairs of games each: start, sides, ship list, scores, end of round and restart alike. Compared much less than Deathmatch; what the starbase's guns do wasn't compared. |
| AI Deathmatch | Three pairs of games, one round and a restart each, with two players and four computer ships. On both servers the computer ships fight each other, and those left over turn on the player of the other side, in every one of them. |
| Joining | Up to 16 players, with real games and test clients. A player whose files differ is refused with the same message. |

## Known differences

| What | Where |
|---|---|
| Phasers take a little more off a shield than on the original, about 4 % on average, so some ships die a little sooner. The plain game has this too. | All ships |
| The torpedo launchers are lost somewhat earlier than on the original. Why isn't known yet. | Delta Flyer |
| Some shots start up to half a unit away from where they do on the original. | The Cardassian outpost, the Krenim timeship |
| In AI Deathmatch the computer ships come back with every round. On the original no new ones come. One left over from the round before stays on the server alone: the players don't see it, and the player of the other side loses shields and hull to it ([DIFF-43](../validation/deliberate-differences.md)). | AI Deathmatch |
| The Borg rectangle's steering pulse bolts always hit; the original loses some of them. Kept on purpose ([DIFF-26](../validation/deliberate-differences.md)). | Borg rectangle |

## Long battles

**Without the torpedo fix a long fight closes the game after about half an hour.** In three-hour Deathmatch tests with
one game with the mod among seven computer captains fighting without a pause: without the fix the game closed after 25
and 32 minutes; with it, both games were still running after three hours. A host turns it on with `--torpedo-fix`, and
each player is asked once to accept [one small file](../play/long-battles-file.md).

**A new round doesn't start the count anew.** Without the fix, with 20-minute rounds and changing maps, the game closed
after 36 and 38 minutes; with rounds that ended on score, on one map, after 25 and 44. A quieter game takes longer. All
of this is a few runs each, on OpenBC only.

## Not ready

- **AI Deathmatch:** flown by test pilots only, on one map with one choice of ships. People haven't tried it.
- **Wave Defense:** with `--scripts` the server runs it by the mod's own script. With test pilots, and the
  waves ended by order, all 21 waves and the boss ship came, 3 of 3 times. On the original's server the same never got
  past wave 17 in four tries: there a player's ship lost in the pause between two waves stops the server for good.
  How hard the waves are next to the original isn't shown.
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
way yet. The small films look coarser, and the names in the credits come late. The server doesn't check these files. The
campaign's closing films, `FinalLose`, `FinalLose2`, `FinalLose3` and `FinalWin`, also come in large versions; the same
swap should help for them, untested. Don't use 1600x900: the mod lacks an icon file for it, and the game crashed both times we tried.

Use a separate copy of the game and keep the way back in [the overview](README.md#keep-a-way-back). To check your own
setup, follow [prove a modded battle](validation.md).
