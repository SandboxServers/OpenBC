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
| Your game stands still, for seconds and then for about a minute, or crashes. | Comes after many new ships have appeared while you flew the same one: others dying and coming back. Seen in the starbase mode and in a busy free-for-all, on the original's server and on ours. Getting a new ship of your own clears it. No server setting is known to stop it. The cause is partly inferred. | [original defects](../validation/original-defects.md) |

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
