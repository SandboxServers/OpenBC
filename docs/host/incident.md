# Collect a privacy-conscious incident report

Save the log first, then copy out only the lines that tell the story, with addresses and names replaced.

## When you need it

Something went wrong in a game and you want to report it, or to look at it later.

## Right after it happens

Write down the clock time, the time zone, what each player saw, and their ships. Log lines carry the time since the
server started, so also note the date and time in the log file's name.

## Collect the lines

Don't edit the original log. In the server folder, replace `<log>` with the file's name.

**Linux:**

```bash
grep -E 'connected from|player name|ship initialized|refused|Turning|rejecting|timed out|disconnect|Long tick|\[WARN |\[ERROR\]' <log> |
  sed -E -e 's/([0-9]{1,3}\.){3}[0-9]{1,3}(:[0-9]+)?/<address>/g' -e 's/player name: .*/player name: <player>/' > incident.txt
```

For a [service](run-as-a-service.md), replace the first command with `sudo journalctl -u openbc --since today -o cat`
and pipe it into the same `grep` and `sed`.

**Windows (PowerShell):**

```powershell
Select-String -Path <log> -Pattern 'connected from|player name|ship initialized|refused|Turning|rejecting|timed out|disconnect|Long tick|\[WARN |\[ERROR\]' |
  ForEach-Object { $_.Line -replace '(\d{1,3}\.){3}\d{1,3}(:\d+)?', '<address>' -replace 'player name: .*', 'player name: <player>' } |
  Set-Content incident.txt
```

## Then read it through

Open `incident.txt` and replace every player name by hand: names also appear in warnings and `kicked` lines. Cut lines
that aren't about the fault. Add lines around the moment if they matter, and clean those too.

## A worked example

A player says their ship didn't appear. This is enough:

```text
Clock time: 20:14, time zone UTC+1. Log started 20:02.
Players: A (host, Galaxy), B (Sovereign). B could fly; A never saw B.
Server commit: <commit>. Stock game on both PCs.

[00:12:04.115] [INFO ] [net] Player connected from <address> -> slot 2 (2/8), connect key <number>
[00:12:04.125] [INFO ] [net] slot=2 player name: <player B>
[00:12:30.402] [WARN ] [cheat] slot=2 ship created with systems a Sovereign has not, rejecting
```

The example's times are invented. The message is the server's.

## Don't include

`server.toml` with a password, `banlist.txt`, recordings, track files, chat that isn't about the fault, or game files.

## Related

- [Report a bug](report-a-bug.md)
- [Privacy and telemetry](privacy-and-telemetry.md)

*Applies to the main branch (there are no releases yet), on Windows and Linux. Both commands were tried on sample log
lines.*
