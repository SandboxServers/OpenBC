# Prove a modded battle

A modded game is proven only for what two players have seen, on the version you tried. A working join is not enough.

## Before you start

- Note the server's commit, the mod and its version, and how you made the data and file list.
- Keep modded results apart from stock ones. A modded run says nothing about the stock game, and the lab's tools mark it
  ([`mods.py`](../../tools/mods.py)).

## The check

| Step | Pass when |
|---|---|
| Two observers | each player sees the other's ship appear, move and take damage |
| Class identity | the server's log names the class each player picked, and both screens agree |
| A weapon of each kind | shields and hull fall alike on both screens |
| Scoring | after one kill, both players and the server show the same points, kills and deaths |
| Second ship | the destroyed player picks again and both see it |
| Round two | end the round, wait for the next one, and repeat the class and scoring steps |
| Late join | a third game joining mid-fight sees both ships |
| Back to stock | the same server without `--data` and `--manifest` takes an unchanged game |

## To compare with the original

Run the same steps on the original dedicated server with the same mod. Do one event at a time and repeat it several
times, in turns, because one close pair proves little ([why](../papers/studies/scoring-variance.md)).

## Write down

What passed, what failed, what you did not try, and how many runs stand behind each line.

*Applies to any build; say which one you used.*
