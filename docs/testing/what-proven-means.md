# What "proven" means

OpenBC is called the same as the original only where somebody ran both, or showed it another way that's written down.
A passing test of our own shows that the code does what we meant, not that the original does it.

![Paired runs or another kind of proof support a claim; a person reviews it and sets the check's status; the standing snapshot says whether it still rests on the current code; a release confirming the same claim makes it final. Changed code means to renew or different; an edited claim means not final.](images/proof.drawio.svg)

In words: paired games or [another kind of proof](#ways-to-prove-something-without-paired-games) support a claim. A
person, not the grader, sets the check's status, and the check, category and roll-up pages are made from the records.
The standing then says whether the result still rests on the current code, and a release that confirms the same claim
makes it final. Changed code asks for a renewal; an edited pass condition or a reopened check is not final.

## Five things that are easy to mix up

| | What it judges | Words it uses | Set by |
|---|---|---|---|
| Run outcome | one comparison of runs | the grader says `MATCHED`, `DIFFERENT`, `TO BE CONFIRMED`, `INCONCLUSIVE` or `NO COMPARISON`; the row in runs.csv holds a status word | grader, then a person |
| Eligibility | whether a matching row may count towards closing | counts, or a note from `validation.py check` saying what it lacks | the records' rules |
| Requirement status | one check, in [checks.csv](../validation/checks.csv) | `Open`, `In progress`, `Matched`, `Proven`, `Different`, `Inconclusive`, `Excluded`, `Deviation` | a person |
| Snapshot standing | whether a closed result still rests on the code of one commit | `holds`, `ground`, `old`, `differs`, `unknown` | `validation.py standing` |
| Release certification | whether a release confirmed this same claim | a row in `releases.csv` | `validation_pages.py release` |

One `MATCHED` verdict doesn't close a check. `Matched` takes at least three pairs of runs that are alike in variant,
builds and setup, all agreeing, and no such pair differing. A matching row counts only if it names one pair and its
evidence, and, for a scene, has the age of what was seen and the marks of the original server and game.

## Three examples

The words in the last column are the generated page's, which reads the snapshot it names. They change when the records
do.

| Check | Status | What the page adds |
|---|---|---|
| [TX-0x04](../validation/pages/checks/TX-0x04.md), a message a normal game never sends | `Excluded` | Closed without a game played. It is out of reach, not shown to match |
| [HOST-10](../validation/pages/checks/HOST-10.md), player and server names | `Matched` | Paired games agreed, and the standing can later say **To renew**: the old result is not wrong, only not confirmed on the current code |
| [JOIN-13](../validation/pages/checks/JOIN-13.md), the ban list | `Deviation` | Ours also bans by the address packets come from. A difference on purpose is closed and never counts as a match |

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

A match by *n* pairs has seen *n* games (more in [Variation and replication](statistics.md)). A difference that shows in a share *p* of games appears in at least one of them
with probability 1-(1-p)^n, if the games don't depend on each other. With three pairs, a difference has to show in about four games of ten before you'd see it
four times in five. So a match is a statement about what was looked at, not a promise about every game.

Say which combinations were tested. Never say what percentage of the game is covered.

## Keeping old proof honest

`python tools/evidence holds` says, for each closed check, whether its result still rests on the current code, and what
to fly to renew it. See [Read the validation records](read-the-validation-records.md#check-whether-a-result-still-holds).

## Final, prefinal and not final

Every check has [its own page](../validation/pages/README.md) with its proof, under a category page and one roll-up.

- **Final:** closed, holds, and the last release confirmed this same claim.
- **Prefinal:** closed and still holds. It's ready for the next release. An excluded check rests on no code, so it
  needs no flight to hold.
- **To renew:** closed, but the standing is `old`, `ground` or `unknown`.
- **Different:** a renewal flight disagreed, or the check's status is `Different`.
- Anything else shows the check's status: the proof so far, not final.

The pages are made from the records by `python tools/validation.py report`; don't edit them. The standing is a snapshot,
taken again by `python tools/validation.py standing`. There is no release yet, so no check is final. See
[Confirm claims for a release](release-proof.md).

## Next steps

- [Compare OpenBC with the original](compare-with-the-original.md)
- [Read the validation records](read-the-validation-records.md)

*Applies to: the validation records in `docs/validation` and the graders in `tools/`.*
