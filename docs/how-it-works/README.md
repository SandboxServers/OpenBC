# Understand the game from both seats

What you see on your screen and what your friend sees come from the same game, told twice. These pages explain how.
Start with the short explanation. Where there's a technical paper, it gives the rules, numbers, evidence and open
questions.

| Question | Short explanation | Technical paper |
|---|---|---|
| Who has the last word on what happens? | [Who decides what in a game](who-decides-what.md) | [Where each decision is made](../papers/authority.md) |
| How does a player get in, and get a ship? | [What happens when a player joins](a-player-joins.md) | [Joining an active battle](../papers/join.md), [From connection to ship object](../papers/identity.md) |
| What does the server do, and in what order? | [How openbc-server is put together](architecture.md) | [Simulation time and ordering](../papers/tick-order.md) |
| How does a shot become damage? | [Follow one torpedo](a-shot.md), [How ships fly, shoot and take damage](flight-weapons-and-damage.md) | [How much damage reaches the hull](../papers/shield-settlement.md), [Combat](../papers/combat/README.md), [Flight](../papers/flight/README.md) |
| What feeds the weapons, and what gets repaired? | [How power and repair work](power-and-repair.md) | [Power](../papers/engineering/power.md), [Repair](../papers/engineering/repair.md) |
| How does a round start, end and start again? | [A round from creation to restart](a-round.md) | [Matches](../papers/matches/README.md) |
| What is a bot captain? | [What a captain is](bots.md) | [Captains](../papers/matches/captains.md) |
| How does the server check game files? | [How the server checks files and knows the ships](file-checks-and-data.md) | [Files](../papers/session/files.md) |
| Why is it built this way? | [Why openbc-server works the way it does](design-decisions.md) | |
| Where did the project come from? | [Where OpenBC came from](history.md) | |

## Related

- [Technical reference](../papers/README.md): every paper, in reading order
- [Protocol reference](../protocol/protocol-reference.md): the messages on the wire
- [Game systems](../game-systems/README.md): specifications, system by system
- [Each check and its proof](../validation/pages/README.md)

*Applies to the main branch. There are no releases yet.*
