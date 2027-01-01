# Known limitations and faults of the original game

Bridge Commander has faults of its own that a multiplayer game can run into. OpenBC is a server: it can sometimes keep
your game out of trouble, but it can't mend the game on your PC.

Everything here comes from two records, which say how each thing is known:
[defects of the original](../validation/original-defects.md) and
[deliberate differences](../validation/deliberate-differences.md) (the `DIFF` numbers). For what to do when something
looks odd, see [Is this expected in multiplayer?](unusual-behaviour.md).

## In your own game

These happen inside the game you play, also with the original's server unless the table says otherwise.

| The fault | What OpenBC does | What it can't do |
|---|---|---|
| **Your game closes without a word** after a few thousand torpedoes and pulse shots have flown. | If the host turns on `--torpedo-fix`, your game asks you on joining whether to receive a file: [what it is](long-battles-file.md). `--named-shots-after` [puts the crash off at the cost of some sounds](unusual-behaviour.md#the-game-that-closes-in-a-long-battle). | Cure it without your OK. The file isn't yet proven with stock games. |
| **Your round clock races** after changes of map, and old clocks stay on the screen. | Where maps change, sends the time only to a game with the [file's clock part](long-battles-file.md#the-round-clock-part), and tells everyone else the time left in chat. | Mend it without your OK. |
| **Your game stands still** longer at each new ship, when you keep your own ship while others come and go (the combat music). | Prevents it by default (DIFF-17): [how](unusual-behaviour.md#the-game-that-stands-still). | It isn't proven in Mission5, and the host can turn it off. |
| **Your game, in a window, stops for good while you join**, because another player's ship arrives, or somebody leaves, before the game is ready for it (both seen in stopped games). In a full screen it goes on. | Sends you other players' ships, and word of who left, once you're in (DIFF-19, DIFF-24). | Help with an older OpenBC server: ask the host to update. |
| **Your game, in a window, can freeze as you leave** a game with a time limit, now and then: the countdown ticks once more after its clock is gone, and the script error opens the game's console, which waits. Made to happen on purpose, it did on the original's server too. | Every [players' file](long-battles-file.md#leaving-a-game-in-a-window) has a cure, whichever of the file's options the host runs. If you already had an older copy, take the new one and restart your game once. Once your game has the cure, it also holds on other servers. | Offer it where the host runs none of those options, or mend it without your OK. Without the cure, playing full screen, or leaving from the results after the round ends, should avoid it (by reading, not tried). |
| **A system you switch may not take effect**: your tractor beam shows but tows nothing, or your shields are still up for the others. It happens more on some PCs. | Passes on what your game sends. If the host turns on `--mend-first-switch`, tells your game once, on your new ship, how its systems are switched, so your switches reach everyone. You need no file. | Mend it unless the host turned that on: it stays so until the host switches that system. With the option on, a system you switch off within a moment of your new ship appearing can come back on once: switch it again. It isn't tried with mods. |
| **Your new ship, or another's, flies off at great speed** because it appeared on a wreck that hadn't been removed yet. | Removes the old wreck from the other players' screens first (DIFF-13), unless the host turns that off. | |
| **Others can't see your ship** after you took the seat of somebody who had just left. A new round clears it. | Passes over that seat for 20 seconds while another is free, and removes the old wreck before the new player gets a ship. | Help if the host runs with `--keep-wrecks` and no other seat is free. |
| **Your game dies on certain messages** about a ship's repair list or systems. | Doesn't pass those on, and names only systems your game has. | |
| **Your game can crash** when it hears of a new player before it has that player's introduction (found by reading, never seen). | Holds the notice until your game has the introduction. | A notice already on its way when that player left stays on its way. |

## In the original's server

These are faults of the game's own server that OpenBC doesn't copy.

| On the original | On OpenBC |
|---|---|
| A dedicated server takes no new player after a round's restart. | Players who waited come in with the next round (DIFF-04). |
| Coming back within about 15 seconds of leaving mostly fails, often with a crash of your game. | You're taken at once, except within 2 seconds of leaving (DIFF-10). |
| Several players joining in the same instant can leave the server standing still or crashed. | Each gets a seat. |
| A player who joins while another is warping sees that ship out of place, and leaving warp can throw a ship far off. | Passes on where the player's own game says the ship is. |
| Team chat can reach the wrong team from a player without a ship. | It goes to the sender's team. |
| After a restart the game mode's script can fail at every hit on a ship that lasted over from the round before. | Starts the new round with an empty list. |

## What isn't known

This page lists what has been found, and it isn't every defect of the game. The
[record](../validation/original-defects.md) has more, including some that no player would notice and some with an
unknown cause.

## Related

- [Differences from the original server](differences-from-the-original.md)
- [Compatibility](compatibility.md)

*Applies to the main branch. There are no releases yet.*
