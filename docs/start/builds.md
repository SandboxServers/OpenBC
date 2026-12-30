# Choose a compatible build and data set

Take the server program and the files around it from the same commit, and keep that pair until a newer one works for you.

## What has to match

| Part | What it is |
|---|---|
| `openbc-server` | the program |
| `data/vanilla-1.1/` | ship and projectile figures for the stock game |
| `manifests/vanilla-1.1.json` | fingerprints of the game files a player must have |
| `server.toml` | your settings; keys can change between commits |

There are no releases yet, so there's no single download that holds all of these, and no version number that tells two
builds apart. The server prints `OpenBC Server v0.1.0` whichever commit it was built from. Write the commit down
yourself.

## Linux and macOS

You build from the source, so the program and files match.

```bash
git clone https://github.com/SandboxServers/OpenBC.git
cd OpenBC
make server
git rev-parse --short HEAD
```

The last command prints the commit. Note it. For the other steps, see
[Build from source](../host/build-from-source.md).

## Windows

Choose the build first, then get the files for that build. Don't take the newest source and an older program.

1. Open [the OpenBC build page](https://dev.azure.com/SandboxServers/abc3817e-92a1-4130-8fc9-df7d40653ecc/_build?definitionId=11).
2. Open the newest run of the `main` branch in which the Windows job succeeded. Note the run's number and the commit it
   was built from.
3. Download the `openbc-windows` artifact from that run.
4. Download `https://github.com/SandboxServers/OpenBC/archive/<commit>.zip`, where `<commit>` is the commit from step 2.
5. Extract both. Copy `openbc-server.exe` into the source folder, next to `server.toml`.

We haven't checked that the build page offers downloads to somebody who isn't signed in. If there's nothing to download,
[build the program yourself](../host/build-from-source.md#windows).

## Keep the pair that works

The build page keeps old builds only for a while, so don't count on downloading one again. Before you change versions,
keep the whole old folder, not only the program. See [Upgrade and roll back](../host/upgrade-and-roll-back.md).

## Players' game

The data and manifest that ship with OpenBC are for Bridge Commander 1.1 with unchanged files. Another version hasn't been
tried ([JOIN-19](../validation/pages/checks/JOIN-19.md)). Mods aren't supported; see
[Compatibility](../play/compatibility.md#mods).

## Related

- [Host and play one verified game](first-game.md)
- [What works on this build](scope.md)

*Applies to the main branch. The build steps are read from `azure-pipelines.yml`.*
