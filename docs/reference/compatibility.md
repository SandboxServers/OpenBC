# Version and platform matrix

The server is built for Windows, Linux and macOS from one commit, but only Windows and Linux have been run by hand.

There are no releases. The version number is 0.1.0 for every build; the commit that `--version` prints beside it tells
builds apart. A row
here holds for main at `3d4c0b7f`, as of 2026-12-29. For what players can do, see
[Compatibility](../play/compatibility.md).

## What the words mean

| Word | Meaning |
|---|---|
| Built | The online build compiles it, per [`azure-pipelines.yml`](../../azure-pipelines.yml). |
| Run | We have run it and played or tested against it. |
| Supported | The project's rule is that all code builds and runs on all three. There's no release and no support promise. |

## Platforms

| Platform | Built | Run | Notes |
|---|---|---|---|
| Windows | yes | yes | A 32-bit program, built with MinGW. |
| Linux | yes | yes | Also run under WSL. |
| macOS | yes | not by hand | The online build runs the tests. Nobody has joined it with a game. |

## Game

| Part | Value | State |
|---|---|---|
| Game version | Bridge Commander 1.1 | The only one the manifest and data are made for. Others are not tried ([JOIN-19](../validation/pages/checks/JOIN-19.md)). |
| Data set | `data/vanilla-1.1/` | For the unchanged game. |
| Manifest | `manifests/vanilla-1.1.json` | For the unchanged game. |
| Mods | none shipped; made from your install with `tools/mod_data.py` | Experimental. See [Compatibility](../play/compatibility.md#mods). |

## Keep a matching set

Program, data, manifest and settings file belong to one commit. `--version` prints the program's commit; the data files
don't say theirs, so write it down with your copy. See [Choose a compatible build](../start/builds.md).

## Related

- [Build the server from source](../host/build-from-source.md)
- [Profile metadata and schema](profile-format.md)

*Applies to the main branch. There are no releases yet.*
