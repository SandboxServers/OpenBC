# Stock parity validation

How we prove that OpenBC's dedicated server plays like the original one: a list of
checks, a record of every experiment, and the rules for calling something a match.

Astra drew up the campaign on 27 December 2026 (292 checks); six checks of systems
acting together were added when it came into the repo.

**[Where it stands](STATUS.md)** | **[Every check](CHECKLIST.md)** | **[Each check and its proof](pages/README.md)**

## Files

| File | What it is |
|---|---|
| [checks.csv](checks.csv) | The checks: what to do, what to expect, how each stands, and why; how far a difference it showed has got |
| [runs.csv](runs.csv) | One line for each experiment and check: builds, setup, result, evidence |
| [repeat.md](repeat.md) | How to repeat the matched checks that no scene covers |
| [audits.md](audits.md) | The four source audits, and when they and a closed check open again |
| [stock-scatter.md](stock-scatter.md) | How much the original varies against itself |
| [m2-open-checks.md](m2-open-checks.md) | The scenes and limits of M2's last four open checks, set before flying |
| [source-index.csv](source-index.csv) | 1,598 functions of the reference, to find behaviour that no check covers |
| [stock-menus.md](stock-menus.md) | Every option of the original's menus, and ours |
| [original-defects.md](original-defects.md) | Defects of the original that touch online play, and what we do |
| [deliberate-differences.md](deliberate-differences.md) | What we do differently on purpose, who decided it and why; what is still open |
| [STATUS.md](STATUS.md), [CHECKLIST.md](CHECKLIST.md) | Written from the two tables; never edited by hand |
| [pages/](pages/README.md), `standing.csv` | A page per check, written by `validation.py report`; `validation.py standing` takes the snapshot of what still holds; never edited by hand |

After a change to a table:

```
python tools/validation.py report     # write the two pages
python tools/validation.py check      # are the records sound and the pages current?
```

The reference is [STBC-DECOMP](https://github.com/Belorisa/STBC-DECOMP) at `778bb71`.
`ref` in checks.csv, and `file` and `line` in source-index.csv, are places in its
`src/game/`. It is read to learn behaviour; no code is taken from it.

## Working on a check

1. Set it to `In progress` and say in `evidence` what is known. Say in `summary`, in one
   plain sentence or two, what was found and what is still open, for a reader who does not
   know the project: no check ids, file or folder names, at most 200 letters. Every check
   that is not `Open` needs one. Keep `evidence` as full as before.
2. Run it on both servers, with the lab scenes (`tools/stock_controls.py`), staged fights
   or a replay. See [staged-fights.md](../guides/staged-fights.md).
3. Add a line to runs.csv for each pair of runs, whatever came out, and for each variant.
   From 2026-12-29 `openbc_build` names the commit flown with (`none` for a run of the
   original alone), so commit before flying.
   Always fill in the builds, `mission`, `system` (the map, on both servers) and `ships`;
   `pair` and, from its `run.json`, `scene`, `data`, `pilot`, `helper` and `records`.
   `reference_build` and `client_build` name the original server and client, with the
   digests `run.json` has of them. Without a scene `inputs`, `expected` and `tolerance`
   are filled in by hand.
   `screen` says whether the games drew their screens (`no_draw` in `run.json`): `drawn`,
   `undrawn`, or `none` where no game had one; from 2026-12-30 a matching run has to say.
   **A run flown undrawn closes a check only for a scene named in
   [proven-undrawn.txt](proven-undrawn.txt)**, so a run of no scene closes none undrawn.
   To join a branch, merge it with `git merge --no-ff --no-commit`, then run
   `python tools/validation_join.py`: it merges `runs.csv` by row, `checks.csv` by check and
   column and `scenes.json` by scene, and names what both sides changed.
   After joining branches, `python tools/validation.py screen` brings older rows to the new
   form, fills what the flights' records say, names the rest and takes over the lab's list
   of proven scenes.
4. Set the status, run the two commands, and commit the tables together with the fix.

| Status | Meaning |
|---|---|
| Open | Nobody has looked yet |
| In progress | Part of it is known, or being worked on |
| Matched | At least three pairs of runs, alike in variant, builds and setup, agree with the original, and no such pair differs |
| Proven | Shown another way, which [closures.csv](closures.csv) says (see below) |
| Different | A confirmed difference. It gets a GitHub issue |
| Inconclusive | Tried, and the evidence does not settle it |
| Excluded | Shown to be out of reach in dedicated multiplayer |
| Deviation | Different on purpose. Never counts as a match |

Not everything needs paired games. Behaviour of the original does. What a message holds and
who gets it is proven by `packets`, tools and rules of our own by a `test` that fails when
the thing is broken, menus and looks by `hand`, what varies by `statistics` over runs, an
inventory by an `audit`. Such a check is `Proven` and has its way and proof in
closures.csv; a wanted difference is a decision, `Deviation`. That a message occurs, that it
reaches the right players and that it does the same there are three claims; say which is shown.

### What has to be the same in the runs

`stock_controls.py --compare` judges from each `run.json`:

| Field | |
|---|---|
| `scene`, `pilot`, `helper`, `client_scripts`, `reference_build`, `client_build` | the same in every run, and there: two runs that lack it do not agree |
| `other`, `link`, `speed` | the same in every run |
| `locale`, `minimized` | may differ, and is named with the verdict |
| the original's random seed | not known and not judged; chance is what the repeats are for |

A recording from before the scripts' digest was kept (`records` 2 and less) is still graded,
and the verdict says that nothing shows the scripts were the same. It cannot be spread with
(`--scatter`) a newer one.

A scene that lowers shields by the alert level, or that tows, flies on Windows 11, or makes
the switch twice: on Windows 10 the original often keeps a ship's first switch to itself
([original-defects.md](original-defects.md)).

## Rules of the original

A check says what to prove. A rule says one thing the original decides, with its
boundary, that our side has to get right: "a new phaser beam starts only within 700
units". One function can hold several. Each stream of work writes its own file,
`rules/<stream>.csv`, and no other, so branches do not collide. Add only rules somebody
has read in the source; never make rows in bulk from the index.

The first line is `# reference: COMMIT`, the reference the file was last read at.

| Column | What it holds |
|---|---|
| `id` | `<stream>-short-name`, never renumbered |
| `priority` | empty, or `high` |
| `source` | `Class::Function`, `Class::constant` or a macro's name, more than one with `;` |
| `digest` | `validation.py digest REF source`, so a change to that text is noticed |
| `rule` | one sentence with the boundary |
| `check` | check IDs it belongs to, or empty |
| `there` | `yes`, `partly`, `no`, or `not-ours` (the client decides it; `note` says what shows that) |
| `ours` | `file:function`, when there or partly |
| `decides` | `same`, `differs`, `unread`; empty only for `not-ours` |
| `proof` | for `same`: a test under tests/ that computes both sides of the boundary, or `compared: ...` |
| `flown` | `no`, `original`, `ours`, `both` |
| `runs` | the runs.csv run IDs, or proven checks, that show it |
| `agrees` | empty, `yes`, `no`, `unclear`: flown on both does not say they matched |
| `register` | for a difference on purpose, its entry in the register of those; `decides` stays `differs`, so nobody "repairs" it |
| `note` | |

`check` holds the files to this. `python tools/validation.py stale REF`, where the
reference folder REF is at hand, lists the rules whose source has changed since their
digest was taken. STATUS.md counts the rules of each stream and lists the high-priority
ones that are not there, differ or are unread. None of these counts is a share done.

## Differences

A difference is told of as what it is now. The column `finding` of checks.csv, with the
build in `build`:

| Finding | Meaning | Check's status |
|---|---|---|
| `seen` | Seen with that build (or read from its code, then the text says so); not fixed | `Different`, or `In progress` if only part of it |
| `fixed` | Fix in place with that build and covered by our own tests; not held against the original | `In progress` |
| `checked` | Held against the original with that build in repeated pairs | `In progress` until the whole check is done, then `Matched` |

The text says what was wrong in the past tense once it is fixed, and what is still to do.

## The reference pilot

**2 January 2027:** nine closed checks wait for a pilot's proof (their text says which pilot); forensics is proving
`347f5f79d2a5`, `2422efa5d481` and `734562615f8c`; CLOAK-08, END-16 and POWER-02 are flown anew. The proofs are in
[pilot-proofs.md](pilot-proofs.md). A second reading of a closure also names the pilot's digest and where its proof is.

**Lost lines:** a run whose record has a gap in its line numbers inside a judged step does not count (2 January 2027).

The pilot and clock helper that originals are flown with change only after a proof against
the originals on disk. 29 Dec: pilot `2c7f5ce82c46` with helper `e14a807ebcf1`, 3 originals
each of deaths, ram, repairs and cloaks, all 12 matched those of `d4bc5c6c4127`. **What that
leaves open: with 3 runs a scene, a difference that shows in fewer than about 42 % of games
could have been missed**, and nothing was tried outside those four scenes. A helper's mark
differs from one build to the next, so runs that are to be held against each other are flown
with the same built files.

## A person in the pilot's place (LAB-04)

Three runs with the pilot, then one with a person at Alpha's window, all on the original
server, not minimized and shortly after a restart of the PC:

```
python tools/stock_controls.py LAB --scene manual --server stock --launcher openbc-play.exe --manual --out m1
python tools/stock_controls.py LAB --scene manual --server stock --launcher openbc-play.exe --out p1
python tools/stock_controls.py LAB --scene manual --server stock --launcher openbc-play.exe --out p2
python tools/stock_controls.py LAB --scene manual --server stock --launcher openbc-play.exe --out p3
python tools/stock_controls.py --compare p1 m1 --scatter p2 p3 --calibrate
```

The first takes `--manual`: the terminal says what to do and when, the person does it as
they usually would. Without `--launcher` the last part, the clock helper's influence, can
be tried the same way. `run_timing.py` does not apply to this scene.

## What counts as evidence

In order of weight:

1. The original dedicated server and clients, doing the same thing repeatedly.
2. The reference source, on the path a dedicated multiplayer game takes.
3. Existing measurements and recorded games.
4. What OpenBC assumes.

- A test of our own that passes shows that we do what we meant to, not that the original
  does it. It keeps a check at `In progress`.
- Run the original against itself first: its own scatter sets the tolerance.
  `stock_controls.py --compare ORIGINAL OURS --scatter ORIGINAL2 ORIGINAL3` does that.
  What each scene does, must bring about and may differ by is in [scenes.json](scenes.json),
  and for newer scenes in a file each, `scenes/<name>.json`, holding the list of its versions.
  A new scene gets such a file, so that two branches do not collide; `check` reports a name
  that is in both.
  `make test-lab` tests the tools themselves.
- The event has to have happened. Two runs in which nothing was hit, nobody died or the
  round never ended prove nothing, however alike they are.
- Compare how a fight goes, not only how it ends: errors can cancel each other out.
- After the first difference the two worlds drift apart; stop grading there.
- Results count for the build they were made with. Repeat them when something they
  depend on changes.

What `stock_controls.py --compare` holds a pair to, and what it says:

- `NO COMPARISON`: a run that did not finish, or runs that are not of the same scene,
  pilot, clock helper, kind of other player, slow link, or original server and client.
- `INCONCLUSIVE`: something a step needs is not there, for one ship on one screen: its
  position at every step, and its settings, hull, shields or whether it is dead where the
  scene looks at them. A ship's row older than 5 s counts as not there, as does one of
  another player's ship. Also when the original's own runs do not agree. One exception:
  where a step of a scene names its points as falling in groups (the original scores one
  and the same kill in one of two ways, END-13), being like a run of any group will do
  once every group was seen in two runs of the original. The last line counts them.
- A ship's hull, shields and systems count at a step only when no game reads somebody
  firing phasers at it: under fire the value says when it was read. A shooter that names no
  target counts as firing at every other ship. They are held only against runs of the
  original that show the same life of the ship, dead or alive alike. A ship that was never
  read with nobody firing at it makes the run `INCONCLUSIVE`. Pulse weapons are not in what
  a screen tells of a ship, so their fire is not seen by this. Scenes that order pulse
  fire and read a ship's condition, where a difference may still be the moment of reading:
  `boprear`, `controls`, `decloaks`, `evening`, `ffa3`, `holdthrough`, `hull`, `mates`,
  `nolock`, `rammed`, `roster3`, `shots2`, `shots3`, `sovrear`, `stopone`, `teams`,
  `teamshits`, `volley`, `wholeround` (and `sides`, if its Bird of Prey fires).
- A part or a hull hurt in ours and not in the original it pairs with, or the other way
  round, is another fight and makes the pair `INCONCLUSIVE` for that ship, but only where
  another run of the original went ours' way. How often each side goes which way is not
  answered by pairs: that takes a count over many runs.
- Where a scene's result hangs on whether a game sent a message, ours is held only against
  originals that did the same. If the original it is paired with did not, the comparison
  says so: that verdict is ours against the other originals and is not recorded as the
  pair's.
- `DIFFERENT`: besides events and numbers, a ship that is not where the original had it
  (3 units at rest, about 7 under way). Two screens agreeing with each other is not enough.
- The last line says `assisted` when the pilot had the original's host step over errors
  of its scripts, and `older recording` when the age of the rows was not recorded. Such a
  recording can still show a difference, but cannot close a check.

A check is done only when all of this has been looked at, where it applies:

- **Everybody's view:** who did it, who it was done to, somebody uninvolved, and
  somebody who joins later.
- **Limits:** just below, at and just above each threshold, and one case in which nothing
  should happen.
- **Interruption:** for anything that lasts, stop it halfway and start it again.
- **Messages:** direction, who gets them, order, contents and effect.
- **Exact things exactly:** a kill, a seat or a team has no tolerance. Only measured
  numbers have one, and at least three pairs of runs set it.

Recordings stay outside the repo, since they are large. `lab:` in `evidence` is a folder
below `build-win/` on the lab PC.

## Milestones

| | Goal | Done when |
|---|---|---|
| M0 | Trust the laboratory | Known differences are found, and missing evidence cannot pass |
| M1 | Host compatibility | Original clients find, join, leave and rejoin reliably |
| M2 | World consistency | Everybody in a game sees the same world |
| M3 | Ship simulation | Engineering, sensors, shields and cloaks do what the player sets |
| M4 | Combat simulation | Controlled fights come out alike within the measured scatter |
| M5 | Multiplayer completeness | Every mode, map and round, to the end and into the next |
| M6 | Release qualification | Load, long runs, bad networks and whole matches; no unexplained difference |

M0 comes first. After that they can overlap wherever one does not need another.

The order of work: the laboratory first, then one ordinary match on both servers
(RUN-01) before splitting up by system. Before that match come the stricter comparison
(LAB-07, LAB-08) and the differences known by 2026-12-27. Then hosting to views, combat, the ends of
rounds, the inventories of ships and messages, long runs, and the rest of RUN. The
audits come at the beginning and again at the end.

## Finding what no check covers

- List the original's menus and what they allow first. Each mode on each map, from being
  found to the next round; each ship with each of its weapons and ammunition.
- Every role (shooter, target, bystander) with joining, leaving, dying and coming back.
- Together: cloak, a guided shot and a late joiner; damage, repair and loss of power; a
  seat given on while its projectile flies; the end of a round with a kill and a join.
- Pairs of the remaining options are enough, but never to skip a rule of its own.
- [source-index.csv](source-index.csv) is a list made by a machine: functions can share a
  name, and `related` only suggests where to look. Follow what a function calls, and add
  a check for behaviour that has none.
- RX checks come from the original's two dispatchers and TX checks from our own table of
  messages. They overlap on purpose, and names need not correspond one to one.
- Something that only happens on a player's screen still gets its effect on the server
  written down before it is `Excluded`. `Excluded` always names its proof.
- Say which combinations were tested, never what percentage of the game.

## When we may claim stock parity

- [ ] Every check that applies has evidence, and no mandatory difference is unexplained
- [ ] Every available mode runs to its end, twice in a row, without help
- [ ] Every flyable ship, weapon, ammunition and system has been exercised
- [ ] Every message has been accounted for
- [ ] Late joiners end up in the same world as everybody else
- [ ] Full servers survive bad networks and long sessions
- [ ] Deviations and exclusions are written down
- [ ] Regression tests pass on Windows, Linux and macOS

## Three kinds of behaviour

Kept apart, so that one never hides in another:

- **Original.** What the checks measure.
- **Running unattended.** Improvements for a host without an operator, each with a switch
  or a reason: the next round starts by itself (`--restart-after 0` turns that off), and
  an empty server stays open.
- **Mods.** Only with content that asks for it.

## Who decides what

A first draft from what we know so far. The checks named should confirm it.

| Mechanic | Starts with | Decided by | How others learn of it | After a loss | Checks |
|---|---|---|---|---|---|
| Movement | The pilot's game | The pilot's game; the server flies a copy that shots hit | State updates | A whole position every second | MOTION, VIEW |
| Firing | The shooter's game | The shooter's game | Start, stop and torpedo messages, passed on | Reliable messages | FIRE, BEAM, ORD |
| Hits | The server's copy of the ships | The server | Health in state updates | Health comes round again | DAMAGE, SHIELD |
| Collisions | The game of each ship that touches | The server, from the reports | Health in state updates | Reports are reliable | CONTACT |
| Cloak | The pilot's game | The pilot's game; the server follows | State updates | Open: does everybody recover from a lost one? | CLOAK, VIEW-06 |
| Power | The pilot's sliders | The server keeps the batteries; the pilot's game decides what empty means | Health in state updates | Health comes round again | POWER |
| Repair | The server; the pilot orders the queue | The server | Health, and events for the list | Health comes round again | REPAIR |
| Death | The server | The server | Explosion event, then the score | Reliable messages | END |
| Score | The server | The server | Score messages | Newcomers get every score | END, MODE |

## GitHub

- The tables here are the record. They change in the same commit as the code, and work
  without a network.
- An issue is for something somebody has to do: a confirmed difference, or a decision.
  Its number goes in the `issue` column. Checks that are only open do not get one.

## Keeping the flights behind a result

The telemetry store thins old flights. When a check is closed, list its flights and have them
marked to keep, each with its telemetry file on disk:

    python tools/flights_behind.py <recording folders> --queue <farm queue.json> --case ID --out list.csv
