# Differences from the original server

An OpenBC server is meant to play like the game's own server, and in a few places it does something else on purpose.
This page lists what you might notice as a player.

## Joining and leaving

| What you notice | Original server | OpenBC |
|---|---|---|
| You leave and come back | Your score starts at zero. | Your score is kept under your player name. It counts toward the round's limit, so the round can end sooner. |
| You rejoin right away | You wait, or the return can fail and crash your game. | You're let in at once. |
| You join after a round has ended | New players can't get in until the host starts the server again. | You wait while the results are shown and join the next round. |
| Everyone leaves after a round | The server locks up until it's restarted. | The server stays open. |

## Rounds

- A new round starts by itself. The host can change the delay or turn this off.
- The clock of the first round starts when the first player connects, not when the server starts.

## Game files and fair play

| Situation | Original server | OpenBC |
|---|---|---|
| A ship hardpoint file is missing from your game | Lets you in. | Refuses you, because this way a changed file could slip past the check. |
| You changed a multiplayer script | Offers you its own copy. | Refuses you and names the file. |
| The host banned an address | Checks the address your game reports. | Also checks the address your game connects from. |

The server also ignores some things that only a tampered game would send, such as another player changing the game's
settings, or collisions between ships that are far apart. It limits how fast torpedo hits can count.

## Other players' wrecks

When a player takes a new ship, the server first clears the old wreck from your screen. The original leaves it, which
can cause trouble. The host can keep the original behavior.

## The host's controls

The server has no menus. The host runs it with options, files and typed commands.

## Differences we haven't closed

These aren't on purpose:

- After a ram, one hit goes a little deeper into a ship on OpenBC than on the original, and the first kill then comes
  late more often.
- When the starbase explodes, the original server damages ships nearby. OpenBC doesn't.

Many parts of the game are still being compared. [Where stock parity stands](../validation/STATUS.md) has the
current state, and [deliberate differences](../validation/deliberate-differences.md) has the reasons behind the
choices above.

*Applies to the main branch. There are no releases yet.*
