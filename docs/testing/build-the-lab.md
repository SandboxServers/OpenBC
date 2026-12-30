# Build the lab

The lab runs copies of the original game with nobody at the PC, so that the original server and openbc-server can be
made to do the same things. When you finish this page, a copy of the original server hosts a round and a stock game
flies in it.

> [!IMPORTANT]
> You need **your own legitimate copy of Bridge Commander, updated to version 1.1, and Windows 10 or 11**. The
> repository holds no game files and can't give you any. Without them you can still run
> [the unit and integration tests](unit-and-integration-tests.md) and the bot-only fights in
> [Run fights with nobody at the PC](staged-fights.md#fly-bots-only).

![On one Windows PC, lab scripts drive one host, the original or openbc-server, and two player copies, Alpha and Beta, over dashed control lines; the games play against the host over thick lines. Reports are kept in a run folder outside the game copies.](images/lab.drawio.svg)

A comparison changes one thing: whether the original server (`dedi`) or openbc-server holds the game. The two player
copies, scene, pilot and clock helper stay the same. In the picture, the thick lines are the game's own traffic and the
dashed ones are the scripts giving orders and reading reports.

## What belongs to whom

| Part | Whose | May you share it? |
|---|---|---|
| Your installed game | yours | no, and the lab never changes it |
| The three copies | yours, disposable | no |
| The lab's scripts, pilot and launcher | the repository | yes |
| Run folders | your experiment | only your own logs and numbers, without addresses or names; no game files |
| Rows in `docs/validation` | the record | yes |

**Without the game** you can still contribute: the tests, bot-only fights and reading the records need none.

## Prerequisites

- Windows, logged on, with a desktop.
- Bridge Commander 1.1, installed and able to start.
- Python 3.
- OpenBC built for Windows: `openbc-server.exe`, `openbc-bot.exe`, `openbc-replay.exe`, `openbc-play.exe` and
  `openbc-clock.dll`. See [Build](unit-and-integration-tests.md#build). The last two exist only in a Windows build.
- Free disk for three copies of the game. Fight recordings need more.

`openbc-play.exe` starts the game with its clock beginning near zero, and `openbc-clock.dll` does the work inside the
game. Without them a PC that has been up for days makes the game stutter, and several games on one PC can't be kept
apart. Use the launcher for every lab run.

## Make the three copies

1. Make an empty folder, `<lab-folder>`.
2. Copy your installed game folder into it three times, named `dedi`, `client` and `client2`. Each has `stbc.exe` at
   its top.
3. In each of the three, write `127.0.0.1` into `masterserver.txt`.
4. Start each copy once by hand and close it, so that it has an `options.cfg`.

> [!CAUTION]
> Use copies, never your installed game. The lab adds a script to the copy and edits its `options.cfg`. And without
> `127.0.0.1` in `masterserver.txt`, your test server can be listed publicly.

A copy has to start by itself from its new folder. If it asks for the game disc, the lab tools won't get past that.

| Folder | Plays |
|---|---|
| `dedi` | the original server |
| `client` | the first player, Alpha |
| `client2` | the second player, Beta |

## How the lab drives a game

- The server copy is started with `-Dedicated -Mission <mission>`, a player's copy with
  `-Client -IP <address> -Name <name>`.
- The lab copies [tools/stock_pilot/Local.py](../../tools/stock_pilot/Local.py) into the copy's `scripts` folder. The
  game loads it by itself. It picks a ship, flies it with the game's own calls, and reports what that game sees. It
  changes no game file or rule, and it isn't part of the file check a player has to pass.
- The game's scripts can't open files, so orders go in through `orders.cfg` and reports come back through `pilot.cfg`.
- One folder runs one game at a time. A lock file stops a second one.

## Check that it works

`OPENBC_GAME_ADDRESS` gives each game one address of this PC, so that nothing leaves it and Windows doesn't ask about
firewall access. The original server takes one player from each address, so give every player its own.

1. In one PowerShell window, at the top of the repository, start the original server for two minutes:

   ```powershell
   $env:OPENBC_GAME_ADDRESS = "127.0.0.1"
   python tools\stock_lab.py <lab-folder> dedi --launcher <bin-folder>\openbc-play.exe --seconds 120 --log dedi.log
   ```

2. In a second window, start a player:

   ```powershell
   $env:OPENBC_GAME_ADDRESS = "127.0.0.2"
   python tools\stock_lab.py <lab-folder> client --launcher <bin-folder>\openbc-play.exe --address 127.0.0.1 --name Alpha --seconds 60 --log alpha.log
   ```

`<bin-folder>` is where your built programs are. Each window prints what its pilot reports: the server's should reach a
`state` of `hosting`, and the player's one of `flying`. The same lines are in `dedi.log` and `alpha.log`. If a game
crashed, it left `stbc.RPT` in its own folder.

## Restore the lab

The copies are disposable. If one is broken, stop all games, delete that copy and make it again from your installed
game, with steps 2 to 4 above. Run folders are apart from the copies and stay.

## Draw nothing, so games are cheap

With `OPENBC_NO_DRAW=64`, a game started through the launcher draws nothing and needs no graphics card. The number is
how many pictures a second the game may hand over. It matters because the game takes a step on every turn of its loop,
and handing over a picture is what holds a turn up. See
[Run fights with nobody at the PC](staged-fights.md#draw-nothing-and-go-faster).

```powershell
$env:OPENBC_NO_DRAW = "64"
```

## Make more labs

Two fights side by side need two labs, because each game folder holds one game. To make one that shares the data and
sounds with the first:

```powershell
python tools\make_lab.py <lab-folder> <new-lab-folder>
```

Both folders have to be on one drive, because the shared files are hard links. Changing a shared file in one changes it
in both.

To test a mod, [tools/modded_install.py](../../tools/modded_install.py) builds a lab from a working lab copy and the
mod's own archives. What it makes stays on your PC: the mod is its makers' work.

## Next steps

- [Compare OpenBC with the original](compare-with-the-original.md)
- [Run the test farm](test-farm.md)

*Applies to: `tools/stock_lab.py`, `tools/make_lab.py` and `tools/steady_clock/`, on Windows with Bridge Commander 1.1.*
