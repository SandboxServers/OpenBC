# Command-line options

This page lists every option of `openbc-server` and `openbc-bot`.

Jump to: [server](#openbc-server) · [bot](#openbc-bot) · [environment variables](#environment-variables).
If the server won't start, look up its message in [Messages and exit codes](diagnostics.md).

## openbc-server

```text
openbc-server [options]
```

The smallest command for a first test, from the OpenBC folder after a
[build from source](../host/build-from-source.md), keeps the server off the public lists:

```sh
./build/openbc-server --no-master
```

The examples on this page name the programs as that build leaves them. In a Windows server folder, downloaded or
made as [the build page](../host/build-from-source.md#windows) says, write `.\openbc-server.exe` and
`.\openbc-bot.exe` instead.

- An option wins over [server.toml](server-toml.md). A default below is what you get with neither.
- A word that isn't an option, or an option without its value, stops the server before it starts.
- A number out of range stops the server too.
- An option that takes a value, given twice with two different values, stops the server:
  `openbc-server: -p is given twice, with two values`. The same value twice is fine. `--master` is the exception:
  each one adds another, and so does `--telemetry-tag`.
- With two switches that say the opposite, such as `--collision` and `--no-collision`, the last one counts.
- The order things happen in at start is in [Startup order](startup-contract.md).
- Paths are read from the folder you start the server in. See [Files and folders](files-and-folders.md).

### Game and players

| Option | Default | What it does |
|---|---|---|
| `--config <path>` | `server.toml` | Reads this settings file. The server won't start if a file you name is missing. |
| `-p <port>` | `22101` | UDP port the server listens on, 1 to 65535. |
| `--bind <address>` | all addresses | Listens on this address of the PC only, such as `127.0.0.1`. |
| `-n <name>` | `OpenBC Server` | Name shown in server browsers. |
| `--password <text>` | none | Asks players for this password. Capital and small letters count as the same. Write `--password=<text>` when the password looks like an option. |
| `--banlist <path>` | `banlist.txt` | Who may not join. The server won't start if a file you name can't be read. See [the ban list](files-and-folders.md#ban-list). |
| `-m <mode>` | `Multiplayer.Episode.Mission1.Mission1` | [Game mode](game-modes-and-scoring.md). The server doesn't start for a mission it knows nothing about: the stock four are built in, others come from the data. |
| `--system <n>` | `1` | [Star system](game-modes-and-scoring.md#star-systems), 1 to 9, or as a mod counts them, up to 99. A number that's neither a stock system nor in the data is refused. A stock system that the data doesn't list starts with a warning, and ships and shots pass through what's on it. If the data lists it and its file is missing, the server doesn't start. With captains and `--maps`, leaving it out draws the first map from the list. |
| `--max <n>` | `9` | Seats, 1 to 17. One seat is the server's own, so 16 players at most. Past 9 is more than the original's menu offers. With 1 there's still room for one player. |
| `--captains <n>` | `0` | [Computer captains](../how-it-works/bots.md#captains-the-server-runs-itself) the server runs itself. They take no player's seat. Players and captains together are at most 16, or the server doesn't start. |
| `--captain-seed <n>` | from the clock | The seed of the captains' ways, so that two games can be given the same. 0 takes one from the clock. |
| `--time-limit <n>` | none | Minutes in a round, 1 to 254, or -1 for none. |
| `--restart-after <sec>` | `30` | Seconds from the end of a round to the next, 0 to 86400. With 0 no new round starts by itself while anyone stays. |
| `--maps <n,n,...>` | off | A new map each round from this list, the players staying in the game. Not in the original. |
| `--maps-shuffled` | off | Takes the maps of `--maps` in shuffled order, each once before any again. |
| `--all-maps` | off | All nine stock maps at once, for players to warp between by Set Course. They start, and start again after each loss, on the map of `--system`. Not with `--maps`, and the server needs the maps' data. With a time limit the players' own clock shows the time left. Not in the original. |
| `--all-systems` | off | `--all-maps`, and 21 single-player systems (75 places). The server's file, which loads them in a player's game, is a condition: a player who refuses it or whose game does not keep it is disconnected. Needs `--torpedo-fix`, which sends it, and the maps' data. Not in the original. |
| `--stations` | off | With `--all-systems`: the Starbase 12 and Vesuvi systems, with their three stations as the server's ships (they fire when shot at). The file, which loads the two systems, lets you [dock at Starbase 12](../play/long-battles-file.md#docking-at-starbase-12) and takes away the game's own copies of Vesuvi's stations, is a condition. Not in the original. |
| `--no-all-maps` | on | Only the one map. It's there to overrule `all_maps = true` in the settings file. |
| `--frag-limit <n>` | none | Ends the round at `<n>` times 10,000 points, 1 to 254, or -1 for none. With `--kill-limit` it's `<n>` kills. Defenders vs Attackers [always counts kills](game-modes-and-scoring.md#when-a-round-ends). |
| `--score-limit` | on | Makes `--frag-limit` count points, as the stock game does. |
| `--kill-limit` | off | Makes `--frag-limit` count kills. |
| `--collision` | on | Ships take damage when they collide. |
| `--no-collision` | off | Ships take no collision damage. |
| `--friendly-fire` | no effect | Does nothing. Teammates can always be hurt, as in the original. |
| `--no-friendly-fire` | no effect | Does nothing. |
| `--keep-wrecks` | off | Leaves a destroyed ship's wreck on other players' screens, as the original does. The next ship from that seat can then look wrong to others, and a stock game looking on can crash. |
| `--mend-first-switch` | off | Tells a new ship's owner once how its systems are switched, so that its first switch of the shields or the tractor beam, say, is not kept from the others, a defect of the original. The cloak is left out: the others learn of it from the ship's updates. |
| `--no-warp-beam-guard` | off | Passes on orders to fire from or at a ship that warps to another place, as the original does. By default they are not passed on, and beams from or at a warping ship are told to stop: a stock game can crash on a beam in the warp. |
| `--no-fresh-music` | off | Doesn't have stock games start their combat music afresh at each new ship. As with the original server, a player who keeps a ship while a dozen others come then [freezes](../play/unusual-behaviour.md#the-game-that-stands-still). |
| `--fresh-music` | on | Does have them start it afresh. It's there to overrule `fresh_music = false` in the settings file. |
| `--named-shots-after <n>` | never | Sends some of the other ships' shots in a silent form, so that [a long battle crashes a player's game much later](../play/unusual-behaviour.md#the-game-that-closes-in-a-long-battle). `<n>`, 0 to 1000000, is where it starts to silence shots that would be heard; those aimed at the player or fired from within 60 units (about 10 km) are always heard, and the player is told once that the rest are silent. With `--torpedo-fix` it is 2000 unless given, applies only to players without the file, and `off` turns it off. |
| `--shot-record <folder>` | none | A folder that several servers on one machine share, so that [what a player's game has counted](../play/unusual-behaviour.md#the-game-that-closes-in-a-long-battle) goes with them from one server to the next. Addresses are in it only as a keyed hash, and entries are dropped after 8 hours. About one restarted game in 17 is taken for the one before it: its player then hears fewer distant shots than needed until they restart once more (with `--torpedo-fix`, a player without the file may also be warned early). Use a local disk only, never a network folder: a server reads it while handling a join. Also `shot_record` under `[game]` in the settings file. |
| `--shot-record-key-file <path>` | none | The key the addresses in that folder are hashed with: 16 to 256 bytes (line ends at its end don't count), the same for every server, kept outside the folder. Without it a server makes a key in the folder; then whoever can read the folder can work the addresses out, which is fine only where one user of one machine owns it all. A named file that can't be read or is too short keeps that server out of the folder. The server says at start which key it uses. Also `shot_record_key_file` under `[game]`. |
| `--torpedo-fix` | off | Offers stock clients OpenBC's own small script against [the crash in long battles](../play/unusual-behaviour.md#the-game-that-closes-in-a-long-battle). Their game asks them first, and a player who says Cancel gets in on the next try without it. |
| `--no-torpedo-fix` | on | Doesn't offer it. It's there to overrule `torpedo_fix = true` in the settings file. |
| `--clock-fix` | off | Offers the script with a second part, against the round clock that runs ever faster after changes of map; the torpedo fix comes with it, and the player is asked once. Where maps change between rounds, only a player who has this part is shown the time left, also on servers that don't offer it. |
| `--no-clock-fix` | on | Doesn't offer that part. It's there to overrule `clock_fix = true`. |
| `--light-fix` | off | Experimental. Offers the script with a part against a crash (`R6025`) about a minute after a ship that fired a torpedo has warped; the torpedo fix comes with it, and the player is asked once for both. |
| `--no-light-fix` | on | Doesn't offer that part. It's there to overrule `light_fix = true`. |
| `--console` | off | Reads [commands](console-commands.md) you type. |
| `--rcon <port>` | off | Takes the same commands over TCP from [`tools/rcon.py`](../guides/remote-administration.md). Needs a secret of 16 bytes or more. |
| `--rcon-secret-file <path>` | none | File with the secret for `--rcon`. Without it, the server reads `OPENBC_RCON_SECRET`. |
| `--rcon-bind <address>` | `127.0.0.1` | Address `--rcon` listens on. Other machines reach the default through ssh. |
| `--rcon-allow-public` | off | Lets `--rcon-bind` name another address. The connection isn't encrypted. |

### Files and data

The server doesn't start without ship data, or without a manifest unless you give `--no-checksum`. It looks for both
in the folder you start it in.

| Option | Default | What it does |
|---|---|---|
| `--data <path>` | found in `data/` | Folder with [ship data](ship-data.md), or a single JSON file. With several sets in `data/` you have to name one. |
| `--manifest <path>` | found in `manifests/` | Manifest to check players' files against. With several in `manifests/` you have to name one. |
| `--no-checksum` | off | Lets players in whatever their files. The server then starts without a manifest too. |
| `--scripts <path>` | none | For a modded game: runs the scripts of its weapons, which say what a hit does to the shields, the hull, the reactor and the engines, and the script of a mission whose rules only that has, such as waves of ships. A script is run only if it is known content in its known place: its SHA-256 is on the list for that very path of that one mod. Otherwise the server doesn't start and names the file. Experimental. |
| `--allow-unknown-scripts` | off | Also takes scripts that aren't in `manifests/known-scripts.txt`, or lie elsewhere than it says. Each start then warns and names them. Does nothing without `--scripts`. |
| `--story-try` | off | For testing a campaign mission: goes on where its plot needs something the server does not have, and warns. See [Campaign missions](../host/campaign.md). |

### Server lists

| Option | Default | What it does |
|---|---|---|
| `--master <host:port>` | built-in list | Announces the server to this master server instead. Repeat it for more, up to 16. |
| `--no-master` | off | Announces the server to no master server. |
| `--no-lan` | off | Leaves the extra search port 6500 alone. It doesn't hide the server: the game port still answers, and the game's own search asks UDP 22101 to 22201. It can't be combined with `-p` set to that port. |
| `--lan-port <port>` | `6500` | Answers local searches on this port instead. It's meant for tests. |

### Logging and recording

| Option | Default | What it does |
|---|---|---|
| `--log-level <level>` | `info` | `quiet`, `error`, `warn`, `info`, `debug` or `trace`. An unknown word means `info`. |
| `-q` | off | Same as `--log-level quiet`. |
| `-v` | off | Same as `--log-level debug`. |
| `-vv` | off | Same as `--log-level trace`. |
| `--log-file <path>` | a new file for each start | Adds the log to the end of this file. Each start begins with a `====` line with the date, time and build. |
| `--no-log-file` | off | Writes no log file. |
| `--log-flood-cap` | off | Lets one kind of error, warning or info line through 512 times at once and then 5 times a second, so that a client can't flood the log. The next line let through says how many were left out. `debug` and `trace` lines aren't limited. |
| `--tick-report` | off | Logs once a minute how long the server's ticks took. |
| `--track <path>` | off | Records every ship's position and health. |
| `--record <path>` | off | Writes down what players send, for `openbc-replay`. |
| `--lab-orders <path>` | off | For tests: sets ships' health, ends rounds and puts in or warps computer ships as the file says. Needs `--no-master`. |

### Telemetry

Telemetry is off until you name a place for it. See [Telemetry](../telemetry/README.md).

| Option | Default | What it does |
|---|---|---|
| `--telemetry <to>` | off | Tells what the server does to `file:<path>` or `http://<host>:<port>` of a ClickHouse. |
| `--telemetry-user <name>` | none | User name for the store. |
| `--telemetry-run <text>` | made up | Names this session. |
| `--telemetry-machine <text>` | none | Names this PC. |
| `--telemetry-scene <text>` | none | Says what is being played. |
| `--telemetry-build <text>` | none | Says which build this is. |
| `--telemetry-tag <key=value>` | none | Adds a tag of your own. Repeat it for more. |
| `--telemetry-personal` | off | Sends names, addresses and message contents as they are. |

### Help

| Option | Default | What it does |
|---|---|---|
| `-h`, `--help` | | Shows the options and exits. |
| `--version` | | Prints the build, such as `OpenBC Server 0.1.0 (<commit> <date>)`, and exits. A `+` after the date means the source had changes of its own. |

`--help` and `--version` are answered before any file is read, so a broken `server.toml` doesn't stop them.

## openbc-bot

`openbc-bot` joins a game as one or more computer-flown players. Use it to try a server without a second person.

```text
openbc-bot --join <host>[:<port>] [options]
```

The smallest command, with the server on the same PC. After a build from source on Linux or macOS, build the bot
first with `make bot`:

```sh
./build/openbc-bot --join 127.0.0.1
```

An option that takes a list has its values separated by commas, one for each bot. A short list starts over. A word
that isn't an option, or a bad value, stops the program.

| Option | Default | What it does |
|---|---|---|
| `--join <host:port>` | required | Game to join. The port is 22101 if you leave it out. |
| `--count <n>` | `1` | Number of bots, 1 to 16. |
| `--name <name>` | `Bot` | Player name. Bots after the first get a number. A server's own captains have names of their own instead, from Captain Arden to Captain Pryce. |
| `--ship <list>` | `galaxy` | [Ship](ship-data.md#ships) names. |
| `--team <n>` | none | 0 or 1 in team games. |
| `--teams` | off | A team game: the bots divide evenly over the two sides among themselves, whatever the people do. An odd one out takes the side with fewer people. |
| `--captain` | off | Used by a server that runs its own captains: the bot comes back after falling out, with the server's secret. |
| `--log-file <path>` | none | Writes the bot's log to this file as well. |
| `--behavior <list>` | `idle` | `idle`, `circle`, `ram`, `come` or `attack`. |
| `--target <list>` | none | Whose ship to go for, by player name. |
| `--weapons <list>` | `all` | `all` (phasers and torpedoes), `full` (pulse weapons too), `phasers`, `torpedoes` or `none`. |
| `--power <list>` | `0` | Power slider setting, 1 to 125 percent. 0 leaves the sliders alone. |
| `--contacts <n>` | `1` | Contact points in a collision report, 1 or 2. |
| `--no-acks-after <s>` | never | Acknowledge nothing from `<s>` seconds on, and go on sending: a test of the server. |
| `--pos <x,y,z>` | `30,0,0` | Where the first bot appears. Separate places for more bots with `/`. |
| `--spacing <n>` | `20` | Distance between bots that have no place of their own. |
| `--respawn <sec>` | `10` | Shortest time from being destroyed to coming back, 1 to 3600. |
| `--mind <seed>` | off | The bots choose targets, flight and ship settings themselves, and attack. |
| `--warps <sec>` | off | A `--mind` bot on a server with every map also warps to any other place about this often, 1 to 3600. For tests. |
| `--rate <x>` | `1` | How often a `--mind` bot does something optional, 0 to 100. |
| `--finish` | off | A `--mind` bot usually stays on a target until it's down. |
| `--deck` | off | Each bot flies the ships in turn, one for each life. With `--ship`, only the ships named there. |
| `--first-side-faction <faction>` | none | With `--teams` and `--deck`: the first side takes only this faction's ships, the second only the others. The server passes it to its captains from the [mission file](ship-data.md#mission-files). |
| `--orders <path>` | off | One bot does only what the file says, one `<number> <words>` line each. Not with `--mind` or `--count` above 1. The words are in [bot_orders.h](../../src/bot/bot_orders.h). |
| `--data <path>` | `data/vanilla-1.1` | Ship data folder. |
| `--answers <path>` | `manifests/vanilla-1.1-answers.txt` | What to answer when the server checks files. |
| `--game-dir <path>` | none | Takes the answers from an installed game's files instead. |
| `--fix <have/take/refuse>` | `have` | What the bot says when the server asks about its own file for players (`--torpedo-fix`): `have` it, `take` it when it's sent, or `refuse` it and leave. |
| `--from <address>` | the PC's own | Own address of the first bot. The next bots count up from it. The original server takes one player from each address. |
| `--duration <sec>` | until you stop it | Leaves after this long, 1 to 86400. |
| `--track <path>` | off | Records every ship as the bots are told of it. |
| `--capture <path>` | off | Records every message and packet. |
| `-v` | off | Says more. |
| `--telemetry <to>` | off | As for the server: `file:<path>` or `http://<host>:<port>`. |
| `--telemetry-user <name>` | none | User name for the store. |
| `--telemetry-run <text>` | made up | Names this session. |
| `--telemetry-machine <text>` | none | Names this PC. |
| `--telemetry-scene <text>` | none | Says what is being played. |
| `--telemetry-build <text>` | none | Says which build this is. |
| `--telemetry-tag <key=value>` | none | Adds a tag of your own. |
| `--telemetry-personal` | off | Sends names, addresses and message contents as they are. |
| `-h`, `--help` | | Shows the options and exits. |

### Chat orders

In the game's chat, any player can type `stop`, `circle`, `ram`, `come` or `attack`. To order one bot, type
`<bot name> ram`. To name a target, type `<bot name> attack <player name>`. `idle` means the same as `stop`.

## Environment variables

| Variable | What it does |
|---|---|
| `OPENBC_CAPTAIN_SECRET` | Set by a server that runs captains, for its own `openbc-bot` only. You don't set it. |
| `OPENBC_RCON_SECRET` | Secret for `--rcon`, when no file is named. |
| `OPENBC_TELEMETRY_PASSWORD` | Password for the telemetry store. |
| `OPENBC_TELEMETRY_KEY` | Key that names and addresses are hashed with. |
| `OPENBC_TELEMETRY_RUN` | As `--telemetry-run`. |
| `OPENBC_TELEMETRY_MACHINE` | As `--telemetry-machine`. |
| `OPENBC_TELEMETRY_SCENE` | As `--telemetry-scene`. |
| `OPENBC_TELEMETRY_BUILD` | As `--telemetry-build`. |
| `OPENBC_TELEMETRY_TAGS` | Tags, used when no `--telemetry-tag` is given. |
| `OPENBC_TELEMETRY_SPOOL` | File for rows the store doesn't take. |
| `OPENBC_TELEMETRY_KEEP_FREE_MB` | Disk space to leave free, in MB. 1024 if unset. |
| `OPENBC_TELEMETRY_MAX_MB` | The most a telemetry file grows to, in MB. 4096 if unset, 0 for no limit. |
| `OPENBC_TELEMETRY_PLAIN_PASSWORD` | Set to 1 to send the password, unencrypted, to another PC. |
| `OPENBC_LAB_WARN_AT` | For the project's test lab: the shot counts of the two torpedo warnings, as `4,8`. Read only with `--no-master`. |

For the server, an option wins over a variable, and a variable wins over [server.toml](server-toml.md#telemetry).

*Applies to the main branch. There are no releases yet.*
