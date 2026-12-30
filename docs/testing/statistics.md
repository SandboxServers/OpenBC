# Variation and replication

The original doesn't do the same thing twice, so one run proves little. Count how many independent games you have, and
say what that many could and couldn't have shown.

## What one sample is

One sample is one run: a fresh server, fresh games, one scene. Ten hits inside one run are not ten samples, because
they share the server, the clock and everything that happened before them.

Runs flown within an hour of each other also hang together. `tools/group_judge.py` calls such a set a **sitting** and
asks for reference runs from three sittings.

## How much the original varies

[stock-scatter.md](../validation/stock-scatter.md) lists it per scene. Ships at rest stay within fractions of a unit;
points for the same kill can differ by hundreds. A tolerance comes from the original's own runs, and is written down
in [scenes.json](../validation/scenes.json) before ours are graded.

## Three graders, three questions

| Tool | Question | Needs | Limit |
|---|---|---|---|
| `tools/stock_controls.py --compare` | Is this run of ours within what the original did? | 3 runs of the original | one run at a time |
| `tools/set_judge.py` | Does ours do a thing as often as the original? | two sets; fewer than 12 a side can leave it `UNDECIDED` | alpha 0.05 |
| `tools/group_judge.py` | Does another machine or clock speed change the game? | 12 runs judged, 30 reference runs | alpha 0.01; never one server against the other |

`set_judge.py` uses Fisher's exact test on each event and each number that falls into two clear groups.
`group_judge.py` compares distributions after taking off the scene's tolerance, and judges the smallest p-value
against how small the smallest comes out when the runs are split at random. Its docstring states the test.

## Many readings, some false alarms

A scene has many values. Test each at 0.05 and some will differ by chance. So a `DIFFERENT` from `set_judge.py` is
confirmed with a second set of new runs of ours, and `group_judge.py` corrects for the number of values.

## How fine a match can see

A difference that shows in a share *p* of games appears in at least one of *n* games with probability
1-(1-p)^n, if the games are independent. Runs of one sitting can be alike, and then the chance is lower.

| Pairs | Seen four times in five if it shows in at least |
|---:|---|
| 3 | 42 % of games |
| 12 | 13 % of games |

With *p* = 0.42 and *n* = 3: 1 - 0.58³ = 0.80. This is an upper bound on sensitivity: it says nothing of what the
grader doesn't read, or of a shift inside a tolerance.

## Set the budget before you fly

- Three pairs is the least that can close a check as `Matched`.
- The scene ladder flies 3 to 10 runs a step ([rendering](rendering.md)).
- Decide the number, the tolerance and what counts as invalid first. Adding runs until the answer changes finds
  chance, not behaviour.

## Related

- [What "proven" means](what-proven-means.md)
- [tools/evidence](../../tools/evidence/README.md): `scatter`, and the "how fine" share printed with a match

*Applies to: the graders in `tools/`.*
