# Differences from the original server

OpenBC is meant to play like the game's own server; where you notice something else, it's either on purpose or a gap
we haven't closed.

The last column links the check that records it. `DIFF` numbers are rows in
[deliberate differences](../validation/deliberate-differences.md), which also says who decided. This page was read
against main at `b1a00877` (the two rows on the combat music and on addresses at `b05ba09f`); each check page names the builds its runs used.

## On purpose

| What you notice | Original server | OpenBC | Why | Record |
|---|---|---|---|---|
| You leave and come back in the same round | Your score starts at zero. | Your score is kept under your player name. It counts toward the round's limit, so the round can end sooner. | The original's scripts show the score was meant to be kept. | DIFF-01, [JOIN-22](../validation/pages/checks/JOIN-22.md) |
| You join after a round has ended | New players stay out until the host starts the server again. | You wait while the results are shown and join the next round. | A server shouldn't need a restart to fill its seats. | DIFF-04, [END-17](../validation/pages/checks/END-17.md), [JOIN-09](../validation/pages/checks/JOIN-09.md) |
| A ship hardpoint file is missing from your game | Lets you in. | Refuses you. | Otherwise a changed file could slip past the check. | DIFF-02, [JOIN-06](../validation/pages/checks/JOIN-06.md) |
| You changed a multiplayer script | Offers you its own copy. | Refuses you and names the file. | OpenBC ships no game files to send. | DIFF-03, [JOIN-20](../validation/pages/checks/JOIN-20.md) |
| The host banned an address | Checks the address your game reports. | Also checks the address your game connects from. | A game can report any address. | DIFF-05, [JOIN-13](../validation/pages/checks/JOIN-13.md) |
| A new ship appears where an old wreck was | The wreck can still be on your screen and throw the new ship off course. | The wreck is cleared first. The host can turn this off. | It hides a fault of the original. | DIFF-13, [SPAWN-09](../validation/pages/checks/SPAWN-09.md) |
| A long fight with many new ships | Your game stops longer at each new ship, and in the end freezes. | The server keeps the game's combat music from piling up. The host can turn this off. | It hides a fault of the original's game. | DIFF-17, [details](unusual-behaviour.md#the-game-that-stands-still) |
| The address other players are known by | Passes on the address your game reports. | Tells each player under a made-up address. | Players don't learn each other's addresses. | DIFF-18 |
| Another player sends settings for the whole game | The host seems to act on them (read in the source, not tried). | Dropped. | Any player could change the game for all. | DIFF-15 |

## Different, with no decision recorded

| What you notice | Original server | OpenBC | Record |
|---|---|---|---|
| You rejoin within seconds | You can be kept waiting about 15 seconds, or the return fails and your game crashes. | You're let in, except within 2 seconds of leaving. | DIFF-10, [JOIN-12](../validation/pages/checks/JOIN-12.md) |
| Everyone leaves after a round | The server stays locked until it's restarted. | The server stays open. | DIFF-09, [END-09](../validation/pages/checks/END-09.md) |
| The clock of the first round | Runs from the server's start. | Starts when players arrive. | [END-15](../validation/pages/checks/END-15.md), recorded as wanted |
| Torpedoes fired faster than the server counts | No limit is known. | Damage is counted for one torpedo per 0.3 seconds on average, in bursts of up to 8, or as a mod's tubes load. Every shot is still shown. | DIFF-11 |
| Collisions between ships far apart | Not checked, as far as recorded. | Ignored. | DIFF-12 |

## Gaps we haven't closed

These aren't on purpose.

| What you notice | Record |
|---|---|
| After a ram, one hit goes a little deeper into a ship on OpenBC, and the first kill then comes late more often. | [DAMAGE-01](../validation/pages/checks/DAMAGE-01.md) |
| The starbase's explosion damages ships nearby on the original. It doesn't on OpenBC. | [DAMAGE-06](../validation/pages/checks/DAMAGE-06.md) |
| Ramming can leave one small system badly hurt on OpenBC that keeps some health on the original. The cause isn't found. | [DAMAGE-08](../validation/pages/checks/DAMAGE-08.md) |
| In an older build, shots into a dying ship damaged less on OpenBC. It has to be tried again. | [END-03](../validation/pages/checks/END-03.md) |
| A shot that only just misses a hull on the original may hit it on ours. So aiming at the warp core of a Bird-of-Prey from some angles hurts other systems; the hull damage is about the same. | [SENSE-05](../validation/pages/checks/SENSE-05.md) |

## The host's controls

The server has no menus. The host runs it with options, files and typed commands.

## Not measured

Much of the game is still being compared. A behavior that isn't listed here isn't proven to be the same.
[Where stock parity stands](../validation/STATUS.md) has each check.

## Related

- [Is this expected in multiplayer?](unusual-behaviour.md)
- [Known limitations and faults of the original game](original-game-faults.md)

*Applies to the main branch. There are no releases yet.*
