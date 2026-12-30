# OpenBC dedicated multiplayer: technical reference

These papers say how openbc-server settles a multiplayer game, one question at a time, and how sure each answer is.

For a player or host: if you only want to play or run a server, start with [play](../play/README.md) or
[host a server](../host/README.md). The papers are for people who change or check the server.

Read at commit `b1a00877`.
Numbers and order checked against ed287389.

## Scope and assumptions

- Bridge Commander 1.1 multiplayer, played by unchanged games against openbc-server.
- The server has ship data, unless a paper says otherwise.
- The original server is the yardstick. Its inside is described only where a record says how it was found out.
- Mods are experimental and are not covered here.

## Method

Each paper separates what the code does, what our tests expect, what was seen on the original, what a comparison
confirmed, inference and unknown. The source ranking and the rules for absence and disagreement are in
[what can legitimately be inferred](evidence.md). Code is named by file and symbol, not by line.

## Reading route

Each paper leans on those above it.

| Order | Paper | Question |
|---|---|---|
| 1 | [What can legitimately be inferred](evidence.md) | How sure can a statement be? |
| 2 | [Where each decision is made](authority.md) | Who decides? |
| 3 | [From connection to ship object](identity.md) | Which number means which player or ship? |
| 4 | [Simulation time and ordering](tick-order.md) | What happens first? |
| 5 | [Joining an active battle](join.md) | How does a newcomer catch up? |
| 6 | [How much damage reaches the hull](shield-settlement.md) | How is one hit split? |
| 7 | [Runtime papers](runtime/README.md) | How does the running program behave? |

## Following one thing from end to end

- A join, from the first packet to what others see: [joining an active battle](join.md).
- A hit, from the firing message to what others see: [shield settlement](shield-settlement.md).

## Further volumes

Each has its own reading path.

| Volume | About |
|---|---|
| [Session](session/README.md) | Finding a server, getting in and getting out |
| [Flight](flight/README.md) | Where ships are and who is told |
| [Combat](combat/README.md) | From a command to damage and a wreck |
| [Engineering](engineering/README.md) | Power, systems, repair and cloak |
| [Matches](matches/README.md) | Rounds, scores and endings |
| [Studies](studies/README.md) | Conclusions that turned out incomplete or wrong |

Mods have no paper here.
