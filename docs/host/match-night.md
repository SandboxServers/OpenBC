# Run a community game night

Test the server the day before, tell players what to bring, and write down the time of anything that goes wrong.

## Before

A few days ahead:

- [ ] Choose the build and keep it. Don't upgrade on the day. [Back it up](back-up.md).
- [ ] Set name, mode, system, limits and password in [server.toml](configure.md). A server has eight player
      seats by default, and can have up to 16 ([max_players](../reference/server-toml.md#server)).
- [ ] Turn off sleep on the server PC, and use a wired connection if you can.
- [ ] Test with one person from outside your network, if you have internet players
      ([router and ports](router-ports-firewall.md)).
- [ ] Send the [invitation](../start/invite.md), and the password separately.

Put this in the notice to players:

```text
Game night: <day>, <time and time zone>.
You need Bridge Commander 1.1 with unchanged files. Mods are not supported.
Join: <address>. Password comes separately.
If something goes wrong, tell me the time and what your screen said.
The server keeps a log with addresses, names and chat. I use it only to fix problems.
```

The notice is for the plain game. For a [BC Remastered](../modding/remastered.md) night, name the mod and its version
instead, and ask everybody to **play in full screen**: in a window, the mod's own menu script (seen in AI Deathmatch) can stop a player's game
when a round ends, on the original server too.

## During

1. Start the server with `--console` (and `--no-master` for a private night). Check the
   [three startup lines](quickstart-linux.md#check-that-it-works). Note the clock time you started it.
2. With the first two players, do the [two-player check](quickstart-windows.md#finish-line-2-a-shared-flight).
3. For each incident, write the clock time, the players and what they saw.
4. To remove somebody, use [`kick` or the ban list](passwords-and-bans.md). `players` lists who's there.
5. A player who drops can [rejoin](../play/return.md) with the same name in the same round to get their score back.

Don't change settings during a round: they take a restart, which ends the game and its scores.

## If the server fails

1. Keep the log: don't delete or overwrite it.
2. Start it again the same way, and tell players to rejoin. Scores start from zero.
3. If it fails again, start your previous build from its own folder ([roll back](upgrade-and-roll-back.md#roll-back)).

## After

- Stop the server with Ctrl+C.
- Note the results by hand if you want them; the server saves none.
- [Collect the incidents](incident.md) and [report faults](report-a-bug.md).
- Delete logs you don't need.

## Check that it works

Your notes have a start time, and every complaint has a time and a player.

*Applies to the main branch (there are no releases yet), on Windows and Linux. This is a suggested routine; we haven't
run a full community night with it.*
