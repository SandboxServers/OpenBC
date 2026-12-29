# Report a bug

A good report lets someone else see what you saw. Send it as
[a new issue on GitHub](https://github.com/SandboxServers/OpenBC/issues/new/choose). You need a free GitHub account.

## When you need it

The server crashes, or something happens that the original game doesn't do. Check
[Differences from the original server](../play/differences-from-the-original.md) first.

## Steps

1. Make it happen again, with `-v` added to the command that starts the server.
2. Note the time, the game mode, the star system and each player's ship.
3. Note your version: on Linux, `git log -1 --oneline`; on Windows, the build run number and download date.
4. Copy the log file of that run.
5. Remove players' addresses, names and chat from the copy, and any password from a copy of `server.toml`.
6. Choose **Bug Report** and write:
   - what you did, step by step
   - what you expected, and what happened on each player's screen
   - the version, your system, and whether any game was modded
   - the command that started the server
7. Attach the log and your settings.

An issue is public. Don't attach game files.

## Check that it works

Read your report as a stranger would. It should say how to make the fault happen.

## Related

- [Read the log](read-the-log.md)

*Applies to the main branch (there are no releases yet), on Windows and Linux.*
