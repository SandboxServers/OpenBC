# What can legitimately be inferred

A statement here is only as strong as the way it was found out, and each page has to say which way that was.

For a player or host: "it works like the original" means somebody compared that thing, on that build, in the cases
they tried, and no more.

Read at commit `b1a00877`. The rules for status and comparison are in
[what proven means](../testing/what-proven-means.md) and the [validation records](../validation/README.md); this page
says how the papers use them.
Numbers and order checked against ed287389.

## Kinds of statement

| The page says | It rests on | It does not show |
|---|---|---|
| The code does X | Reading the named function at the named commit | That it was run |
| Our test expects X | A test file and test name | That the original does X |
| Observed on the original | A recording, log or capture that is named | That it happens in other scenes |
| Confirmed by comparison | A check's page and its status | Anything outside the cases tried |
| Inference | Stated premises | Fact |
| Unknown | Nothing yet | |

## Ranking sources

For what the original does, in order of weight:

1. The original server and stock games doing the same thing repeatedly.
2. A reading of how the original works, on the path a dedicated multiplayer game takes.
3. Existing measurements and recorded games.
4. What OpenBC assumes.

For what OpenBC does, the order is different: a run of the build, then a test of it, then its code, then a document
about it. An older document that disagrees with the code is wrong about OpenBC until somebody shows otherwise.

## Trying to prove a claim wrong

A claim is worth stating when one can say what would contradict it.

| Claim | Would be contradicted by |
|---|---|
| A shield facing below a tenth stops nothing | A hit on such a facing that lowers it and spares the hull, in a run |
| A refused ship is shown to nobody | A second player seeing it |
| A stall is not made up by extra ticks | Two ticks closer together than 33 ms after a stall |

Boundaries are tried below, at and above the value, and once where nothing should happen.

## Negative evidence

"We did not see it" counts only if the thing could have happened and would have been seen.

- Two runs in which nobody was hit say nothing about damage.
- A log that drops lines, or telemetry that lost rows, cannot show that something was absent. Both count their losses
  ([writers](runtime/writers.md)); read the counts first.
- Code that is not found by a search is not proof of absence: say what was searched.
- With three matching pairs, a difference that shows in four games of ten would be seen about four times in five.
  Rarer ones can easily be missed.

## When sources disagree

1. Write both down, with the build each rests on.
2. Do not average them or pick the nicer one.
3. Ask whether they are about the same thing: same path, same setting, same observer.
4. Run the original against itself first, to know its own scatter.
5. Until a run settles it, the statement is Unknown or the check is Inconclusive.

A comparison is graded up to the first difference. After it the two games drift apart.

## Four questions about a result

Keep these apart; a yes to one is not a yes to another.

| Question | Where it is answered |
|---|---|
| What did a comparison find? | The run's verdict |
| Is the requirement closed? | The check's status |
| Does the old result still rest on the current code? | `python tools/evidence holds` |
| Did a release confirm this claim? | `releases.csv`; there is no release yet |

## Reviewing before a release

- Freeze the commit and the data that will be given out.
- Compare each claim with what was claimed before; name what was dropped and why.
- Renew results whose code or data changed; see [when checks reopen](../validation/audits.md).
- Read what the generated [check pages](../validation/pages/README.md) say, not a number copied from an earlier day.
- List deliberate differences as differences, never as matches.

## Limits of these papers

The papers were written from code, tests and records. Nothing was built, started or flown for them. Where a paper says
what a player would see, and no record shows it, it says so.

## Keeping this right

Reopened when the grading rules, the status meanings or the order of sources change.
