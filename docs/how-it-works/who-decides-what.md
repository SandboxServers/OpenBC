# Who decides what in a game

Each player's game flies its own ship and decides when it fires. The server decides what that does: what gets hit,
what breaks, who dies and who scores. This protects a game from some kinds of cheating, and not from others.

## The split

On a narrow screen, scroll the table sideways.

| Action | Your game proposes | The server checks | The server keeps | What others see |
|---|---|---|---|---|
| Movement | Where the ship is, how it's turned and how fast | That the numbers are numbers and are about your ship | A copy that follows your reports within the ship's engine limits, used for hits | The server's copy |
| Phasers | Start and stop, target and level | That the weapon is yours, then charge, arc and range | What each beam hits and how much damage it does | Your firing at once, the damage in ship updates |
| Torpedoes and pulse shots | That a shot leaves | That the weapon is yours, the type is carried and the rate is possible | Its own shot, and what it hits | The shot at once, the damage in ship updates |
| Collisions | That your ship touched something | That you report your own ship and the two are close enough | The damage, and the push apart | Ship updates |
| Planets, suns, nebulae | Nothing | Where your ship's copy is | The damage, or the ship's loss | Ship updates and the score |
| Power and repairs | Slider settings and the repair order | That they're about your ship | Batteries, repair list and health | Ship updates and repair messages |
| Cloak | Cloak on or off | That the ship has a device, and its state | The cloak phase and the shield switch | Cloak and shield changes |
| Death, score, rounds | A self-destruct, or a reported death | That it is your own ship; see below for credit | The score and the round | Explosion, score and end messages |

A [computer captain](bots.md), including one the server runs itself, is on the player's side of this table: it
proposes, and the server decides. The one difference is that the server's own captains skip the file check.

In the starbase mission, the server also flies the starbase and fires its phasers. The same goes for ships that a map has of its own ([map files](../reference/ship-data.md#ships-of-a-map)).
[Where each decision is made](../papers/authority.md) names the responsible code for each.

## A reported death

Your game can tell the server that your ship was lost. If it names another player, the server checks whether that
player is active and has recorded shield or hull damage against you. If the check fails, your death can count without
that player receiving the kill. Damage points and the final kill are separate entries on the scoreboard.

A stock game never sends this message; the server accepts it as a fallback for a changed or unusual game. It can only
report your own ship ([the code](../../src/server/server_dispatch.c), `BC_OP_PYTHON_EVENT`, and the
[test](../../tests/test_late_join.c), `a_reported_death_gives_a_kill_only_for_a_hit_we_saw`). Other ways a ship is lost
work differently:

| Loss | Kill credit |
|---|---|
| Self-destruct | Nobody. Players who damaged the ship still get their points. |
| Player leaves with a ship | Nobody, the same way. |
| Torpedo of a player who has since left | The player who fired it. |
| Collision, planet or nebula | Nobody. |

## What the server refuses

The server drops messages that a stock game wouldn't send, among them:

- shots, ships or commands in another player's name
- a ship the server's data doesn't have, or one that players may not fly
- a torpedo type the ship doesn't carry
- settings and other messages that only the host may send
- collision reports between ships that are far apart

It also limits how fast torpedoes and pulse shots can do damage, and puts out a player who keeps flooding it with shots.

## What the server takes on trust

- **Position.** A changed game can report a place its ship couldn't have reached, and the server's copy follows.
- **Collisions.** A game that never reports one takes no collision damage.
- **Torpedo supply.** The server doesn't count torpedoes left or wait for each tube to reload. It only limits the rate.
- **File checks.** A game reports its own fingerprints.
- **Its own death.** A game can report its own ship as lost, and the server counts it.

The server is a referee for stock games, not an anti-cheat system. Play with a password if you don't trust the public.

## Without ship data

The server can only referee when it has [ship data](file-checks-and-data.md). Without it, it passes messages between
players and leaves damage to their games. The startup text says which you have.

## How this compares with the original

The original server leaves the same kind of choices to the player's game. Whether the server's results match is
measured check by check. See the [checklist](../validation/CHECKLIST.md) and the
[differences we keep on purpose](../validation/deliberate-differences.md).

## Next steps

- [Follow one torpedo](a-shot.md)
- [How power and repair work](power-and-repair.md)

*Applies to the main branch. There are no releases yet.*
