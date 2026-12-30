# Is this expected in multiplayer?

Some odd things are on purpose, some the original game does too, and some are our gaps: find yours below.

## On purpose in OpenBC

| What you see | Why |
|---|---|
| Your old score is back after you rejoin. | OpenBC keeps it for the round. |
| You join between rounds and wait, then fly. | The original would keep you out until its host restarted. |
| You're refused for a missing or changed game file that the original would accept or offer to replace. | The server has no game files to send, and won't guess. |

More in [Differences from the original server](differences-from-the-original.md).

## The original does this too

Recorded on the original server. OpenBC doesn't try to fix what happens inside your own game.

| What you see | What's known | Record |
|---|---|---|
| A ship is invisible to others after somebody left and you took their seat. | A game still holding the old wreck never makes the new ship. A new round clears it. OpenBC rests the seat for 20 seconds, unless no other seat is free. | [original defects](../validation/original-defects.md), [SPAWN-08](../validation/pages/checks/SPAWN-08.md) |
| A new ship flies off at great speed. | It appeared on a leftover wreck. OpenBC clears the wreck first. | [SPAWN-09](../validation/pages/checks/SPAWN-09.md) |
| Another player's ship explodes beside you and you take no damage. | Player ships' explosions hurt nobody. | [DAMAGE-06](../validation/pages/checks/DAMAGE-06.md) |
| A system you switched doesn't take effect: your tractor beam shows but tows nothing, or your shields are still up for the server. | A new ship's game can keep the first switch of a system to itself, until the host switches that system. It happens more on some PCs. | [original defects](../validation/original-defects.md) |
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

A different fault: a stock game can also die after it has seen about 90 to 110 ships made. The cause is being worked
out.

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
