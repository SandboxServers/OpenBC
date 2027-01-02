# The file a server may offer you

A server can offer your game one small file of OpenBC's own, which puts off a crash in long battles and can also mend
the round clock. It does so only if its host turned that on. You're asked first, and you can say no and still play,
except on a server with the single-player systems, which [can't be played without it](#servers-with-the-single-player-systems).

| Part | What it's against | A host turns it on with |
|---|---|---|
| Torpedoes | After a few thousand torpedoes and pulse shots have flown, Bridge Commander can close without a word. | `--torpedo-fix` |
| Round clock | After changes of map, the countdown on your screen races. | `--clock-fix`, which brings the torpedo part too |
| Single-player systems | Not a mend: it puts the single-player game's star systems into your Set Course menu. | `--all-systems`, with `--torpedo-fix` |
| Stations | Not a mend: it adds the Starbase 12 and Vesuvi systems with their stations, and [docking at Starbase 12](#docking-at-starbase-12). | `--stations`, with `--all-systems` |
| Round end | In BC Remastered's AI Deathmatch, a game in a window can stop at an error console as a round ends. | Nothing of its own: it comes with any of the others where the mod needs it |
| Torpedo light | About a minute after a ship that fired a torpedo has warped, your game can close with `Runtime Error! R6025`. | `--light-fix` (experimental), which brings the torpedo part too |

They come in the same file and the same box, so you're asked once. The torpedo part has helped with BC Remastered
([long battles](../modding/remastered.md#long-battles)) and, tried once, with Orion Delta; the round clock part hasn't
been tried with a mod.

## The box you see when you join

Your game shows its own warning about receiving a file, with **OK** and **Cancel**. The words are the game's, written for
any file a host sends. It says that your mission files don't match the host's, that such files may be harmful, and that
it **recommends Cancel**. It also says you can't join without them.

![The game's warning box about files from the host, over a black screen, with an OK button and a Cancel button](images/long-battles-file-box.png)

**You can join without this file,** unless the server has the single-player systems. Press **Cancel**, then join again
with the same name: you're let in and aren't offered it.

Where the file is optional:

| You choose | What happens |
|---|---|
| **OK** | The game keeps the file and you join. |
| **Cancel** | You leave the server. Join again to play without the file. |

The server offers you the file once while it runs. It knows you by your address and player name, so after **Cancel**,
join again with the same name. You aren't asked again until the server is started anew. If you leave the box unanswered
for two minutes, the server puts you out; join again and you're let in without it. If your game can't write the file,
you're let in without it.

## Servers with the single-player systems

On a server started with `--all-systems`, you need the file with the systems part. If you don't have it and press
**Cancel**, or your game can't keep it, you're disconnected, and you're offered it again each time you join. If you have
that part already and say no to a newer file, for the clock part, you can join again with what you have and aren't asked
again.

The reason: in our tests, a game without the file, beside one with it that warped from system to system, stopped for
good in two runs of three. The third showed a ship without a name.

## Docking at Starbase 12

On a server with stations, you can dock at Starbase 12 to be repaired and restocked. It's the single-player game's own
docking.

*Flown with stock games: docking, being refused under fire, your ship destroyed or the round ending while you dock, a
destroyed station, damaged side impulse engines, two ships at once, and a poor connection. Not yet flown: computer captains
holding fire.*

1. Choose Starbase 12 under **Set Course** and go there.
2. At the helm menu, choose **Dock**. You don't need to be near the station or on a certain side.

The game then takes over: an outside camera shows your ship fly in, Commander Graff's room fills the screen with a short
greeting in subtitles, your ship flies out, and your panels come back. You can't steer or call it off until it ends.
Your ship then coasts at slow impulse until you take over, for example with **All Stop**. A large ship is drawn smaller
on your own screen while it's inside.

| You get | Who fills it |
|---|---|
| Hull and every system, destroyed ones too, all six shields and both batteries | The server, so everybody sees it |
| Torpedoes of every type and in the tubes, phaser and pulse charge, probes, and the holes in your hull as you see them | Your own game |

Your crew isn't restored.

**Switch your cloak off before you dock.** While you're cloaked, or have asked to cloak, the starbase neither repairs
you nor says why. That holds even with a damaged cloaking device, as long as it's still switched on.

**You aren't repaired while you're under fire.** If your hull, a system or a shield was hurt, or you fired, in the 10
seconds before you stop at the dock, the chat says `Starbase 12: no repairs while you are under fire`. Graff still
greets you, your torpedoes are still filled, and you leave unrepaired. If you leave before the 10 seconds are over, you're still damaged: wait, then dock again. When the
repair happens, the chat says `Starbase 12: your ship is repaired`.

The station fires back at a ship that has shot at it, also one that wants to dock. You aren't repaired until 10 seconds
after its last hit.

[Computer captains](../how-it-works/bots.md#captains-the-server-runs-itself), where the host runs them, can shoot at you
while you fly in. From the moment you're at the dock, they leave your ship alone if it hasn't been hit and you haven't
fired for 10 seconds, until you leave or fire, for at most 90 seconds a visit. Other players can always fire.

If your ship is destroyed, or the round ends, while you dock, your next ship starts as usual and can dock again.

Other players see your ship jump, fly in and fly out, and their displays show it whole again. Holes in your hull stay on
their screens until your next ship. Someone who joins later doesn't see them.

Two ships can dock at once, and ships don't collide at the dock. The station belongs to no side. If it's destroyed, it
repairs nobody until the next round. If that happens just before you choose **Dock**, you still get the docking flight
and your torpedoes, but no repair.

If your game has an older copy of the file, take the new one and restart your game once.

## The torpedo part

**It puts the crash off a long way. It isn't shown to cure it.** We tested version 1 of the file three times, for about an hour,
with stock games and a test server flying 64 computer captains, the games' windows minimized:

- A game without the file closed after 8 to 9 minutes, all three times.
- All six games with the file were still running at the end of the hour.
- Later, in three-hour Deathmatch games with one stock game among seven computer captains: without the file, a game
  stopped after 69 to 85 minutes of constant fighting, all seven times. With the file, all four games were still
  running after three hours.
- New rounds and changes of map don't start the count anew. With 20-minute rounds and changing maps, and without the
  file, a game stopped after 72, 83 and 86 minutes. A quieter game takes longer.
- The game closes when an internal count, about 10,000 in these tests, runs out. With the file, each new ship of yours
  still took about 50 to 150 of it.

### What it changes

The game loses a little memory each time a bridge menu asks a torpedo or pulse shot for its name. The file stops the
menus asking. It changes no file of the game or of a mod, and flight and damage are the same.

The menus aren't the only place the game loses this memory. For the others, the file also puts a reserve by, which
takes about 16 MB of your game's memory until you close the game.

We tested the reserve on its own, without the change to the menus, for about an hour with 64 computer captains. Both
games that had it were still running at the end and had used less than 2 percent of it. The game without it closed after
about 9 minutes. The whole file hasn't yet been tested in battles much longer than that, so it may not cure the crash
completely.

## The round clock part

The game has a fault: each time a server moves everybody to another map and sends the round's time again, your game
starts one more countdown and leaves the old clock on the screen. After a few maps the time left races. So where the
maps change, OpenBC sends the time only to a game that has this part, and that game keeps one countdown and one clock.

We flew this with stock games through ten changes of map in one stay, with a game that joined in the middle of a round
and one that left and joined again: each game's time left went down one second a second throughout.

A game that has this part from another server is shown the countdown without being asked, also where the file isn't
offered.

## Leaving a game in a window

Every copy of the file cures a freeze of the original game, whichever part the host asked for. Now and then, a game run
in a window stops at an error console as you leave a game with a time limit: its countdown ticks once more after the
clock is gone. The file takes the countdown off first. If you had an older copy, you're asked once more; take the new
one and restart your game once.

## The end of a round with BC Remastered

In the mod's AI Deathmatch, a game run in a window can stop at an error console when a round ends. The game tells the
mod's ship menu about a ship that is already gone, and the menu asks that ship what it is. With this part, such a notice
is passed over. Every other notice goes to the mod as before, and no file of the mod is changed.

A server puts this part in only when it runs a mod whose menu needs it. Without the file, play that mode in full screen:
the error comes there too, but the game goes on.

## The crash a minute after a warp

*Experimental.* A torpedo lights up the ship that fired it, and the ship it flies at when it is close. When the torpedo
ends, after up to 60 seconds, the game takes the light off both, but looks for them only in the torpedo's own region. A
ship that has gone to another region keeps a light that is no more. As your game draws that ship, it can close with
`Runtime Error! R6025 - pure virtual function call`. It doesn't matter who fired. This is a fault of the original game,
and it happens on the original server too.

With this part, your game makes its lists of lights anew before each picture, for a little over a minute after any ship
has changed region. How torpedoes fly, what they hit and the damage they do stay the same.

## It stays on your PC

The file is kept in your game's folder `scripts/Multiplayer` until you remove it. A server that offers it sees that you
have what it offers and doesn't ask. If your file is older, or has no clock part and the server offers one, you're asked
again, and **OK** replaces your file as you join. **Cancel** leaves the file you have where it is.

**After a newer file replaces an older one, restart your game.** The game reads the file once each time it runs, so the
older one can stay in use until you close it.

The game doesn't read the file when it starts. It does so when you join a server that checks your game's files, and keeps
it in use until you close the game. A game that only plays the campaign never runs it.

It also works on other servers, including the game's own. We have seen this with stock games for the torpedo part, on an
OpenBC server without `--torpedo-fix` and on the game's own server.

**To remove it,** close the game and delete these two files from `scripts/Multiplayer`:

- `OpenBCTorpedoFix.py`
- `OpenBCTorpedoFix.pyc`

## Without the file

**Shots and the crash**, on a server with `--torpedo-fix` or `--clock-fix`:

- After your game has had 2,000 shots (torpedoes and pulse shots, your own included), you still hear the other ships'
  shots that are aimed at you or fired from within 60 units (about 10 km) of you. The rest make no sound, and a line on your screen says so, once. You still see
  them, and they hit as before.
- From the start, a salvo of another ship's pulse bolts sounds like one bolt, quieter.
  [More about the sounds](unusual-behaviour.md#putting-the-crash-off-instead).
- At 2,000 and again at 2,600 shots, a line with `WARNING:` appears on your screen, three times over: your game
  may close soon. The game shows it as coming from `Unknown`. Restart the game then, unless you just did. The server
  starts its count again for a game it can tell was restarted, but it can't always tell.

![A game in a fight, with a line across the screen that starts Unknown: WARNING: your game may close soon](images/long-battles-file-warning.png)

The host can set another number than 2,000, or turn the quietening off.

**The clock**, on a server whose maps change between rounds: you have no countdown. The chat tells you how many minutes
are left when you join, and again at 10, 5 and 1 minutes in rounds longer than that. The server ends the round when the
time is up, for everybody alike. Where the map never changes, your countdown is as usual.

## Read the file yourself

It's a short Python script, and all of it is in the server's source:
[`client_fix.c`](../../src/shared/protocol/client_fix.c). On your PC, open `OpenBCTorpedoFix.py` in any text editor. The
name says torpedo fix also when the file has the clock part.

## Related

- [Is this expected in multiplayer?](unusual-behaviour.md)
- [Known limitations and faults of the original game](original-game-faults.md)

*Applies to servers run with `--torpedo-fix`, `--clock-fix` or `--all-systems`, which are off by default. There are no releases yet.*
