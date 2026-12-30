# Read the validation records

The files in `docs/validation` say what has been compared with the original, how it came out, and what is left.
Start with [STATUS.md](../validation/STATUS.md) for where things stand, or [CHECKLIST.md](../validation/CHECKLIST.md)
for every check.

To look up one check, start at [every check and its proof](../validation/pages/README.md). You don't need the lab to
read any of this: clone the repository, and the tables, the standing snapshot and the pages are all there.

## Follow one row to its page

Take the run `typed1` of the check `HOST-10`.

1. In [runs.csv](../validation/runs.csv) its row says: variant "player names of 15 letters, one twice", run with
   `tools/stock_roster.py --names` against the original, on commit `3e06e8f` of ours, result `Matched`, and where the
   recordings are.
2. In [checks.csv](../validation/checks.csv) the row `HOST-10` holds the action, the pass condition, the status and the
   evidence in words.
3. [The check's page](../validation/pages/checks/HOST-10.md) puts both together. It links as
   `checks/HOST-10.md#run-typed1`, groups runs that saw the same, and separates paired runs from runs with no
   comparison.
4. The top of the page says whether the result still holds, from `standing.csv`. "What changed since" lists commits.
5. Once there's a release, the page lists which releases confirmed it.

So a matched run, a closed check and a current result are three separate statements.

## When the code changes

`standing` can turn a closed check into **To renew**, or **Different** if a renewal flight disagreed. A renewal flown
with a newer version of a scene doesn't count until its runs are in runs.csv. Nothing is deleted: the old runs stay.

## Files

| File | Holds | Written by |
|---|---|---|
| [checks.csv](../validation/checks.csv) | one row for each thing to check, and its status | hand |
| [runs.csv](../validation/runs.csv) | one row for each experiment and check | hand, from a run's `run.json` |
| [closures.csv](../validation/closures.csv) | how a check marked `Proven` was shown | hand |
| [standing.csv](../validation/standing.csv) | what still held, on which commit, when last asked | `validation.py standing` |
| `releases.csv` (none yet) | what each release confirmed | `validation_pages.py release` |
| [pages/](../validation/pages/README.md) | a page per check and category | `validation.py report`. Never edit them |
| [STATUS.md](../validation/STATUS.md), [CHECKLIST.md](../validation/CHECKLIST.md) | pages made from the tables | `validation.py report`. Never edit them |
| [scenes.json](../validation/scenes.json) | what each lab scene does, expects and tolerates | hand |
| [speed-limits.json](../validation/speed-limits.json) | how fast each scene may be flown | hand and `ladder.py` |
| [known-differences.json](../validation/known-differences.json) | differences the grader reads as known | hand |
| [deliberate-differences.md](../validation/deliberate-differences.md) | what we do differently on purpose, and what's still undecided | hand |
| [original-defects.md](../validation/original-defects.md) | defects of the original that touch a match, and what we do | hand |
| [stock-scatter.md](../validation/stock-scatter.md) | how much the original varies from itself | hand, around `stock_scatter.py` |
| [scene-steps.md](../validation/scene-steps.md) | which scenes may be flown undrawn or faster | `scene_steps.py` |
| [world-consistency.md](../validation/world-consistency.md) | whether all players saw the same world | hand, from `world_check.py` |
| [score-cases.md](../validation/score-cases.md), [stock-menus.md](../validation/stock-menus.md) | scoring cases and menu options | hand |
| [audits.md](../validation/audits.md), [source-index.csv](../validation/source-index.csv) | searches for behaviour no check covers | hand |
| `rules/<stream>.csv` | single rules of the original, each with whether ours meets it | hand |

The [validation README](../validation/README.md) has the column rules for all of them.

## checks.csv

| Column | Holds |
|---|---|
| `id` | the check's name, such as `LAB-02` |
| `milestone`, `group`, `lane` | where it belongs |
| `action`, `grade` | what to do and what to expect |
| `source`, `ref`, `hook` | where to start: `ref` points into an outside reference, `hook` into this repository |
| `status` | see [What "proven" means](what-proven-means.md#what-each-status-means) |
| `summary` | one or two plain sentences: what was found and what's open |
| `evidence` | the detail |
| `finding`, `build` | for a difference: `seen`, `fixed` or `checked`, and with which build |
| `issue`, `note` | tracker number and remarks |

## runs.csv

| Columns | Hold |
|---|---|
| `case_id`, `variant`, `run_id`, `pair` | the check, and which pair of runs this is |
| `date`, `tester` | when and by whom |
| `reference_build`, `client_build`, `client_version` | marks of the original server and stock game used |
| `openbc_build` | the commit flown, or `none` for the original alone |
| `scene`, `data`, `pilot`, `helper`, `records` | from the run's `run.json` |
| `mission`, `system`, `ships`, `peers`, `network`, `seed`, `profile` | the setup |
| `inputs`, `expected`, `tolerance` | filled by hand when there's no scene |
| `actual`, `first_difference` | what happened |
| `status`, `decision` | the outcome |
| `evidence` | where the recordings are |

Recordings aren't in the repository, because they're large and hold the game's output. A value starting `lab:` names a
folder on the machine that flew it. To check a result, fly it again with
[Compare OpenBC with the original](compare-with-the-original.md).

## Commands

| Command | Does |
|---|---|
| `python tools/validation.py check` | checks that the tables are sound and the generated pages are current |
| `python tools/validation.py report` | writes STATUS.md, CHECKLIST.md and the pages of the checks |
| `python tools/validation.py standing` | asks what still holds, then writes them. Needs the lab's recordings |
| `python tools/validation.py stale <reference-folder>` | lists rules whose source changed. Needs the outside reference |

After you change a table, run `report` and then `check`. `check` may print notes about runs that can't close their
check. Those aren't errors; the last line counts the problems.

## Record a result

1. Set the check to `In progress`. Put what you know in `evidence`, and a plain `summary`.
2. Fly it on both servers from a committed build.
3. Add a row to `runs.csv` for each pair, whatever came out.
4. Set the status, run `report` and `check`, and commit the tables with the fix.

## Check whether a result still holds

```bash
python tools/evidence holds --target <commit>
```

| State | Means |
|---|---|
| holds | nothing the result rests on differs from the build it was flown with |
| ground | only code that every game runs through differs |
| old | code in an area the check judges differs. Not wrong, just not confirmed on this build |
| unknown | the record names no build that can be told |

A fifth state, `differs`, means a renewal flight disagreed. Without the lab's recordings `validation.py standing` keeps
the snapshot as it was and says so. To say what's already flown, point `holds` to the recordings with `--lab <folder>`.
See
[tools/evidence](../../tools/evidence/README.md) for the other commands and their limits.

*Applies to: `docs/validation`, `tools/validation.py` and `tools/evidence`.*
