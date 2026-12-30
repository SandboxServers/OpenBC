# Grade an endurance campaign

A long session finds crashes, leftovers and drift that a short scene doesn't. Grade it by what was attempted, what
survived and why it stopped, each on its own.

## Run one

```powershell
python tools\long_run.py --bin <bin-folder> --out <new-folder> --hours 1 --seed 1
```

[Run fights with nobody at the PC](staged-fights.md#long-runs) lists the options. The farm runs 1, 2 and 3 hour
sessions of the same program through `tools/campaign_session.py`.

## Read how it ended

| `long_run.py` says | It means | Exit |
|---|---|---|
| `the hours are up` | the planned time was flown | 0 |
| `stop is there` | somebody or something asked it to stop | 0 |
| `the server ended with <code>` | the server process was gone | 1 |
| `less than <n> GB free` | the disk floor, 100 GB unless `--floor` says otherwise | 1 |
| `<n> joins failed one after another` | gave up after 20 failed joins | 1 |
| `the starbase is gone: the round is over` | only against the original: it takes nobody new after a restart | 1 |

Exit 0 is not "passed": a stopped run exits 0 too. A campaign session separates them: 0 flew the planned time, or ended
early because the original's starbase was gone; 1 broke off, 2 couldn't start, 3 was stopped or short of disk. Its `session.json` says why.

## Grade five things apart

| Question | Where to look |
|---|---|
| How long was attempted? | `--hours`, and `session.json` |
| How long did it run? | `hours.tsv`, a line an hour; `state.json` |
| Did the server survive? | the reason it stopped, `server.log` |
| Did the watcher survive? | `watcher lost` in `hours.tsv`, `watcher*.rpt` |
| Did everybody see the server's world? | `python tools/long_run_check.py <run-folder> <new-folder>` |

A watching game that ends is counted and started again. That is not a server failure, and the time without a watcher
is time nobody checked what a real game saw. Captains that leave, or whose line is cut, are part of the plan.

## Say it in one line

For example: "3 hours attempted, stopped by the disk floor after 1 h 40 min, server up until then, watcher lost
once." Those numbers are made up. Don't add up short runs into a long one: a fault that needs three hours can't show
in thirty runs of six minutes.

## Limits

- Bots aren't stock games, and what clients send says nothing about a stock client.
- Against the original, kills, hull and ticks aren't known.
- A clean campaign shows that nothing was noticed, not that nothing is wrong.

## Related

- [Diagnose a waiting or silent flight](stuck-job.md)

*Applies to: `tools/long_run.py`, `tools/campaign_session.py` and `tools/long_run_check.py`, on Windows.*
