# END-12: A burning wreck keeps flying and turning alike on both screens.

[All checks](../README.md) > [Death, scoring and next round](../categories/death-scoring-and-next-round.md) > END-12

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Kill a ship at full speed and in a turn, watch it from both screens until it is gone

**It passes when:** It keeps speed and spin until the end, at the same place on every screen, and its place goes on being sent as on the original

## Proof

Three pairs (wreckmoves 1, read from the logs, not by the grader): full speed kept, turn 10.3 deg/s on the owner's screen and 8.4 on the other on both servers, the two screens about 4 units apart at the end on both, place sent about 4.8 times a second while it burns (one long run of ours 3.9). How long it burns is by chance on both (5 to 14 s).

**Note:** Found by the source audit of 2026-12-27

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | wreck-moves | wreckmoves 1 fdedcd95 | c4715e2 next2 db897f169853 | Inconclusive | A ship destroys itself at full speed in a turn: on both screens the wreck keeps speed (7.4 u/s) and turns at the same rate as on the original until it goes; updates about 4 to 5 a second on both |
| 2026-12-28 | wreck-moves | wreckmoves 1 fdedcd95 | c4715e2 next2 db897f169853 | Inconclusive | A ship destroys itself at full speed in a turn: on both screens the wreck keeps speed (7.4 u/s) and turns at the same rate as on the original until it goes; updates about 4 to 5 a second on both |
| 2026-12-28 | wreck-moves | wreckmoves 1 fdedcd95 | c4715e2 next2 db897f169853 | Inconclusive | A ship destroys itself at full speed in a turn: on both screens the wreck keeps speed (7.4 u/s) and turns at the same rate as on the original until it goes; updates about 4 to 5 a second on both |
