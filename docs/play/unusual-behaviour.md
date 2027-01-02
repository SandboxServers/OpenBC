# Is this expected in multiplayer?

Some odd things are on purpose, some the original game does too, and some are our gaps: find yours below.

## On purpose in OpenBC

| What you see | Why |
|---|---|
| Your old score is back after you rejoin. | OpenBC keeps it for the round. |
| You join between rounds and wait, then fly. | The original would keep you out until its host restarted. |
| You're refused for a missing or changed game file that the original would accept or offer to replace. | The server has no game files to send, and won't guess. |

More in [Differences from the original server](differences-from-the-original.md).

## Fixed in newer builds

| What you see | What's known |
|---|---|
| Your game, in a window, stops for good while you join. | Older builds of OpenBC passed you another player's new ship before your game was ready for it. Newer builds wait until you're in. By its source, the original sends such a ship at once too. A full-screen game carries on. Ask the host to update the server. |

## The original does this too

Recorded on the original server. OpenBC can't mend what happens inside your own game; what it does about each fault is in
[Known limitations and faults of the original game](original-game-faults.md).

| What you see | What's known | Record |
|---|---|---|
| A ship is invisible to others after somebody left and you took their seat. | A game still holding the old wreck never makes the new ship. A new round clears it. OpenBC rests the seat for 20 seconds while another is free, and removes the old wreck before the newcomer gets a ship. | [original defects](../validation/original-defects.md), [SPAWN-08](../validation/pages/checks/SPAWN-08.md) |
| A new ship flies off at great speed. | It appeared on a leftover wreck. OpenBC clears the wreck first. | [SPAWN-09](../validation/pages/checks/SPAWN-09.md) |
| Another player's ship explodes beside you and you take no damage. | Player ships' explosions hurt nobody. | [DAMAGE-06](../validation/pages/checks/DAMAGE-06.md) |
| A system you switched doesn't take effect: your tractor beam shows but tows nothing, or your shields are still up for the server. | A new ship's game can keep the first switch of a system to itself, until the host switches that system. It happens more on some PCs. A host can mend it with `--mend-first-switch`; players need no file. With it on, a system you switch off within a moment of your new ship appearing can come back on once: switch it again. | [original defects](../validation/original-defects.md) |
| After a long, busy battle your game closes without a word. | A fault in the original game: torpedoes and pulse shots use up a count it never refills. The host can turn on a workaround that puts it off. | [Details below](#the-game-that-closes-in-a-long-battle), [original defects](../validation/original-defects.md) |
| On a server that changes maps, you have no countdown; the chat tells you the time left. | A fault of the game: each change of map would add another countdown. The host can offer a file that mends it, and then you're shown the countdown. | [The file a server may offer you](long-battles-file.md#the-round-clock-part) |
| BC Remastered, AI Deathmatch: your game, in a window, stands still when a round ends, with an error console open. | The mod's own menu script fails at a round's end in every player's game. A full-screen game goes on; play in full screen. Typing `resume` in the console and pressing Enter helps only sometimes; if not, close the game and join again. OpenBC doesn't change the mod's script. | [What we saw](../modding/remastered.md#ai-deathmatch) |
| Your game, in a window, freezes as you leave a game with a time limit. | A fault of the original game. In our tests of ordinary leaving without the cure, it happened 6 times in 108 on the one test machine where it showed, and not once in 46 on two others. The [players' file](long-battles-file.md#leaving-a-game-in-a-window) cures it, on a server that offers one. Without that, playing full screen, or leaving from the results after the round ends, should avoid it (by reading, not tried). | [original defects](../validation/original-defects.md), [the runs](../validation/leaving-freeze.md) |
| While you keep your own ship, your game stops for a moment each time a new ship appears, longer every time, until it no longer comes back. | A fault in the original game's combat music, not in your PC or connection, on the original's server and on ours. OpenBC prevents it unless the host turned that off (`--no-fresh-music`). On the original server, a new ship of your own starts the count again. | [Details below](#the-game-that-stands-still), [original defects](../validation/original-defects.md) |

### The game that stands still

- **Read** in the scripts and the rebuilt engine: the range check behind the combat music adds its event handlers
  again each time its group changes and never removes them. The engine takes the duplicates, so the work doubles with
  each new ship.
- **Measured** with two players of the original game in one long game: the first stop of 0.2 seconds came around the
  8th to 10th new ship of others, and the game never came back after about the 14th or 15th. An
  [older record](../validation/original-defects.md) puts the long stop after 15 to 21.
- **Seen** in play records: a new ship of your own clears it.

**OpenBC now prevents it.** After each new ship it tells your game of, the server sends one small message that makes the
music start its count again. You install nothing. In three flights with it (32 to 39 new ships) no stop was longer than
0.26 seconds; all three flights without it froze. It has been shown in the game modes Mission1 to Mission3; Mission5 is
not proven, and somebody joining halfway through hasn't been tried. The host can turn it off.

### The game that closes in a long battle

In a long, busy battle your game can close without a word. This is a fault in the original game, not in your PC or
connection.

- **Measured** with stock games on OpenBC: eight games died after 3,800 to 5,100 torpedoes and pulse shots had flown
  past, their own and others'. Phasers don't count. Each shot uses up a little of a count the game never refills.
- **Seen** once on the original server, after about 67 minutes of a battle with five computer captains.
- A player without a ship loses none. Restarting your game starts the count again, so restart it between long matches.
- The message that stops the freeze above doesn't prevent this.

### The file the server may offer you

A host who turns on `--torpedo-fix` or `--clock-fix` has the server offer your game one small file against this crash. What the box
means, what the file does and how to remove it: [the file a server may offer you](long-battles-file.md).

### Putting the crash off instead

The host can give the server `--named-shots-after <n>`. It puts the crash off and doesn't cure it. It's off unless the
host gives it, or turns on `--torpedo-fix` (then for players without the file only, from 2,000). Flight and damage are the same. What you hear of the **other ships'** torpedoes and pulse shots changes:

| When | What you hear of them |
|---|---|
| From the start | A torpedo fired on its own makes no launch sound, as in the original. A salvo of pulse bolts is heard as one bolt, quieter. |
| After your game has had `<n>` shots that used up its count, your own included | Only shots aimed at you, or fired from within 60 units (about 10 km). You hear these to the end. Your screen says so once: `Long battle: distant shots are now silent to keep your game from closing.` |

- Your own shots and the ones you still hear go on using up the count, so a long enough battle still ends in the crash.
- Restarting your game starts its count again, and you hear everything again. Leaving to the menu doesn't.
- The server knows a game that's still running from the number it sends when it joins, which follows from how long it
  has run. So it can tell a restarted game from one that only left, and two players at one address apart.
- A host with several servers on one machine can let them share the count (`--shot-record`), so that it goes with you
  from one to the next. Addresses are kept only as a keyed hash, and dropped after 8 hours.
- What your game heard anywhere else isn't known. If it has been running a while, restart it before a long session.

**Measured** in test games with computer captains and two players, in a Bird of Prey and a Sovereign, who fired all the
time:

| Battle | Without the option | With it |
|---|---|---|
| 14 captains, three games each | Every player's game closed after 28 to 35 minutes. | The Bird of Prey lasted 74 to 78 minutes. The Sovereign was still flying at 101. |
| 32 captains | 14 minutes. | 65 minutes. |

Those games also silenced every shot of the other ships after 3,500, which the server no longer does. By estimate, a
Bird of Prey now lasts 2 to 5 minutes less than in the table.

[The record](../validation/original-defects.md) has the measurements of the crash itself.

## Our gaps

| What you see | Record |
|---|---|
| After a ram, a kill comes later than on the original. | [DAMAGE-01](../validation/pages/checks/DAMAGE-01.md) |
| The starbase blows up and ships beside it aren't hurt. | [DAMAGE-06](../validation/pages/checks/DAMAGE-06.md) |

## Something else

Much hasn't been compared, so an odd thing that isn't listed isn't expected either way.
[Report it](../host/report-a-bug.md) with the time, the game mode, the ship classes and what each player saw.

## Related

- [Compatibility](compatibility.md)
- [My friend can't see my ship](friend-cant-see-my-ship.md)

*Applies to the main branch. There are no releases yet.*
