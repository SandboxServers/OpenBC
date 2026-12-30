# Confirm claims for a release

A release writes down which checks were closed and still held on one commit. A check closed earlier but not confirmed
there is not final, however good its old runs were.

No release has been recorded yet, so no check is final.

## Refresh the snapshot

On the lab PC, with the recordings:

```bash
python tools/validation.py standing
python tools/validation.py check
```

`standing` asks `tools/evidence holds` what each closed check still rests on and writes `standing.csv`. Without the
lab's recordings or its renewals table it keeps the old file and says so.

## Make the release

```bash
python tools/validation_pages.py release <name>
```

It refuses when:

- the name is already recorded;
- `validation.py check` doesn't pass;
- there are uncommitted changes in the code, data, tests, tools, Makefile or the check records;
- the lab's recordings aren't there;
- a check that was final on the last release isn't ready now, unless you name it with `--drop <check>`.

It then adds one row for each **Prefinal** check to `releases.csv` and writes the pages again. Commit `releases.csv`, `standing.csv` and the pages together.

## What a row holds

Release, date, commit, check, status, standing, the recorded proof (run IDs or way of proof) and a **claim** mark of 12
hex digits.

The claim is made from the check's status, lane, action, pass condition and source, the experiments its matching runs
were, and the way it was closed.

| Change | Still confirmed? |
|---|---|
| Summary or evidence text reworded | yes |
| The same experiment flown again under new run IDs | yes |
| The pass condition edited, or another scene or setup recorded | no: it is a new claim |
| The check reopened | no |

So a check confirmed for one release whose pass condition you then tighten is no longer shown as final, even though its
number is the same.

Only the last release counts for **Final**. Earlier rows stay in the file and are listed on the check's page.

## Dropped claims

`--drop` lets the release go ahead although a check that was final last time isn't ready now, and records no reason.
It doesn't leave out a check that is ready. Write the check and why in the commit message or the check's note.

## Keep what a reader needs

A person without the lab can read `releases.csv`, `standing.csv`, the tables and the generated pages at the commit that
added the release's rows. The `commit` column names the code that was checked, which is earlier. They can't grade a run again: recordings aren't in the repository. Keep the recordings the release names; see
[Manage storage and deletion](../operations/retention.md).

## Related

- [What "proven" means](what-proven-means.md)
- [Read the validation records](read-the-validation-records.md)

*Applies to: `tools/validation.py` and `tools/validation_pages.py`.*
