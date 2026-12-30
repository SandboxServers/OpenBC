# Build the server from source

You build the server with one command, `make server`. Linux users need this. Windows users need it only if they can't
use the [ready-built program](quickstart-windows.md).

## Get the source

Install Git and a C compiler for your system, as shown below. Then:

```bash
git clone https://github.com/SandboxServers/OpenBC.git
cd OpenBC
git rev-parse --short HEAD
```

The last command prints the commit. There are no releases or tags yet, so the commit is what tells builds apart. The
program you build carries it: `--version` prints `OpenBC Server 0.1.0 (<commit> <date>)`, with a `+` if you changed the
source. `--version` and `--help` work even with a broken `server.toml`.

To build one particular commit, such as the one you ran before:

```bash
git checkout <commit>
```

Git warns that you're in a "detached HEAD" state. That's expected. To go back to the newest, run `git checkout main`.

## Linux

On Ubuntu or Debian:

```bash
sudo apt update
sudo apt install git build-essential
make server
```

The program is `build/openbc-server`. Other distributions need Git, `make` and a C compiler from their own package
manager.

## Windows

There's no one-click way to build on Windows. The easier way is to build inside WSL, the Linux that Windows can install.

1. Open PowerShell as administrator, run `wsl --install` and restart when asked.
2. Open **Ubuntu** from the Start menu and set a user name and password.
3. Install the tools:

   ```bash
   sudo apt update
   sudo apt install git make gcc-mingw-w64-i686
   ```

4. Get the source into a Windows folder. Replace `<you>` with your Windows user folder's name.

   ```bash
   cd /mnt/c/Users/<you>
   git clone https://github.com/SandboxServers/OpenBC.git
   cd OpenBC
   make PLATFORM=Windows BUILD=build-win server bot
   cp build-win/openbc-server.exe build-win/openbc-bot.exe .
   ```

The `OpenBC` folder in your Windows user folder is now a server folder, and the program in it is
`openbc-server.exe`. Go on with step 3 of the [Windows quickstart](quickstart-windows.md#steps).

The online build uses [MSYS2](https://www.msys2.org/) instead: in its MINGW32 shell, with the packages
`mingw-w64-i686-gcc` and `make`, it runs `make PLATFORM=Windows CC=gcc`. We haven't tried that by hand.

## macOS

> [!IMPORTANT]
> The server is built and tested online on macOS, but nobody has run it by hand, or joined it with a game.

```bash
xcode-select --install
git clone https://github.com/SandboxServers/OpenBC.git
cd OpenBC
make server
```

The program is `build/openbc-server`.

## Check that it works

Start the new program from the source folder, listening on this PC only:

```bash
./build/openbc-server --no-master --bind 127.0.0.1
```

On Windows, in the server folder:

```bat
.\openbc-server.exe --no-master --bind 127.0.0.1
```

You see these three lines. Stop the server with Ctrl+C.

```text
Listening on port 22101 (8 max players)
Checksum validation: on
Damage authority: server (17 ships, 15 projectiles)
```

This shows that the program runs and finds its files. It doesn't show that a game can join it. For that, take off
`--bind 127.0.0.1` and follow a quickstart.

## What has been tried

| System | Built | Run by hand |
|---|---|---|
| Linux | online, and under WSL | under WSL, with computer players |
| Windows | online (MSYS2); under WSL (cross-compiled) | the online build's program was started; the WSL one wasn't, for this page |
| macOS | online | no |

## Related

- [Choose a compatible build and data set](../start/builds.md)
- [Upgrade and roll back](upgrade-and-roll-back.md)

*Applies to the main branch (there are no releases yet), on Windows, Linux and macOS.*
