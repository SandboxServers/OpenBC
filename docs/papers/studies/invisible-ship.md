# A local ship that nobody else saw

Your own screen showing your ship does not prove that anyone else has it.

**Scope:** joining and choosing a ship, main branch at `b1a00877`, and the original dedicated server where named. Numbers and order checked against ed287389.

## The counterexamples

Two different causes give the same symptom.

| Case | What happens | On which server |
|---|---|---|
| The server refuses the ship, for example one with a system its ship data lacks, or a number it reads as another ship | you fly on your own screen; the others have no ship | ours |
| You take the seat of a player whose wreck is still on somebody's screen, and get the same object number | that screen never lists your ship, even after the wreck is gone | original, and ours with an overlap |

The first is listed in [compatibility](../../play/compatibility.md). It was also seen when a player of an experimental
mod build picked a ship whose number the stock data gives to another ship. That trial's record is in the lab, not in
the repository.

The second is measured: [SPAWN-08](../../validation/pages/checks/SPAWN-08.md) and
[world consistency](../../validation/world-consistency.md). On the original it happened in all 5 runs where wreck and
newcomer overlapped, and in none of 4 where the wreck was gone first.

## What the unseen ship could do

On the original the host never takes that ship, and it could not hurt anyone in 7 runs. On ours the server kept it, and
it could hurt in all 6 runs where it was not listed. Whether it could kill and score was not tried.

## What changed

Ours now rests a seat for 20 seconds after a player who had flown leaves it, gives a newcomer another seat when one is
free, and removes the leftover wreck before announcing the new ship (unless `--keep-wrecks`). This is a decided
difference. With no other seat free, the wreck removal is what keeps the newcomer visible.

## The lesson for acceptance

Three observations are needed, and none stands for another:

1. You can pick a ship.
2. The server's log names the class it accepted.
3. Another player's screen shows that ship move.

The [Windows quickstart](../../host/quickstart-windows.md) ends this way.

## Limits and next experiment

Not tried: a third watcher, joining while a ship enters or dies, and whether an unlisted ship can score. Next: the
takeover scene with a third client on both servers.

## Maintenance

Reopen on changes to seat assignment, wreck removal or ship creation. Affects
[a friend can't see my ship](../../play/friend-cant-see-my-ship.md).
