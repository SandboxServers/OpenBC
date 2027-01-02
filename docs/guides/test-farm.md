# The test farm: other PCs in the house fly fights

**A machine that runs servers for others flies nothing:** no jobs, no campaign, no floods,
no measurements. Its worker is paused and stopped for as long as the servers run there.

Fights that draw nothing need no graphics card ([staged fights](staged-fights.md)), so a
spare PC can fly them. One PC, the **scheduler**, hands out jobs; each **worker** asks for
one, flies it and sends the recording back. The code is `tools/farm/`, Python's standard
library only.

## Adding a machine

The machine needs Windows 10 or 11, a logged-in user and 6 GB of free disk: joining is
refused below `min_free_disk_gb` (5) plus the game (0.7). The seats add little (see "One
copy of the game"), recordings more while they wait. Nothing is installed: no Python, no
game, no runtime.

Once, on the scheduler's PC (here `S` is `B:\openbc\farm\scheduler`, the address is this
PC's own in the house, from `ipconfig`):

1. Make the clean copy of the game that workers fetch:
   `python tools\farm\farm.py game --state S --from <a lab with dedi, client, client2>`
2. Start the scheduler and leave it running:
   `python tools\farm\farm.py scheduler --state S --listen 192.168.x.y`
   To have it start at logon: `farm.py startup --state S --listen 192.168.x.y` writes
   `start-scheduler.cmd` in `S`; put a shortcut to it in `shell:startup`.
3. Let the house reach it: one rule, made in an administrator PowerShell. Bind it to the
   adapter the house is on, so that a VPN's side stays shut, whatever Windows calls the
   network (`Get-NetConnectionProfile` gives the name; here `Wi-Fi`):

       New-NetFirewallRule -DisplayName "OpenBC farm" -Direction Inbound -Protocol TCP -LocalPort 22190 -Action Allow -InterfaceAlias "Wi-Fi" -RemoteAddress LocalSubnet -Profile Any

   To take it away: `Remove-NetFirewallRule -DisplayName "OpenBC farm"`.

   A rule that blocks `python.exe`, as Windows leaves behind when its own question was
   dismissed, wins over this one. To see whether there is one:

       Get-NetFirewallApplicationFilter | Where-Object Program -match 'python' | Get-NetFirewallRule | Format-Table DisplayName,Action,Enabled,Profile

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
| Remove it | stop it, then delete the folder; on the scheduler `farm.py forget KITCHEN --state S` |

`worker.json` there has the limits: `slots` (fights at once; by default a quarter of the
processors, at most 4), `min_free_mem_mb`, `min_free_disk_gb`, `idle_minutes` and
`priority`. No new job is taken while the machine was used within `idle_minutes`, while
something has the whole screen or a presentation runs, or on battery; running fights
finish (0 minutes: always work). The games run at below-normal priority (`priority`),
silent and with their windows minimized; the windows are still there to be seen.

`lab_roots` (folders, each with the rights of the worker's own) shares the seats' game
copies and what their fights write among several drives, and `start_gap` keeps fight starts
that many seconds apart. A relative root is one under the worker's folder.
A modded game is handed in with `submit ... --mod LABEL --game LAB`, LAB being a lab with
the mod installed (`tools/modded_install.py`). Only a machine whose `worker.json` lists
LABEL in `"mods"` takes such a job, into seat folders of the mod's own.

## Silence

On a machine whose `worker.json` says `"mute": true` (Windows), its fights are silenced:
the lab copies come without the videos the game starts with, and every game run from the
worker's own folders is muted in the volume mixer. The muter looks every fifth of a second,
not all the time, so a sound can be heard for a moment before the game making it is muted.
A worker that cannot mute takes no job.
A copy's own sound settings are off too, but do not by themselves keep the game quiet.

Before a changed scheduler goes live, `python tools/farm/dryrun.py --state S --against
LIVE/tools/farm` lets it loose on a copy of the state: any rule failing on any job of the
last day fails the run, and machines that would get other work are listed. In a live
scheduler a job a rule fails on is passed over, said once, and raises the alarm.

A drawn job marked as evidence (`"evidence"` in its record; renewals mark theirs) starts
with at most two beside it and takes no more while it flies. An unpinned undrawn job stays
within the number its machine was judged with at its speed. Drawn evidence that has waited
15 minutes goes first whatever its priority, so the machine drains for it.

`beside.json` in the scheduler's folder, `{"NAME": {"games": 9}}`, holds a machine to so
many drawn games at once, counted game by game (a flight draws up to four).
A sped-up job is never started beside more fights than the machine's trust record for
that speed says it was judged with, unless it is pinned there: such runs would count for
nothing.
While a root's drive has less than `min_free_lab_gb` free (`min_free_disk_gb` if unsaid),
the worker takes no new flight or session and says so; what flies ends as planned.

Server telemetry over 1 GB does not travel with a recording: it is moved, never cut, to
`held/<job>` on the drive the flight was recorded on. It counts in what a flight of that kind
takes there, `farm.py status` says how much each machine holds, and nothing ever clears it:
that is for somebody to move or keep.

`caps.json` in the scheduler's folder, `{"NAME": {"undrawn": 1, "drawn": 2}}`, holds a
machine to fewer flights at once without touching it; it is read at every poll.

`slots` is read again while the worker runs: raise or lower it in `worker.json` and no
restart is needed. Not from or to 0: that takes a restart. An undrawn fight at speed counts as three; a machine with fewer seats than that
takes one when nothing else flies on it, and nothing beside it. What flies with more beside
it than the machine was qualified with is marked as not from a trusted machine. When the
machine is then judged good with more, `farm.py release NAME --state S` (`--dry-run`
first) trusts what flew below that count, run by run, where its halts are within the limit.

## The queue's files

The scheduler keeps the queue in two files in its folder. `queue.json` holds what is queued,
flying or ended within the last hour, and is written within ten seconds of a change (what is
handed in or ordered, at once). `ended.jsonl` holds the settled jobs, one a line, appended to
and never rewritten; in it the later line of a job counts, and `queue.json` over both. Read
the two together with `wire.read_queue(S)`. A scheduler older than this reads `queue.json`
alone and would not know the settled jobs.

## A server reached over ssh

No port is opened and no firewall rule made: the scheduler stays on 127.0.0.1 and this PC
opens a tunnel, so that a worker on the server asks its own 127.0.0.1.

    python tools/farm/farm.py kit NAME --server --address 127.0.0.1 --out DIR --state S
    python tools/farm/farm.py tunnel SERVER [SERVER ...] --state S     # keeps them open

A tunnel that drops is opened again by itself, after a minute at most. After a gap in the
line the server may still hold the dead session, and with it the port: ssh then ends saying
the remote port forwarding failed, again and again. End that session on the server (it is
your own user's `sshd` process with nothing running under it); what flew there goes on, as
long as nobody else has been given its jobs meanwhile.

The games draw nothing and need no card. Without a logged-on user they run in a window
station nobody sees; on this PC eight fights at once in such a station all flew. A server
without a sound device or with less desktop memory has not been tried.

A machine that joined gets only jobs addressed to it (`--machine`, `qualify`) until
`qualify` has trusted it for that speed, or drawn. What
it qualified for is in `trust/` in the scheduler's folder and ends when a machine of its
name is paired anew.

## Drawn fights on a machine somebody uses

A drawn fight needs a desktop, which the worker of a server does not have. A second worker
runs in a user's logged-on session, with that user's ordinary rights, and takes drawn jobs
only while the session is there and unlocked. No jobs on battery, for either worker.

    python tools/farm/farm.py kit NAME-drawn --server --drawn 2 --slots 0 --idle-minutes 5 \
        --first-lab 60 --address 127.0.0.1 --out DIR --state S

then, on the machine, in an administrator's PowerShell, with `tools/farm/desktop.ps1`:

    .\desktop.ps1 -Kit join-NAME-drawn.cmd -User SOMEBODY      # joins and makes the task
    .\desktop.ps1 -Remove

With `--show 1` the windows are up, side by side, for somebody to watch, and the screen
saver stays away while the worker runs, except on battery: behind a screen saver no game
starts its 3D graphics, and one that asks for a password ends the drawn fights. With `--idle-minutes 0` a
fight starts whether or not somebody uses the machine.

It has its own folder (`C:\openbc-farm-drawn`) with its own copy of the game. The two
workers do not know of each other's fights: give the headless one fewer slots. Not yet
tried on a machine.

`qualify` first holds the programs and the game copy against the reference runs (scene,
pilot, helper, the game's scripts and executables): where they differ, nothing is flown.
Runs that cannot be compared leave the machine's trust as it was.

## What comes back from every machine

Besides the recordings, each worker sends its `worker.log` as it grows and a reading of the
machine's load every 15 s while fights run, once a minute otherwise. They are in the
scheduler's `machines/NAME/`: `worker.log` and `load.tsv`, each with one older file kept
beyond 20 MB. The time of a reading is the scheduler's, since machines' clocks differ.

`load.tsv` has: time, processor % of the whole machine, memory free (MB), how busy the drive
of the worker's folder is (Linux: the busiest disk), graphics card load and clocks where
`nvidia-smi` is there, the fights of that worker in the air by kind and speed, and the cores
each game process used. In a container these are what its `/proc` shows, and the game
processes only those inside it. A blank is a figure the machine does not give. Two workers
on one machine each report the whole machine.

`run.json` of each try says how many fights flew beside it on its worker (`fights beside`),
and, drawn or not, the pictures a second and the longest halt from the `.frames` files.

```
python tools/farm/farm.py report --state S --since 24h [--out FOLDER]
```

writes `report.txt`, `fights.tsv`, `halts.tsv` and `load.tsv`, with farm names only: no
addresses, computer or account names, paths or keys. The scheduler also writes
`fleet.html` in its folder once a minute, for a board on this PC.

When a game stalls and the figures do not say why, `tools/farm/stall_stack.py`, run on that
machine with the worker's Python while it happens, prints where each game's first thread is
waiting (`module!export+offset`). It only reads, pausing the thread for a moment.

## The campaign: one long session on every host

Beside its fights each worker (except one for drawn fights only) can fly one campaign
session, 3 hours long, by `tools/campaign_session.py` of a pinned build. It takes no
slot, no queue holds it up, and it has labs 90 and 91 and port 22690 to itself.

```
python tools/farm/farm.py campaign build --state S --bin BIN --build NAME --out RECORDS
python tools/farm/farm.py campaign start HOST... --state S
python tools/farm/farm.py campaign stop HOST... --state S [--now]
python tools/farm/farm.py campaign status --state S
```

`build` pins the programs (with `data/` and `manifests/`), the tools of this worktree (or of
the one `--tools DIR` names) and the
game copy; a running session keeps what it began with, the next takes the new one. A host that
was given a build of its own with `campaign keep` stays on it until `campaign build` names
that host. The next
session of a host starts by itself; its number counts up per host, and the session works out
its own length and server from host and number. A break in the line does not end a session.
A worker stopped or restarted ends its session as broken off and sends home what there is;
it is not flown again. A session that broke off within ten minutes makes its host wait a
quarter of an hour. None starts while the records' disk has under 100 GB free. An untrusted
host flies too; its `session.json` says `machine trusted: false`.

A worker's `campaign` setting in `worker.json` (0 or 1) turns the lane off or on there.

Trust also holds only for the game copy the qualifying fights used, and for as many fights
at once as most of them had: a fight flown with more beside it says `machine trusted: false`.

The report counts usable pairs (a fight on both servers, both to the end) and their rate,
and keeps apart the jobs that were never flown for how they were handed in, as when a
scene changed while they waited.

Each try is given a port that is free then: the seat's own (22600 + its number) or a spare
from 22700-22799. Proton's `wineserver` can keep the socket of a game that was cut off until
the container ends; `worker.log` says which ports are held. The campaign takes 22690 or the
next free one up to 22699.

## Orders while it runs

```
python tools/farm/farm.py pause HOST... --state S [--why TEXT]    nothing new; what flies ends
python tools/farm/farm.py resume HOST... --state S
python tools/farm/farm.py priority OWNER|MARK|NAME-START N --state S    queued jobs; higher first
python tools/farm/farm.py again ID --state S                      a finished fight once more
```

Each leaves a file in the scheduler's `inbox/` (`*.pause` `{"machine","on","why"}`,
`*.priority` `{"what","priority"}`, `*.again` `{"id"}`), so another program may write them
too. One that cannot be read or names nothing stays there as `.bad`. `status.json` says for
each machine `waits`: why it has nothing more to do, empty when nothing keeps it.

## A Linux server

The games run under Proton (GE-Proton in Valve's runtime container), as an ordinary user
who may use docker, without any rights in the container. Carry the join file and
`tools/farm/linux.sh` there, keep the tunnel up, then

    ./linux.sh install join-NAME.cmd     # fetches Proton and the image, joins, starts
    ./linux.sh status | stop | start
    ./linux.sh remove [--image]          # everything it put there

The prefix is told to use no graphics and no sound driver. The container shares the
server's network; the games are held to 127.0.0.1 by `openbc-clock.dll`. Docker starts the
worker again after a reboot, unless it was stopped. A server is trusted like any other
machine: after `qualify`.

## One copy of the game

A worker keeps the game once, in its cache; each fight's lab links the files the game never
writes and copies the rest (measured here: 18 labs, 28.9 GB as listed, 510 MB not linked,
about 28 MB a seat). Cached files are unwritable, and are read again against their hashes
at start and every `check_hours` while nothing flies; one that changed is fetched again. A
disk without hard links is refused. Recordings are removed once the scheduler has them; a
worker takes no more jobs while more than `max_results_gb` wait.

**A drawn machine whose original server runs too fast.** Such a machine is given drawn
runs of the original only when their tools can hold the server; what else is filed for it
waits, and `farm.py` says why. `"server_pictures": 60` in
`worker.json` has the original's server alone draw into nothing at 60 pictures a second in
the machine's drawn flights (the worker reads it when it starts). On one laptop the server
ran at 1,200 to 3,500 and shields often read high; held to 60 they did not. A flight's
`run.json` says what was asked (`host pictures asked`) and what the server ran at
(`pictures`, `server`); any drawn flight above 517 does not count and is flown again. The
link was observed, not forced: the stand-in that holds a pace cannot run faster than about
510. A qualifying run that stays above 517 in every try leaves the
machine unjudged, its trust as it was.

## This PC as a worker

    python tools/farm/farm.py local --state S --dir W --gate <shared folder>
    python tools/farm/farm.py work --dir W

It takes its fights' slots from the lab's shared ones (`--gate`), so runs started directly
and farm runs count against the same limit. Its labs are 40 to 59 (ports 22640-22659,
links 23140-23159).

Run the scheduler and worker of this PC from a committed copy, not from a worktree
somebody edits, and do not restart them while jobs fly:

    git archive <commit> tools/farm | tar -x -C B:/openbc/farm/run/<commit>

A job may leave out any field added after the first ones; the scheduler fills it in. A
job it refuses is in the queue as `failed`, with why.

## Flying as with pool.py

    python tools/farm/farm.py lists --state S <shared folder>          # once
    FARM=S FARM_OWNER=WHO OUT=... BIN=... BUILD=... python tools/farm/farm.py pool TAG LABS n:scene:server ...

`FARM_OWNER` is whose jobs they are, and `pool` does not start without it: the session's
short word, one of `m0`, `combat`, `headless`, `life`, `world`, `eng`, `ladder`,
`messages`, `sweeps`, `ops`. The board shows it, and the queue is shared out by it.

The same environment and words as the shared `pool.py` (`LABS` is ignored), `DRAW` and
`LINK` among them, the same folder names; a stock and ours run of one `n` and scene are
flown on one machine. A scene not listed as the same undrawn is flown drawn, on a machine
whose `worker.json` has `drawn` above 0 (`farm.py local --drawn 7` on this PC). `submit`
takes `--drawn` and `--link "40 90 --lose 3"`, and `qualify --drawn` trusts a machine for
drawn runs. The other runners (`stock_leave`, `seats`, `files`, `queries`, `roster`,
the campaign, long runs) are not farm jobs yet.

Jobs are handed out the most urgent first (`--priority`, `FARM_PRIORITY`), then to the
owner who has fewest flying, then the oldest. `farm.py cancel WHAT --state S` calls off an
owner's jobs or those whose folder names begin so. `status.json` in `S` has the machines
and the queue.

## Flying on it

    python tools/farm/farm.py submit --state S --bin BIN --out OUT --build "abc123 (name)" \
        --lists <shared folder> --wait TAG 1:controls:stock 1:controls:ours
    python tools/farm/farm.py status --state S

A queued job that no joined machine will take says why: `submit` and `pool` warn of it,
`status` counts such jobs by owner and reason, and mission control shows them.
The warning comes only while the scheduler runs; with none, look at `status` after one has
started. `--system
Windows-10` (`FARM_SYSTEM` for `pool`) keeps jobs to machines whose system begins so
(`Windows-11`, `Windows-2022Server`, `Linux`), for runs that are only compared with
originals of the same kind.

`n:scene:server[:other]` and the folder names are those of the shared `pool.py`, so the
same grading works on them. `--lists` holds a submission to the scenes listed as the same
undrawn (`undrawn-scenes`) and their speeds (`speed-scenes`). `--machine NAME` gives the
jobs to one machine. The programs in `BIN` and the runner of this worktree are sent along
by hash, so every machine flies the same. Only `stock_controls.py` scenes go to the farm.

A recording that cannot be handed over stays in the worker's `results` folder and goes
later, also after either side was started again.

A machine whose clock is off is told the scheduler's time, in a signed answer, and allows
for it; its window says by how much. A scheduler just started answers nothing for its first
few seconds, so that a request seen before cannot be played to it again. The worker keeps the programs and tools of the last
three submissions and drops older ones.

A flight that did not fly (exit 1) or counts neither way at speed (exit 3) is flown again,
up to three tries, each kept in its own folder (`-again1`, `-again2`). A try that fails
after an hour or more is not flown again. No flight is given out, and no recording taken,
while a drive that records go to has under 25 GB free. Without `--lists`
any scene and a speed up to 4 may be submitted, for proving one.

A job whose pilot (`tools/stock_pilot/Local.py`) is not the one the references were flown
with is refused: its runs could not be held against them. One that is meant to try a new
pilot says so, `--new-pilot` or `OPENBC_NEW_PILOT=1`, and its runs belong in no table.

`run.json` of each run gets `machine`, `machine info` (system, processors, memory, disk,
days up) and `machine trusted`.

## Where a game's clock begins

Every game's clock begins at 60000 ms, so games draw much the same random numbers, lab
clients' connect keys among them. A file `data/start.draw` among the programs has each
game started at a place of its own, from 60000 to 600000 ms, and run.json keeps them under
`game start ms`; written into that file, that record repeats a run. `OPENBC_GAME_START`
names one start for every game. The helper (`openbc-clock.dll`) has to be of a commit
that knows the variable. `renew.py --starts mates` flies those scenes so.

## Fights of bots only

Our server and `openbc-bot --mind`, no game client. Such a job needs no copy of the game,
no screen and no game seat, and no trust: every machine takes it that our programs run on,
two at once unless its `worker.json` says `"bots"` otherwise.

    python tools/farm/farm.py bots --state S --bin PROGRAMS --out FOLDER TAG --seeds 1-12
        [--against OTHER_PROGRAMS] [--count 4] [--ships galaxy,warbird,sovereign,vorcha]
        [--seconds 170] [--owner NAME] [--priority N] [--wait]

The server reads the manifest and data of the worktree that hands the job in. With
`--against` every seed is flown with both builds on one machine. Each fight's folder gets
`server.log`, `bot.log` and `run.json`. There is no way to pass other words to the server
or the bots: a job is data.

A scene whose third player joins while the second is still there is flown like any other:
the worker makes a second lab for the seat, and the runner is given it as `--third`.

## A new machine is not yet trusted

Its results count only after it has flown known scenes with the known verdicts on both
servers, and those of this PC's original:

    python tools/farm/farm.py qualify KITCHEN --state S --bin BIN --out OUT --reference RUNS

It flies `controls`, `deaths` and `ram` twelve times on each server on that machine. The twelve
of one scene and server are held together against all runs of the original in `RUNS`
(folders `*-controls-stock-*` and so on, same programs and runner, flown on this PC at
speed 1; give `--reference` more than once for several folders), as
`tools/group_judge.py` does. It needs 30 such runs of each scene, from 3 sittings, not counting any that
halted past its scene's limit. Nothing is flown again. `DIFFERENT` (printed as `NEEDS AN ORIGINAL FROM THE SAME MACHINE`, as this PC's originals are all there are), or fewer than twelve runs
that can be judged, is not trusted.

Trust is per machine and per speed: `--speed 4` qualifies it for jobs at speed 4 and says
nothing about speed 1, and the other way round. `machine trusted` in `run.json` goes by
the job's speed. Qualify again after its Windows or hardware changes.

## Who is let in, and what a worker will do

- Workers only call out. The scheduler listens on one address, a private one, and drops
  anything from outside `127/8`, `10/8`, `172.16/12` and `192.168/16`. No router changes.
- Every request and every answer is signed (HMAC-SHA256) with the machine's own key, with
  a time and a number used once. Nothing is encrypted: somebody listening on the house's
  network can see the game files and recordings go by, not forge them.
- The scheduler looks at the signature, the time and, for a recording, whose job it is
  before it reads what was sent, and reads two recordings at once at most.
- Unsigned: only the download of Python and the farm's code, while a pairing is open, and
  the pairing itself, which proves the join file's secret without sending it.
- The lasting key is made from that secret and a number from each side. A copy of the join
  file kept after use, together with a recording of the pairing from the network, would
  give the key: delete the copies.
- A job is data: scene, server, speed, hashes. The worker builds the command itself and
  runs only our runner. But the runner and programs come from the scheduler, so **whoever
  controls the scheduler's PC, or holds a worker's key, can run programs on that worker.**
  `farm.py forget NAME --state S` ends a key.
- Games run on the worker's loopback with `--no-master`; every game copy's master server
  file is written as `127.0.0.1` by the worker itself.
- The game files go only to machines the owner pairs. They are never in the repository.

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

- 18 fights handed in with `farm.py pool` to this PC's local worker, among other sessions' fights in
  the shared slots: all flew, 18 of 18 `MATCHED`, longest halt 362 ms.

**Not tried:** a second PC at all; a PC without the game ever installed (the game should
need no registry key, since on this PC its key holds no values and it uses its own folder);
a PC with nobody logged in; the pause while somebody uses the machine; speed above 1 on
the farm; the real network between two PCs; the firewall rule; a virus scanner.
