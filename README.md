# OpenBC: Open Bridge Commander

**Host a Bridge Commander game for friends.** Players use Star Trek: Bridge Commander 1.1, unchanged. The dedicated
server can run on a separate machine without the game installed. Choose the instructions for the machine that will run
the server.

**[Host on Windows](docs/host/quickstart-windows.md)** ·
**[Host on Linux](docs/host/quickstart-linux.md)** ·
**[Join a game](docs/play/join-a-server.md)** ·
**[Something went wrong](docs/host/troubleshooting.md)**

*These pages describe the `main` branch. There are no releases yet.*

| You're asking | Read |
|---|---|
| Can I play this version or a mod? | [What works on this build](docs/start/scope.md) and [Compatibility](docs/play/compatibility.md) |
| What differs from the original server? | [Differences from the original server](docs/play/differences-from-the-original.md) |
| How does a shot become damage? | [How ships fly, shoot and take damage](docs/how-it-works/flight-weapons-and-damage.md) |
| How do you know? | [Each check and its proof](docs/validation/pages/README.md) and [where it stands](docs/validation/STATUS.md) |
| How can I help? | [Report a bug](docs/host/report-a-bug.md) or [contribute](CONTRIBUTING.md) |

## What OpenBC is

OpenBC is an open-source dedicated multiplayer server for Bridge Commander, written from scratch in C. It speaks the
game's own network protocol, so players have nothing to install. It runs on Windows and Linux. It also builds on macOS,
but nobody has run it there by hand.

It's playable, and it's still being compared with the original server. Some behaviour differs on purpose, some gaps are
known, and much hasn't been tried. [What works on this build](docs/start/scope.md) says which is which. Mods aren't
supported yet.

A game client of our own is planned. `openbc-client` in the source tree isn't a usable client.

## Build and run from source

You need Git, `make` and a C compiler. The full steps, including Windows, are in
[Build from source](docs/host/build-from-source.md).

```bash
git clone https://github.com/SandboxServers/OpenBC.git
cd OpenBC
make server
```

Start the server from the `OpenBC` folder, because it looks for its data and settings in the folder you start it in:

```
./build/openbc-server [options]

Options:
  --no-master        Stay off the public server lists
  --console          Take typed commands: players, kick <name>
  --password <text>  Ask players for this password
  -n <name>          Server name
```

Without `--no-master`, the server announces itself to public master servers. Every option is in
[Command-line options](docs/reference/command-line-options.md).

## Documentation

[The documentation home](docs/README.md) sorts the pages by what you want to do: play, host, look something up,
understand how it works, test it or change it.

## Contribute

Contributions are welcome, and are accepted under the license below. [Contribute to OpenBC](CONTRIBUTING.md) says how.
To report a sensitive problem, read [Report a sensitive problem](SECURITY.md) first. Useful now:

- **Play and report.** Join a server with the stock game and [tell us what went wrong](docs/host/report-a-bug.md).
- **Compare with the original.** [Compare OpenBC with the original](docs/testing/compare-with-the-original.md) says how.
- **Try another system,** such as macOS or another Linux distribution.
- **Read the code** for protocol correctness, edge cases and portability.

Say where a protocol or game rule comes from: a packet capture, a measurement on the original game, a game script or the
pages in `docs/`. Write your own code. Don't paste original or decompiled code into the repository, issues or pull
requests.

Builds must pass without warnings under `-Wall -Wextra -Wpedantic`, on Windows, Linux and macOS. Run `make test` before
you submit, and open an issue before you start a large change.

## Legal

OpenBC is an independent reimplementation of the Bridge Commander multiplayer protocol, created for interoperability. No
copyrighted code or assets are distributed. The server ships with zero original STBC content.

Star Trek, Bridge Commander, and related marks are trademarks of CBS Studios and Paramount Global. This project is not
affiliated with or endorsed by the trademark holders.

## License

Copyright (C) 2026 the OpenBC contributors.

OpenBC is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version. It is
distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. The full text is in [LICENSE](LICENSE).

Code from other projects keeps its own license, see [LICENSE-THIRD-PARTY](LICENSE-THIRD-PARTY). The license covers
OpenBC's own work only: it gives no rights to Star Trek: Bridge Commander, its files or its names, which belong to their
owners.
