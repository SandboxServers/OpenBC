# What "proven" means

OpenBC is called the same as the original only where somebody ran both, or showed it another way that's written down.
A passing test of our own shows that the code does what we meant, not that the original does it.

![The same steps on both servers, graded, recorded and summed up.](images/proof.drawio.svg)

## Two things that are easy to mix up

| | What it judges | Words it uses |
|---|---|---|
| A verdict | one comparison of runs, made by `tools/stock_controls.py --compare` | `MATCHED`, `DIFFERENT`, `TO BE CONFIRMED`, `INCONCLUSIVE`, `NO COMPARISON` |
| A status | one check, in [checks.csv](../validation/checks.csv) | `Open`, `In progress`, `Matched`, `Proven`, `Different`, `Inconclusive`, `Excluded`, `Deviation` |

One `MATCHED` verdict doesn't close a check. It takes at least three pairs of runs that are alike in variant, builds and
setup, all agreeing, and no such pair differing.

## What each status means

| Status | Meaning |
|---|---|
| Open | Nobody has looked yet |
| In progress | Part of it is known, or being worked on |
| Matched | At least three alike pairs of runs agree with the original, and none differs |
| Proven | Shown another way, named in [closures.csv](../validation/closures.csv) |
| Different | A confirmed difference |
| Inconclusive | Tried, and the evidence doesn't settle it |
| Excluded | Shown to be out of reach in dedicated multiplayer |
| Deviation | Different on purpose. It never counts as a match |

`Matched`, `Proven`, `Excluded` and `Deviation` count as closed.

## Ways to prove something without paired games

| Way | Used for |
|---|---|
| `packets` | what a message holds and who gets it, from captures |
| `test` | a test of our own tools or code that fails when the thing is broken |
| `hand` | menus and looks, worked by a person |
| `statistics` | what varies, over many runs |
| `audit` | an inventory of sources or records |

"A message occurs", "it reaches the right players" and "it does the same there" are three different claims. A record
has to say which one it shows.

## What counts as evidence

In order of weight:

1. The original server and stock games doing the same thing repeatedly.
2. A reading of how the original works, on the path a dedicated multiplayer game takes.
3. Existing measurements and recorded games.
4. What OpenBC assumes.

## Rules a comparison has to meet

- **Run the original against itself first.** Its own scatter sets the tolerance. See
  [stock-scatter.md](../validation/stock-scatter.md).
- **The thing has to happen.** Two runs in which nobody was hit prove nothing.
- **Compare how a fight goes, not only how it ends.** Errors can cancel each other out.
- **Stop grading at the first difference.** After it, the two games drift apart.
- **Exact things have no tolerance.** A kill, a seat or a team is exact. Only measured numbers have one.
- **Results belong to the build they were made with.** Fly them again when something they depend on changes.

A check is done only when these have been looked at, where they apply:

- **Everybody's view:** who did it, who it was done to, a bystander, and somebody who joins later.
- **Limits:** below, at and above each threshold, and one case where nothing should happen.
- **Interruption:** stop anything that lasts halfway, and start it again.
- **Messages:** direction, receivers, order, contents and effect.

## How much a match can see

A match by *n* pairs has seen *n* games. A difference that shows in a share *p* of games appears in at least one of them
with probability 1-(1-p)^n. With three pairs, a difference has to show in about four games of ten before you'd see it
four times in five. So a match is a statement about what was looked at, not a promise about every game.

Say which combinations were tested. Never say what percentage of the game is covered.

## Keeping old proof honest

`python tools/evidence holds` says, for each closed check, whether its result still rests on the current code, and what
to fly to renew it. See [Read the validation records](read-the-validation-records.md#check-whether-a-result-still-holds).

## Final, prefinal and not final

Every check has [its own page](../validation/pages/README.md) with its proof, under a category page and one roll-up.

- **Not final:** the check isn't closed. Its page shows the proof so far.
- **Prefinal:** closed, and the result still holds. It's ready for the next release.
- **Final:** confirmed for a release. Each release confirms it again; a change in between doesn't.
- **To renew:** closed, but code it rests on has changed since it was shown.

The pages are made from the records by `python tools/validation.py report`; don't edit them. Whether a result still
holds is a snapshot, taken again by `python tools/validation.py standing` when changes are merged and at a release. There is no release yet,
so no check is final.

## Next steps

- [Compare OpenBC with the original](compare-with-the-original.md)
- [Read the validation records](read-the-validation-records.md)

*Applies to: the validation records in `docs/validation` and the graders in `tools/`.*
