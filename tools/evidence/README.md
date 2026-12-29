# Evidence

How sure are we, of what, on which build? Standard library Python; reads git, the records
of docs/validation and the recordings. The reports write only their own files in
`~/.openbc/evidence` and the file named with `--json`; `judge` also writes
`compared-renewal.txt` into each run it judges and appends to the shared `renewals.tsv`.

    python tools/evidence holds [--target REF] [--records REF] [CHECK...]

says for each closed check, each difference and each fix whether it still holds on the
target, which commits made it old, and which flights would renew it, counting the runs that
are on disk already. In mission control it is the tab "Still true?" (`view.py`).

| State | Meaning |
|---|---|
| holds | nothing the result rests on differs from the build it was flown with |
| ground | only code every game runs through, or every flight needs, differs |
| old | code in an area the check judges differs. Not wrong: not confirmed on this build |
| unknown | the record names no build that can be told |

## Many originals, many runs of ours

A run of ours is held against every like original on disk. Each run can pass while ours as a
whole lie elsewhere than the original: where 12 originals or more are like it, the `note`
column of `renewals.tsv` names the numbers in which all runs of ours of the round lie at one
end of them (by chance about one reading in thirty; no verdict). Where 12 runs of ours of
builds as good as the renewed one are on file, `judge` also runs `set_judge.py` over both
sets, prints its word and keeps what it said in `set-SCENE.txt` beside the runs.

## How fine a match can see

A match by n pairs of runs has seen n games. A difference that shows in a share p of games
is in at least one of them with probability 1-(1-p)^n; the share that this makes 4 in 5 is
printed with each match (3 pairs: 42 %, 12 pairs: 13 %). Above 25 % the page calls it
coarse. It is an upper bound on what was seen: it says nothing of what the grader does not
read, or of a shift inside a tolerance.

## How much the original varies

    python tools/evidence scatter [--target REF] [--json FILE]

For every scene with 12 runs of the original or more, how many runs have a value the
grader reads that lies outside everything the other runs of the original showed (beyond the
scene's tolerance): ours against the original, and the original against itself; then the
original's runs at another speed, undrawn or drawn, with a bot, on another machine. It does
not see a shift inside the original's spread, mixes nothing across pilots, and gives no
verdict: that is `group_judge.py`.

The machine of a run is what its `run.json` says; for older runs it is read from the path,
against the names in `machines.txt` in the state folder (one a line, kept out of the
repository). Otherwise it is "not recorded" and no machine is compared.

## What was tried, and what the flying brought

    python tools/evidence tried [--target REF] [--json FILE]

One list says what a match would not see, the most visible to a player first. Ships, weapons fired, maps, modes, numbers of players and links, tried on both servers, on
one, or never, from the scene each recording names; long sessions are not counted yet. Per
machine: flights, failures, second tries, verdicts against several originals and runs the
records name. A machine's passport is the farm's trust file with what has changed in the
pilot and the clock since, and how its first tries went.

## How far to trust it

Telemetry that is off is left out of the comparison (`telemetry_off.py`). A test,
`tests/test_telemetry_wire.c` (not merged yet, branch work/telemetry-why), shows the same
packets off and on for the message path: join, spawns, chat, a torpedo, a dropped
explosion, leaving. It does **not** cover the main loop's ticks and what they run
(movement, combat, repair, state updates) or timing; there this rests on reading the code.

- A change is a function body, a macro or a value that differs between the two builds
  (`csource.py`). Comments, layout, moved files and the shape of a type do not count: a
  changed struct shows in the code that uses it, except where bytes are laid out from it.
- Which function belongs to which area of behaviour, and which areas a group of checks
  judges, is written by hand (`areas.py`). It is a judgment, not a measured coverage. A new
  function has to be named there, or `tests/test_evidence.py` fails.
- A ship's data counts only for results in which that ship flew, as the server's log says.
- The build is what the record says it was. That the program was built from that commit,
  with nothing else in the tree, is not shown.
