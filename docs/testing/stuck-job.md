# Diagnose a waiting or silent flight

A queued job and a running job fail in different ways. Find out which you have before you cancel anything.

## Two times

| Time | Counts from | Ends |
|---|---|---|
| Queue age | the job was handed in | a machine takes it |
| Active time | a machine took it, including fetching programs and the game | the job is done or failed |

A long queue age can be normal. Mission Control calls a running flight stuck when it takes more than three times the
usual time for its scene and server, and at least ten minutes.

## It's waiting

```bash
python tools/farm/farm.py status --state <farm>
```

`not flown:` lines say why no machine takes a job, and `waits:` after a machine why it takes none.

| Reason | What to do |
|---|---|
| paused by hand | `farm.py resume <name> --state <farm>` |
| somebody uses the machine, whole screen, on battery, disk or memory short | wait, or change `worker.json` |
| not trusted for this kind of fight on this game copy | [qualify the machine](worker-qualification.md) |
| it doesn't hold the mod, lacks a third seat or drawn seats, or runs the wrong system | hand it to another machine |
| for a machine that has not joined | hand it in again without `--machine` |

A file `ALARM.txt` in the scheduler's folder, or an `ALARM:` line, means the scheduler itself hands nothing out or
passes a job over.

## It's running and says nothing

1. Look at the machine's `worker.log` and `load.tsv` in the scheduler's `machines/<name>/` folder. A blank figure is
   one the machine doesn't give.
2. Check when it was last heard. After 90 seconds without a word, its job goes back into the queue. A job lost three
   times is `failed`.
3. Every job has a time limit, 30 minutes unless `--minutes` said otherwise. A try over it is ended and noted as
   `ended after too long`.
4. If a game stalls and the figures don't say why, run `tools/farm/stall_stack.py` on that machine with the worker's
   Python while it happens. It only reads.

A silent console is not proof that nothing happens: a game writes nothing while it loads.

## Tries and repeats

- A run that didn't fly, or counts neither way at speed, is flown again by the worker, at most three tries, each in
  its own folder.
- A run the machine was too slow for is handed in again at most twice.
- `farm.py again <id> --state <farm>` flies a finished fight once more. `farm.py cancel <what> --state <farm>` calls
  jobs off.

## Keep the incomplete record

A try that broke off is still packed and sent home when possible, with `console.txt`. A worker keeps what it couldn't
hand over, also across restarts. Don't delete a results folder to clear an error, and count a partial run as not
flown, not as a match.

*Applies to: `tools/farm/` and `tools/mission_control/`.*
