# Run the test farm

Spare PCs can fly lab fights for you. One PC, the **scheduler**, hands out jobs. Each **worker** asks for one, flies it
and sends the recording back. The code is in `tools/farm/` and uses Python's standard library only.

You need this when one PC is too slow for the number of runs you want. Jobs with stock games need your own legitimate
copy of the game, and Windows on the scheduler. Jobs of bots only need no game. Use only machines you own: the game
files are copied to them.

![A worker asks the scheduler for a job; the scheduler leases one that fits; the worker fetches the game and programs, flies, reports that it is still flying, then sends the recording and says it's done. After 90 seconds of silence the job goes back to the queue.](images/farm.drawio.svg)

The worker always asks and the scheduler answers. A job that doesn't move is one of these:

| What you see | Means | Look at |
|---|---|---|
| `not flown:` with a reason | No machine fits: trust, mod, seats or system | `farm.py status`, then [qualify the machine](worker-qualification.md) if it's trust |
| `waits:` after a machine | That machine is busy, paused, on battery or short of memory or disk | Wait, or change `worker.json` |
| Running, but the worker is silent | After 90 seconds the job goes back into the queue | `worker.log` and `load.tsv`, see [Diagnose a waiting or silent flight](stuck-job.md) |

Trust is given apart for drawn fights and for each speed.

> [!CAUTION]
> A worker runs programs that the scheduler sends. Whoever controls the scheduler's PC, or holds a worker's key, can run
> programs on that worker. Requests are signed but not encrypted, so keep the farm on your own network.

## Set up the scheduler

In these commands `<farm>` is the scheduler's folder and `<address>` is this PC's address on your local network.

1. Make the clean copy of the game that workers fetch, from a [lab](build-the-lab.md) with `dedi`, `client` and
   `client2`. For bot fights only, skip this step: `farm.py bots` needs no game.

   ```powershell
   python tools\farm\farm.py game --state <farm> --from <lab-folder>
   ```

2. Start the scheduler and leave it running:

   ```powershell
   python tools\farm\farm.py scheduler --state <farm> --listen <address>
   ```

   To start it at logon, run `farm.py startup` with the same options. It writes a file you can put in `shell:startup`.

3. Allow the port, 22190 by default, from your local network only, in an administrator's PowerShell:

   ```powershell
   New-NetFirewallRule -DisplayName "OpenBC farm" -Direction Inbound -Protocol TCP -LocalPort 22190 -Action Allow -InterfaceAlias "<adapter>" -RemoteAddress LocalSubnet -Profile Any
   ```

   `<adapter>` is the network adapter's name. A rule that blocks `python.exe` wins over this one.

## Add a worker

The worker needs Windows 10 or 11, a logged-on user and about 6 GB of free disk. Nothing needs installing.

1. On the scheduler's PC:

   ```powershell
   python tools\farm\farm.py kit <name> --state <farm> --address <address> --out <folder>
   ```

2. Carry `join-<name>.cmd` to the worker yourself. It holds the secret the machine joins with, works once and for an
   hour. Don't mail or post it.
3. On the worker, put it in a folder of its own and start it. Delete the other copies.

It fetches Python, the farm's code and, with its first job, the game. Limits such as how many fights at once are in
`worker.json` in the `openbc-farm` folder. A worker takes no new job while somebody uses the machine, while something
has the whole screen, or on battery.

To stop a worker, run `stop-worker.cmd` or close its window. To remove it, delete its folder and run
`farm.py forget <name> --state <farm>` on the scheduler.

To use the scheduler's own PC as a worker too:

```powershell
python tools\farm\farm.py local --state <farm> --dir <worker-folder> --address <address>
python tools\farm\farm.py work --dir <worker-folder>
```

A Linux machine can work as well, running the games under Proton with `tools/farm/linux.sh`, over an ssh tunnel
(`farm.py tunnel`). See the [farm guide](../guides/test-farm.md) for it, and for drawn fights with
`tools/farm/desktop.ps1`.

## Trust a worker first

A new machine's results don't count until it has flown known scenes with the known verdicts, and trust is per machine,
per speed or drawn mode, and per game copy. See [Commission and retire a worker](worker-qualification.md).

## Fly jobs

A job is written `n:scene:server`, with `stock` or `ours` as the server:

```powershell
python tools\farm\farm.py submit --state <farm> --bin <bin-folder> --out <results-folder> --build "<commit>" --wait <tag> 1:controls:stock 1:controls:ours
```

Add `--drawn`, `--speed <n>`, `--link "40 90 --lose 3"` or `--machine <name>` as needed. With `--lists <folder>` a
submission is held to the scenes proven the same undrawn and their speeds. Only `stock_controls.py` scenes fly on the
farm.

Fights of bots only need no game, and no trust:

```powershell
python tools\farm\farm.py bots --state <farm> --bin <bin-folder> --out <results-folder> <tag> --seeds 1-12
```

## Watch and steer it

Each of these also takes `--state <farm>`, the scheduler's folder.

| Command (all with `--state <farm>`) | Does |
|---|---|
| `farm.py status` | machines, queue, and why a job waits |
| `farm.py pause <name>`, `farm.py resume <name>` | stop or restart handing out work |
| `farm.py priority <what> <n>` | change the order of queued jobs |
| `farm.py cancel <what>` | call off jobs |
| `farm.py again <id>` | fly a finished fight once more |
| `farm.py report --since 24h` | fights, halts and load, with farm names only |
| `farm.py campaign ...` | long sessions on every worker |

A job's **queue age** runs from when you hand it in, and its **active time** from when a machine takes it. A job can be
old without anything being wrong. To find out, see [Diagnose a waiting or silent flight](stuck-job.md).

A run that didn't fly, or that counts neither way at speed, is flown again, at most three tries, each in its own folder.
A try that broke off is sent home too where it can be; keep it, and count it as not flown. A run from a machine that
isn't trusted says `machine trusted: false` in its `run.json`.

## Check that it works

`farm.py status` shows your worker and its job, and the results folder gets one folder for each run with `run.json` in
it. Grade them like any other run: see [Compare OpenBC with the original](compare-with-the-original.md#grade-them).

## Related

- [The test farm in detail](../guides/test-farm.md), including what has and hasn't been tried
- [Run fights with nobody at the PC](staged-fights.md)

*Applies to: `tools/farm/`.*
