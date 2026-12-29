# Build the server from source

You build the server with one command, `make server`. Linux users need this. Windows users need it only if they can't
use the [ready-built program](quickstart-windows.md).

## Get the source

Install Git and a C compiler for your system, as shown below. Then:

```bash
git clone https://github.com/SandboxServers/OpenBC.git
cd OpenBC
```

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
   make PLATFORM=Windows BUILD=build-win server
   cp build-win/openbc-server.exe .
   ```

The `OpenBC` folder in your Windows user folder is now a server folder. Go on with step 5 of the
[Windows quickstart](quickstart-windows.md#steps).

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
./build/openbc-server --no-master
```

## Check that it works

```bash
./build/openbc-server --help
```

On Windows, run `.\openbc-server.exe --help` in the server folder. You see the list of options.

## Related

- [Quickstart for Linux](quickstart-linux.md)
- [Upgrade and roll back](upgrade-and-roll-back.md)

*Applies to the main branch (there are no releases yet), on Windows, Linux and macOS.*

<!-- to revisit when in main: server.toml setting: unlisted but found at home; --help works with a broken server.toml -->
