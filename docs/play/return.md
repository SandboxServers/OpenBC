# Leave, reconnect or change ships

Your score survives leaving and coming back only within the same round and under exactly the same player name.

## What happens when you leave

- If you have a ship, leaving counts as losing it. Players who damaged it get points, and you get a death.
- Torpedoes you had already fired can still hit
  ([SPAWN-07](../validation/pages/checks/SPAWN-07.md)). A kill by one of them still counts for you
  ([JOIN-21](../validation/pages/checks/JOIN-21.md)).
- The other players drop you from their lists.

## Come back

Join again the usual way. A connection from the same address within 2 seconds of leaving is ignored, so wait a moment.

| What | Kept? |
|---|---|
| Points, kills and deaths | Yes, if the round hasn't restarted and you use the same name. Capital letters count. |
| Your team | The server restores it. Choosing another at the menu hasn't been tried after a return. |
| Your old ship | No. You choose a new one. |
| Anything after a new round started | No. Every score starts at zero. |

The original server gives a returning player a score of zero. OpenBC keeps it on purpose
([JOIN-22](../validation/pages/checks/JOIN-22.md)).

If another player in the game has your name, the server adds a number to yours, and your old score isn't found. The one
exception is your own old seat, below.

## Change ships or sides

You choose a ship again after you lose the one you have. The game's self-destruct is one way to lose it, and it counts
as a death.

In a team game you can choose another side at the next team menu. The damage you did before then counts for your new
side ([MODE-02](../validation/pages/checks/MODE-02.md)). Changing sides with more players hasn't been compared.

## Lost connection

If the server hears nothing from your game for 45 seconds, it removes you. Join again; the rules above apply.

You can also come back before that. What you get depends on when and from where:

| You come back | What happens |
|---|---|
| From the same address, 15 seconds or more after your game went silent | Your old seat is freed. You keep your name and score. |
| From the same address, sooner | Your old seat still stands, so you get your name with a number and no score yet. When the old seat is removed, its points, kills and deaths are added to yours. You keep the number. |
| From another address | You get your name with a number. The old score isn't added. Once the old seat is gone, whoever joins under your old name gets it. |

On a full server you're let back only in the first case. In the others you're told it's full until the old seat is gone.

## Related

- [Why was I refused?](why-was-i-refused.md)
- [Game modes and scoring](../reference/game-modes-and-scoring.md)

*Applies to the main branch. There are no releases yet.*
