# What works on this build

You can host and play with the stock game. The server is still being compared with the original, so "works" below means
what was seen in the situations tried, not every situation.

This page was written for `main` at `b1a00877`. Each linked check names the builds its results came from, which can be
older. A check's page also says whether its result still holds.

## Seen with the stock game

| What | Check |
|---|---|
| A local network search and joining by address | [HOST-03](../validation/pages/checks/HOST-03.md) |
| A clean game passes the file check | [JOIN-05](../validation/pages/checks/JOIN-05.md) |
| A missing or wrong password is refused | [HOST-11](../validation/pages/checks/HOST-11.md) |
| A ship with changed figures is put out | [JOIN-14](../validation/pages/checks/JOIN-14.md) |
| A round that ends on the clock and restarts | [END-16](../validation/pages/checks/END-16.md) |
| A destroyed starbase ends the round; time running out there is untried | [MODE-07](../validation/pages/checks/MODE-07.md) |

## Different on purpose

| What OpenBC does | Check |
|---|---|
| Refuses a game with a missing hardpoint file | [JOIN-06](../validation/pages/checks/JOIN-06.md) |
| Refuses a changed multiplayer script instead of sending its own copy | [JOIN-20](../validation/pages/checks/JOIN-20.md) |
| Gives a returning player the old score | [JOIN-22](../validation/pages/checks/JOIN-22.md) |
| Lets newcomers into the next round after one has ended | [END-17](../validation/pages/checks/END-17.md) |

More, in players' words, is in [Differences from the original server](../play/differences-from-the-original.md).

## Known gaps

| What | Check |
|---|---|
| After a ram, the first kill comes late more often than on the original | [DAMAGE-01](../validation/pages/checks/DAMAGE-01.md) |
| The starbase's explosion doesn't damage ships nearby | [DAMAGE-06](../validation/pages/checks/DAMAGE-06.md) |
| Damage to a dying ship and its wreck differed, and needs trying again | [END-03](../validation/pages/checks/END-03.md) |

## Not tried yet

| What | Check |
|---|---|
| The stock game reading the internet server list | [HOST-03](../validation/pages/checks/HOST-03.md) |
| A whole starbase match without the lab steering it | [MODE-05](../validation/pages/checks/MODE-05.md) |
| Choosing sides in Faction Deathmatch | [MODE-04](../validation/pages/checks/MODE-04.md) |
| Team Deathmatch with three players, changing sides, a winner | [MODE-03](../validation/pages/checks/MODE-03.md) |
| Held beams and torpedoes across a restart | [END-11](../validation/pages/checks/END-11.md) |
| Another game version | [JOIN-19](../validation/pages/checks/JOIN-19.md) |

Nobody has run the server on macOS by hand, though it's built and tested there.

## Not supported

- **Mods.** `main` has no supported mod setup. See [what happens with a modded game](../play/compatibility.md#mods).
- **A game client of our own.** Players use Bridge Commander.

## Related

- [Where stock parity stands](../validation/STATUS.md): every check
- [What "proven" means](../testing/what-proven-means.md)
