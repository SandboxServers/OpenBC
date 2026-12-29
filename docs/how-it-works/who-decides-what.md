# Who decides what in a game

Each player's game flies its own ship and decides when it fires. The server decides what that does: what gets hit,
what breaks, who dies and who scores. This is what protects a game from some kinds of cheating, and not from others.

![The player's game decides what its ship does; the server decides what comes of it.](images/who-decides.drawio.svg)

## The split

| Topic | The player's game | The server |
|---|---|---|
| Movement | Says where its ship is, how it's turned and how fast it goes. | Flies its own copy after those reports, within the ship's engine limits, and uses that copy for hits. |
| Phasers | Says when it starts and stops firing, at what, and at which level. | Works out which banks can fire, what the beams meet and how much damage they do. |
| Torpedoes and pulse weapons | Says when a shot leaves. | Passes the shot on, then flies its own copy and decides what it hits. |
| Collisions | Reports when its own ship touches something. | Checks that the two ships are close enough, then works out the damage. |
| Planets, suns, nebulae | Shows them. | Decides what they do to a ship. |
| Shields, batteries, repairs | Sets power sliders and the repair order. | Keeps the figures and tells everyone. |
| Cloak | Says when it's on or off. | Follows, and handles the shields. |
| Death, score, rounds | Shows them. | Decides them. |

In the starbase mission, the server also flies the starbase and fires its phasers.

## What the server refuses

The server drops messages that a stock game wouldn't send, among them:

- shots, ships or commands in another player's name
- a ship the server's data doesn't have, or one that players may not fly
- a torpedo type the ship doesn't carry
- settings and other messages that only the host may send
- collision reports between ships that are far apart

It also limits how fast torpedoes and pulse shots can do damage.

## What the server takes on trust

- **Position.** A changed game can report a place its ship couldn't have reached, and the server's copy follows.
- **Collisions.** A game that never reports one takes no collision damage.
- **Torpedo supply.** The server doesn't count torpedoes left or wait for each tube to reload. It only limits the rate.
- **File checks.** A game reports its own fingerprints.
- **Its own death.** A game can report its own ship as lost and name who did it, and the server scores it.

The server is a referee for stock games, not an anti-cheat system. Play with a password if you don't trust the public.

## Without ship data

The server can only referee when it has [ship data](file-checks-and-data.md). Without it, it passes messages between
players and leaves damage to their games. The startup text says which you have.

## How this compares with the original

The original server leaves the same kind of choices to the player's game. Whether the server's results match is
measured check by check. See the [checklist](../validation/CHECKLIST.md) and the
[differences we keep on purpose](../validation/deliberate-differences.md).

## Next steps

- [How ships fly, shoot and take damage](flight-weapons-and-damage.md)
- [How power and repair work](power-and-repair.md)

*Applies to the main branch. There are no releases yet.*
