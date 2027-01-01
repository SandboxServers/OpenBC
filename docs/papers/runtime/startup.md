# Boot, validation and shutdown

The server refuses to start on a mistake it can see, warns and goes on where it can still host, and at the end tells
players it is leaving before it closes.

For a host: read the lines at start. They say whether players' files are checked and whether the server referees
damage.

Read at commit `b05ba09f`. Read, not run. Numbers and order checked against ed287389; what has changed since was read at
`7fba138b`. The code is [main.c](../../../src/server/main.c).

## Where it looks

Files are looked for in the folder the server is started from, not the program's folder
([files and folders](../../reference/files-and-folders.md)). Settings are layered: built-in defaults, then
`server.toml` if there is one, then the command line.

## Order of a start

1. Options are checked. An unknown option, one without its value, or one given with two values (`--master` may) stops
   the start. `--help` and `--version` are answered here and end the program.
2. The settings file is read. A file that was asked for must exist; a refused file stops the start.
3. The log is opened, and the console and telemetry started.
4. Manifest, then ship data, then the map.
5. Track and recording files, the network, the ban list, the game port, remote administration, the local search port.
6. Master servers, signal handling, the start banner, the server's ships, modules, computer captains.
7. The game loop.

## Stops or goes on

| Case | Result |
|---|---|
| Unknown option, an option with two values, bad value in settings | Stops |
| Several manifests or data sets and none named | Stops (several manifests are allowed with `--no-checksum`) |
| A named manifest or data set that does not load | Stops |
| No manifest at all | Stops, unless `--no-checksum` |
| No ship data at all | Stops |
| `--no-checksum` on a server that tells a master server | Goes on with a warning |
| No data for the map | Goes on with a warning |
| Damaged map data | Stops |
| A ban list that was asked for cannot be read | Stops |
| Track or recording file cannot be opened | Stops |
| Game port taken | Stops |
| Local search port taken | Goes on with a warning |
| A module fails to load | Stops |
| `--rcon` without a usable secret, or its port cannot be had | Stops |
| A mission run from a mod's script, without `--scripts` | Stops |
| The computer captains cannot be started | Goes on with a warning |

"Goes on" is the cases to watch: the server runs, but is not the server you may have meant.

Some settings are accepted and have no effect; the server warns about them.

## The end

Ctrl+C, the termination signal, a hang-up, closing the console window or the owner's `shutdown` command ends the loop.
Then:

1. Modules are stopped and the session summary is written.
2. Master servers are told.
3. Waiting messages are sent, then each player is told goodbye, repeatedly, until they answer or time runs out:
   15 seconds at most, about 4 when the console window is being closed. A second Ctrl+C stops waiting.
4. Sockets are closed.
5. The writers finish what is queued, within their time limits; then the record, track and telemetry are closed.

A writer that is stuck is given up, and what it still held is lost ([writers](writers.md)).

## Evidence

Start refusals and the goodbye are exercised in [test_server_door.c](../../../tests/test_server_door.c)
(`an_unknown_option_or_one_without_its_value_is_refused`,
`a_setting_that_is_no_number_or_out_of_range_is_refused`, `goodbye_is_repeated_until_answered`,
`stopping_server_waits_only_for_its_players`) and [test_config.c](../../../tests/test_config.c). Checks:
[HOST-02](../../validation/pages/checks/HOST-02.md) and [OPS-02](../../validation/pages/checks/OPS-02.md), in
progress; [OPS-01](../../validation/pages/checks/OPS-01.md) and
[OPS-03](../../validation/pages/checks/OPS-03.md), open.

## Unknown

What a stock game shows for each way of ending (goodbye answered, not answered, process killed) is not all recorded
here. Try each with one stock game connected.

## Keeping this right

Reopened by a change to the start order, a new failure path or a new shutdown limit.
