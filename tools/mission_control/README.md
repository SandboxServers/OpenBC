# Mission control

One page to watch the whole development effort and to act on it: the Claude sessions, the
test flights and their queue, the machines, the campaigns, the build lanes, the branches and
pull requests, how close we are to the original, and the decisions that wait. Python standard
library only. Why it looks as it does: [DESIGN.md](DESIGN.md).

    python tools/mission_control passcode --write FILE   # a new passcode (signs everybody out)
    python tools/mission_control serve [--port N]        # http://127.0.0.1:8791/
    python tools/mission_control once                    # read everything once, print it

On Windows, start it with `pythonw.exe -B tools/mission_control serve` if the firewall lets
`pythonw` reach the home network; its messages then go to `server.log` in the state folder.

## Configuration

`~/.openbc/mission-control.json` (or `OPENBC_MISSION_CONFIG`). It is outside the repository;
addresses and names belong in it, never in the code. Everything has a default.

| key | what | default |
|---|---|---|
| `trees` | the folder of the worktrees | beside this checkout |
| `shared` | the sessions' shared folder | `TREES/OBC-wt-lab/build-win/shared` |
| `farm` | the scheduler's folder | none: no machines shown |
| `evidence_python` | the Python for the reckoning of which closed checks still hold; it needs more memory than a 32-bit one can have | the one the board runs on |
| `farm_tools` | the `tools/farm` that starts and stops campaign sessions | none: that action is refused |
| `state` | passcode, sign-ins, history, action log | `~/.openbc/mission-control` |
| `port` | | 8791 |
| `networks` | networks that may watch besides this PC, as `192.168.1.0/24` | none |
| `campaign_hosts` | `{machine: [ssh name or null, results folder]}`: the campaign scoreboard | none: no scoreboard |
| `public_games` | a folder with `NAME.log` of the server and `NAME-bots.log` of the captains for each public game, and nothing else | none: no such scoreboard |
| `campaign_live`, `scp` | where flying sessions' logs are copied to, and the `scp` to use | state folder, the `scp` found |
| `disks` | disks whose free room is shown | the worktrees' disk |
| `telemetry` | file with the store's read-only account (`url`, `user`, `password`) | store not watched |
| `public` | `{"command": [...], "every": 10}`: the command that takes what everybody may see (below) | nothing leaves |
| `views` | `view.py` files of views not merged yet | none |
| `owner_names` | what sessions call the owner when they wait for them | `you`, `the owner` only |
| `session_folders`, `session_names` | which Claude sessions belong to the project | `OBC-wt-`, `OpenBC` |

## The page for everybody

`public.py` is a second, small server that can stand on the internet: no sign-in, no action, no way
back to this PC. The board starts the configured command and writes to its input what a viewer
without a sign-in sees at home, less the machines' systems and what waits for the owner; the other
end is `python -m mission_control.public receive --data DIR`. Battles it reads itself from the
telemetry store beside it. Nothing a session or a person wrote leaves, and no recordings.

    docker build -t openbc-mission -f mission_control/deploy/Dockerfile .      # from tools/

Run it read-only with a volume on `/data` and the store's read-only account on `/run/store.json`,
publish port 8795 on the loopback only, and put a proxy with https before it that lets through GET
and HEAD and sets `X-Client-Ip`, which the limit on requests goes by.

## What it reads

The sessions' own files under `~/.claude` (read only), the running processes, the shared
folder (slot files, build lanes, campaign, `decisions.md`, `status/<stream>.md`), the
recordings' `console.txt`, the scheduler's `status.json`, `git` and `gh pr list`, and
`docs/validation/checks.csv` from the newest pull-request branch. Every source is read on its
own clock; each panel says how old its numbers are, and a source that fails or grows old is
an alarm.

## Builds

The Builds view shows main's GitHub results, the open pull requests, the checks run on this PC and
which build of our server each machine and flight used. Checks on this PC come from `checks.tsv` in the shared folder, one line a run of
`check.sh`; only a run of all suites on a committed tree counts as a full check. Who ran it and the
lines that failed are added when a session saw the run's output. A build made by hand in a
terminal is not listed. What the telemetry store's `builds` table
holds is shown beside them.

## Progress, level by level

Goal, milestone, area, check, run, step (or file) of its recording: each opens inside the last and
says what it is. The address holds the path, `#progress/M5/<area>/END-02/<run>/step%203`, so any
level can be linked to; parts are percent-encoded. Left and right go to the one beside, Esc one out.

The words are those of `docs/validation` at the newest records (`records_refs`): what a status
means, when a milestone is done, what is known, runs, proofs, rules and when a check changed its
state. Only the areas have no description there; theirs stand in `evidence.py`. The sentence that
says why a check stands as it does is put together from those records and judges nothing itself.
Recordings are found by the names a run gives in its `evidence`; one that is not on this PC is said
to be missing. Without a sign-in everything down to the run is shown, the recordings are not.

## Adding a view

Put a `view.py` in a folder of your own, `tools/<name>/`. It is found by itself; while it is not
merged, name its path in the configuration (`"views": [...]`). The server has to be started again
after a change to Python; static files are read anew each time.

```python
ID = 'forensics'                                    # small letters; also the first part of the address
LABEL = 'Forensics'                                 # the tab
ROUTES = {'/api/forensics/list': lambda query, signed: {...}}   # a dict or list; None: 404
STATIC = {'/forensics.js': 'static/forensics.js'}   # files of your folder: js, css, svg, png
```

```js
addView('forensics', () => html, after);    // after: optional, runs when that html was put in
```

- `html()` runs with every reading, each 5 s, so it returns a string and nothing more. Fetch your
  own data once, keep it, then call `draw()`. A canvas or anything alive: leave an empty element in
  the string and fill it in `after`.
- To hand: `api(path)`, `esc()` (around everything that is not yours), `panel()`, `row()`, `fold()`,
  `brief()`, `dur()`, `age()`, `me.signed_in`. No inline scripts and nothing from outside: the
  page's policy refuses both.
- `signed` false means anybody on the home network: answer without what recordings, sessions or
  people say. Paths of this PC, and fields named as in `PRIVATE` of `web.py` (`path`, `note`,
  `lines`, `said` and others), are taken out of such answers.
- The telemetry store: the file with its read-only account is named by the environment's
  `OPENBC_TELEMETRY_STORE`, set from the configuration before views are loaded. Never hand out its content.
- Heavy sums run on their own and are kept; a route only hands out what is there.
- Written for people: one plain sentence first, then what is needed to judge it, the rest behind
  `fold()`. Show what differs, fold what is the same. Say on which build, how old, and "not known".

Addresses to link to, each part percent-encoded:

| What | Address |
|---|---|
| a check, its run, a step | `#progress/<milestone>/<area>/<check>/<run>/step%20N`, cut off at any level; `toCheck(id)` makes it |
| a session | `#sessions/<name>` |
| a machine | `#fleet/<name>` |
| a flight, step, ship or shot | `#forensics/<flight>/<step>/<ship or shot>` |

## The original games in a fight

`tools/real_games` shows the original games of a test one by one: how long each was connected and aboard,
what it saw and fired, its count of None, its longest standstill and how it ended. `"real_games": [...]` in the
configuration names folders of recordings; a `run.json` in them, or up to two folders down, is read once
and kept beside the other state. The count is the pilot's, written inside the game once a second. "Would last" is
reckoned from the last ten minutes, or from the ships lost where the count falls with nothing else, and says so. Whether shots were sent the quieter way is known only
where `run.json` has `"server args"`; for other folders `"real_games_quiet": {folder: false}` notes what the
testers said, and the page says that it is their word. On the home board only.

## Who waits for whom, findings, and what changed

The Sessions view draws `waiting for: SESSION: what` of `shared/status/<stream>.md`, one per line, SESSION
a stream or `owner`. A line in another form is listed, not guessed at. Findings are the files
`shared/findings/<date>-<session>-<short-name>.md`; one with `taken back:` stays and says why.

"Since you last looked" counts from the end of the last visit: a visit ends when nobody signed in has
touched the page for half an hour. What was closed, reopened, found, taken back, merged and solved
is taken from the validation tables' history, the findings and the page's own log.

"Still differs from the original" on the front page is the Forensics view's list: the causes with
`repeats`. A cause's `stream` (who has it) and `state` (one short sentence) are shown where that list
gives them, else "nobody named yet".

## How a flight ended

An exit code says only that the lab's program got through. `outcomes.py` reads each recording of the last day once and says whether
a game or the server crashed, a game hung, or an order found no ship, so that the scene missed what it was for. A hang is what the lab wrote
(`games hung` in run.json); in older recordings three signs have to agree. A server
of ours that refused to start is told as broke, with its reason, and not as a crash. What else a scene may have missed only the scene knows: it isn't told.

## Asked for, and did it happen?

A scene names the events that must happen at its steps. `asked.py` takes the very version a flight flew, lets the lab's own judge
(`happened()` in `stock_controls.py`) say of each whether it did, and the tests page shows both, by scene and for our server and the original
apart. A `run.json` may have a list `asked` of its own, for what no event can say, such as "the towed ship moves": entries
`{"what", "wanted", "happened", "met": true, false or null, "step"}`; then that list counts. It changes no outcome. Nothing is shown where the
version flown isn't in this tree or asks for nothing.

## Which flights everybody may see

Any server can be pointed at the telemetry store, with people on it. The public page tells of the lab's own flights
only: their names end as the farm or the scene tools write them (`telemetry.LAB`), and no program of theirs is tagged `service`.
Whatever else sends, whatever its name, is left out: of the list, of the single flights' pages, of every total and of the alarms. So
give such a server the tag `service=<name>`, and no flight's name. The words under `public.hold` hold on top of that. At home everything is shown.

## Pull requests: who waits for whom

A pull request says what it waits for in a line of its text: "Waits for: #293", "Waits for: ten pairs of flights". The Code page
and the front page show that line, below it what GitHub knows (draft, builds, conflicts, remarks not answered, a base other
than main), and which others it holds up; those that hold up most come first. One without a change for six hours is told
under "watch". The line may name people, so the public page says only which pull requests it names.

## Off on purpose

A machine paused by hand, with nothing of ours flying on it, is off on purpose: its silence is no alarm, and the pages say so in
one quiet line. Should queued flights have nowhere else to go, that is told under "watch". One lent for one piece of work must be
heard from, but owes no campaign session. The reason somebody wrote is shown after a sign-in only.

## Two branches, one function

The Code page names the branches that change the same function, before anybody merges them,
and the front page lists those in work under "watch" (`clashes.py`). It reads the commits of
the last three days that are neither in main nor in the newest `work/pr-N`. A pair is in
work when both branches are open in a folder and have changed within a day; the newest hundred of those are merged on
trial, without writing to the repository. What a commit changes, and how a trial went, is kept in the state folder, so only
what is new costs anything. "git would merge this without asking" is the case to
look at: nothing stops it, and the two changes may not fit together.

A change both branches have word for word is no clash, nor is white space or a line end. A
branch whose code is all in main or the collecting branch already is listed as superseded. Not seen: what is not committed, what
stands outside every function, and changes in different functions that need each other.

## Flying, or only not here yet

To the scheduler a flight is under way until its recording has arrived. "Flying" on the pages means that the game runs. For the
rest a job in `status.json` may carry `stage`: `{"stage": "flying" | "packing" | "waiting" | "sending" | "held", "since": unix time,
"sent" and "bytes", "why"}`; all but the first are shown as ended, with where the recording is. Where a machine says no stage, a flight
far past its usual time is shown as overdue, not as flying: its game may hang or have ended long ago. A flight that ended is
done here once its recording has arrived; whether somebody judged it is not known here.

## The captain's log

`static/captains-log.md` is the story of the project, written by hand and shown at `#log`. **Every pull request gets an
entry there, and so does every real milestone.** An entry is no copy of the pull request: it says what the change means for
somebody who plays, tells the story from the bridge in a few short paragraphs, and may step out of the part for a
developers' note. What it claims has to be true; only the scenery is made up. No names of people, machines or places.

    ## pr 7 | merged | 2026-02-21T19:55Z | Three docks instead of one
    = The one plain line: what it means for a player.

    The log itself, one line a paragraph.

    ! before.svg after.svg | What the pictures show. They lie in static/log.

    > A developers' note, where there is something to say.

A milestone begins with `## milestone short-name | time | title`. The time is when it was merged, in UTC. One entry may tell of several
pull requests: `## pr 9 7 8 | ...`; the first is the one whose state counts. For a pull request that
is still open GitHub's word counts, so `open` may stay until the entry is touched again. Merged ones without an entry are listed on the page.

## Long and full battles

A flight of more than twenty minutes is read and shown in parts of ten; a live one shows its last ten. Everything counted on the
page is of that part and says so, while 100 % of a ship is the most it had in the whole flight. Up to 16 seats can be told
apart: eight colours, hollow from the ninth seat on, with the name beside it. Without a sign-in our own captains go by their names, since
their programs tell them, and whoever else is there is Player 1, Player 2: on the battle page and on the scoreboard.

## Does a closed check still hold?

Progress says it for every closed check, by the rule of `tools/validation_pages.py` (`state_of`) and the snapshot in
`docs/validation/standing.csv`, with that snapshot's date and version; a half-filled square is closed, but to be shown again.
Every check links to its page under `docs/validation/pages/checks`. Records from before the snapshot say nothing of it.

## Public games

The Long matches page starts with the games people can join, once `public_games` names a folder and a game lies in it: who leads,
ships destroyed and lost, new rounds, how long it has run. Who is a captain is read from the captains' own log; everybody else is
Player 1, Player 2 without a sign-in. The copy for everybody carries it only with `"games": true` in the `public` options.

## Telemetry health

`#telemetry`, opened from Fleet: the flights that sent in the last day, and whether what each program
numbered has arrived. Gaps are judged only once a program is done, since a batch may be on its way
before that. A program that stopped without an end may have lost rows nobody can count. It reads the store's
`producer_health`, `producers`, `growth`, `kept_check`, `lost_by_session`, `store_forecast` and `store_now` once a minute.

Two things are kept apart: *lost*, dropped for good and reported by the program itself, and *waiting or lost*,
holes in the numbering. What a sender does when the store gives no answer depends on its build. The one in
`src/shared/telemetry` tries a batch a few times, then drops it and counts it as lost; nothing of it can be loaded
later. Builds that keep a file for that case tell so (`spooled_in_all` in their heartbeat): the page shows how many
rows went there, and they arrive when the file is loaded. A program told to write to a file from the start sends nothing. More than 5 % of either in a flight of the last hour is an
alarm; so are a store with room for less than 24 hours, one over its ceiling, and a clock that runs ahead.

## Through a player's eyes

On a battle's page, "Seen by" sets what one player saw beside what the server had at the same moment, and says
whether the server or that player's line was slow just then. Served by `/api/seen?run=RUN&by=SHIP` (`seen.py`).

- Two distances: other ships as the player saw them, and the player's own ship, from where the
  pilot had it to where the server had it. The second is no fault: the server's copy follows the pilot's, as in the
  original, so it grows in turns and on changes of speed. Whether the original's is as large is not measured yet.
- Only our bots tell what they saw, and only the last word they had. A person's game moves ships on between words.
- Both sides are set beside each other by the machine's clock, so not where bots and server ran on two machines.
- Where rows are missing on either side nothing is compared: rows that wait in a file would look like lag.
  Nor from a round's end to the next one's start, when players no longer tell where they are.
- "Slow" is a tick over 33 ms or a pause over 100 ms; an answer over 150 ms or a message sent again, within the
  two seconds before. It stands beside the difference and does not prove the cause.

- "Why didn't it fire?" counts when no phaser could: every one asked, the last answer of each a no, for half
  a second or more, and no gap in the record. A phaser is asked only when the player wants to fire and tells
  only a changed answer, so the number of rows is not the number of tries. Torpedoes are not in it.

## Battles

`#battle`, or `#battle/RUN` for one flight: a flight drawn again from what the server told the store.
Ships with their shields, beams, torpedoes, who hurt whom, which shield was hit, the server's time for
a tick, and each player's line. One that is still being flown is followed as it goes, every two seconds.

- The list is asked for every 10 seconds; a flight only when somebody opens it, and one that is over once.
- "What stands out" is counted from the rows, with its source beside it. Nothing in it is a guess.
- A ship its player took along on leaving is not counted as lost.
- The original server's flights show ships, hull and shields. Hits and losses are "not known" there,
  because its recordings do not tell them yet.
- Player names need a sign-in. The front page shows a battle too, from the same source.

## Who may do what

Only this PC (by `127.0.0.1` or `localhost`) and the configured networks get any answer, and only
when asked for by their own address.

| | without sign-in | signed in |
|---|---|---|
| sessions | names, working or idle, when last active, token counts, activity | also what each does, waits for, says, reports and asks |
| alarms | that there is one; for sessions, decisions and failing sources without its words | all |
| decisions | their numbers | the questions, options, answers |
| tests, machines, campaign | numbers, names of runs and machines, states | also file paths, notes and why something was paused or broke |
| code, progress | branches, pull requests, checks with their evidence and runs | also folders, and the recordings step by step |
| event log | pull requests and progress | everything |
| scheduler's report (`/fleet`) | no | yes |
| any action | no | yes |

- **Sign-in:** one passcode. The cookie is `HttpOnly` and `SameSite=Strict`, lasts 30 days, and
  `passcode` (a new one) ends every sign-in, also on a server that runs. Five wrong passcodes from
  one address lock it for five minutes.
- **Another site's page** cannot act or sign in: a request needs our own `Origin` and a JSON body,
  an action also the token of the sign-in, and a request under another host name is refused.
- **A request sent twice** is done once: each action carries an id of its own. The server remembers
  the last 2000 and only while it runs, so one sent again after a restart would be done again.
- **What this does not protect against:** it is plain HTTP. Whoever can listen on the home network
  can read the passcode as it is typed, or the cookie and token, and then act as you. Cookies are
  also not kept to one port: another web server on the same address would be sent ours. Keep it to
  a network you trust, and never forward the port to the internet.

## The actions

A fixed list (`actions.py`); every one tried by somebody signed in is written to
`actions.log`, with how it ended, and every sign-in. Requests turned away before that (no valid
token, or the id of an earlier request) are not.

| action | does | through |
|---|---|---|
| `decision_note` | notes an answer to an open decision; the coordinator takes it over | `decisions-from-page.tsv` |
| `slots` | fights at once on this PC, drawn or undrawn | `slots-limit*` |
| `pairs_campaign` | stops or releases the pairs campaign | `campaign.stop` |
| `machine_pause` | a machine takes nothing new, or works again | scheduler inbox |
| `campaign_host` | campaign sessions on a machine on or off | `farm.py campaign` |
| `priority`, `again`, `cancel` | a queue first or normal, a fight once more, a queue ended | scheduler inbox |

Not on the list, on purpose: merging, deleting recordings, anything on a machine beyond our
own worker, permission settings. A queue started directly with `pool.py` cannot be cancelled
or reordered from the page.

## The design

The page is the console of the USS Dauntless, the ship the player commands in the game:
`static/designs/dauntless.js` and `dauntless.css`. The frame, the front page, the list of
battles, the log, the guide and the tour are there; every other page is the one from `app.js`,
`battle.js` and `dolls.js` inside that frame.

It has three displays, TNG, First Contact and Nemesis. They differ in colour and shape only.
The keys at the top switch, `d` goes to the next one, and the browser remembers it;
`?era=nemesis` opens one directly. A display is one block of measures and colours at the top of
the style sheet.

- What a visitor reads is written there; what came of a check never is. The questions put for
  milestones and checks are `MILE` and `ASK` in `dolls.js`, and their answers come from the
  records.
- News changes a page in place (`morph` in `app.js`), so that what is open, marked or in focus stays.
- Without `dauntless.js` the plain page works by itself, and a test sees to that.
- The lettering is Antonio, served from here, under the SIL Open Font License (`antonio-OFL.txt`).

Seven other designs came before it (a poster, a flap board, a newspaper, and more). They are in
the history up to the commit that took them out.

There is also a page for a terminal, a radar of the sessions with flights and machines.
The terminal needs Rust, reads only what anybody at home may see, and changes nothing:

    cargo run --release --manifest-path tools/mission_control/terminal/Cargo.toml -- 127.0.0.1:8791

## Tests

    python tests/test_mission_control.py
