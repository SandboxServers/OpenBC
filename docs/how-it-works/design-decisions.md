# Why openbc-server works the way it does

openbc-server aims to be indistinguishable from the original server to a stock game, while running unattended and
shipping no game files. Where those aims pull apart, the choice is written down.

## The wire protocol is the contract

Players use an unchanged game, so the server speaks what that game expects. This includes odd behaviour: where the
original does something surprising that players can notice, the server does it too unless there's a reason not to.

## The server referees on its own copy

The server has no game engine to lean on, so it keeps its own model of ships, weapons and damage. Your game still
flies your ship, as with the original, so controls feel the same. See [Who decides what](who-decides-what.md).

## No game files

The server needs no installed game. Figures live in data files and file checks use fingerprints. The price: where the
original sends a player its own copy of a changed script, openbc-server can only refuse.

## One small C program

The server is written in C, builds with Make, and aims at Windows, Linux and macOS. One loop runs the game on a fixed
33 millisecond grid, because some system clocks tick too coarsely to time each step from the last one. Logs and
recordings are written by separate threads, so a slow disk doesn't stall a game.

## Made to run unattended

Nobody sits at a dedicated server, so it does some things the original doesn't:

| Behaviour | Why |
|---|---|
| The next round starts by itself; `--restart-after 0` turns this off. | Stock games have no button for it. |
| Players who arrive after a round wait for the next one. | A full restart shouldn't be needed to fill seats. |
| A ban also applies to the address the packets come from. | A game can state any address. |
| A wreck can be removed early when it would spoil the next ship; `--keep-wrecks` turns this off. | A defect of the original can hide or throw the new ship. |
| A returning player keeps their score. | The original's scripts say this was intended. |

The full lists are in [differences we keep on purpose](../validation/deliberate-differences.md) and
[defects of the original](../validation/original-defects.md).

## Evidence before claims

Passing our own tests shows that the server does what we meant, not what the original does. A behaviour counts as
matching only when the evidence says so. See [Validation](../validation/README.md).

## Next steps

- [How openbc-server is put together](architecture.md)

*Applies to the main branch. There are no releases yet.*
