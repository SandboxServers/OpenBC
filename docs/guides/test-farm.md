# The test farm: other PCs in the house fly fights

Fights that draw nothing need no graphics card ([staged fights](staged-fights.md)), so a
spare PC can fly them. One PC, the **scheduler**, hands out jobs; each **worker** asks for
one, flies it and sends the recording back. The code is `tools/farm/`, Python's standard
library only.

## Adding a machine

The machine needs Windows 10 or 11, a logged-in user and about 2 GB of free disk per four
fights flown at once. Nothing is installed: no Python, no game, no runtime.

Once, on the scheduler's PC (here `S` is `B:\openbc\farm\scheduler`, the address is this
PC's own in the house, from `ipconfig`):

1. Make the clean copy of the game that workers fetch:
   `python tools\farm\farm.py game --state S --from <a lab with dedi, client, client2>`
2. Start the scheduler and leave it running:
   `python tools\farm\farm.py scheduler --state S --listen 192.168.x.y`
3. Let the house reach it: in an administrator PowerShell, one rule, private networks only:
   `New-NetFirewallRule -DisplayName "OpenBC farm" -Direction Inbound -Protocol TCP -LocalPort 22190 -Action Allow -Profile Private -RemoteAddress LocalSubnet`

For each machine:

1. On the scheduler's PC:
   `python tools\farm\farm.py kit KITCHEN --state S --address 192.168.x.y --out <USB stick or folder>`
2. Carry `join-KITCHEN.cmd` to the machine yourself. **Do not mail or post it:** it holds
   the secret with which that machine joins. It works once, for an hour.
3. On the machine, put the file in a folder of its own (say `C:\openbc-farm-join`) and
   double-click it. Delete the copy left on the stick.

It downloads Python and the farm's code from the scheduler's PC (and runs them only if
they match the hashes written in the file), looks the PC over and says what is missing,
pairs, and starts asking for work. The first job also fetches the game, about 560 MB.
Windows may warn about a downloaded script, or a virus scanner about `openbc-play.exe`,
which puts our clock DLL into the game: neither has been tried on a second PC.

Afterwards, in the `openbc-farm` folder beside the file:

| To | Do |
|---|---|
| Work again after a restart or a stop | start `join-KITCHEN.cmd` again |
| Stop at once | run `stop-worker.cmd` or close the window: nothing is left running |
| Start it at logon | put a shortcut to the join file in `shell:startup` |
| Remove it | stop it, then delete the folder; on the scheduler `farm.py forget KITCHEN` |

`worker.json` there has the limits: `slots` (fights at once; by default a quarter of the
processors, at most 4), `min_free_mem_mb`, `min_free_disk_gb`, `idle_minutes` (no new job
while the machine was used less long ago; running fights finish; 0: always work).

## Flying on it

    python tools/farm/farm.py submit --state S --bin BIN --out OUT --build "abc123 (name)" \
        --lists <shared folder> --wait TAG 1:controls:stock 1:controls:ours
    python tools/farm/farm.py status --state S

`n:scene:server[:other]` and the folder names are those of the shared `pool.py`, so the
same grading works on them. `--lists` holds a submission to the scenes listed as the same
undrawn (`undrawn-scenes`) and their speeds (`speed-scenes`). `--machine NAME` gives the
jobs to one machine. The programs in `BIN` and the runner of this worktree are sent along
by hash, so every machine flies the same. Only `stock_controls.py` scenes go to the farm.

A flight that did not fly (exit 1) or counts neither way at speed (exit 3) is flown again,
up to three tries, each kept in its own folder (`-again1`, `-again2`). Without `--lists`
any scene and a speed up to 4 may be submitted, for proving one. Qualifying is at speed 1
only: a machine's results at speed are not proven by it.

`run.json` of each run gets `machine`, `machine info` (system, processors, memory, disk,
days up) and `machine trusted`.

## A new machine is not yet trusted

Its results count only after it has flown known scenes with the known verdicts on both
servers, and those of this PC's original:

    python tools/farm/farm.py qualify KITCHEN --state S --bin BIN --out OUT --reference RUNS

It flies `controls`, `deaths` and `ram` three times on each server on that machine and
grades ours against its original, and its original against three runs of the original from
this PC in `RUNS` (folders `*-controls-stock-*` and so on, same programs and runner).
Without those it is never trusted. Trust is for the machine; qualify again after its
Windows or hardware changes.

## Who is let in, and what a worker will do

- Workers only call out. The scheduler listens on one address, a private one, and drops
  anything from outside `127/8`, `10/8`, `172.16/12` and `192.168/16`. No router changes.
- Every request and every answer is signed (HMAC-SHA256) with the machine's own key, with
  a time and a number used once. Nothing is encrypted: somebody listening on the house's
  network can see the game files and recordings go by, not forge them.
- Unsigned: only the download of Python and the farm's code, while a pairing is open, and
  the pairing itself, which proves the join file's secret without sending it.
- The lasting key is made from that secret and a number from each side. A copy of the join
  file kept after use, together with a recording of the pairing from the network, would
  give the key: delete the copies.
- A job is data: scene, server, speed, hashes. The worker builds the command itself and
  runs only our runner. But the runner and programs come from the scheduler, so **whoever
  controls the scheduler's PC, or holds a worker's key, can run programs on that worker.**
  `farm.py forget NAME` ends a key.
- Games run on the worker's loopback with `--no-master`; every game copy's master server
  file is written as `127.0.0.1` by the worker itself.
- The game files go only to machines Steve pairs. They are never in the repository.

## What is shown, and what is not

Measured 2026-12-28 on the scheduler's own PC, worker and scheduler over loopback, three
fights at once, joined with the join file as a new machine would be:

- The game (14,222 files, 559 MB) reached the worker in about a minute; its folder is then
  about 710 MB.
- `qualify`: `controls`, `deaths` and `ram`, three runs on each server. Ours against the
  farm's original 9 of 9 `MATCHED`, the farm's original against three runs flown the usual
  way on the same PC 9 of 9 `MATCHED`.
- `stop-worker.cmd` in the middle of a fight, and killing only the worker's process: no
  game, server or runner was left either time.

**Not tried:** a second PC at all; a PC without the game ever installed (the game should
need no registry key, since on this PC its key holds no values and it uses its own folder);
a PC with nobody logged in; the pause while somebody uses the machine; speed above 1 on
the farm; the real network between two PCs; the firewall rule; a virus scanner.
