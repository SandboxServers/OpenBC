# Report a bug

A good report lets someone else make the fault happen. Send it as
[a new issue on GitHub](https://github.com/SandboxServers/OpenBC/issues/new/choose) and choose **Bug Report**. You need
a free GitHub account. An issue is public.

First check [Differences from the original server](../play/differences-from-the-original.md).

## Steps

1. If you can, make it happen again with `-v` added to the command that starts the server.
2. Copy the form below into the issue and fill it in. An issue is public, so take the password out of the start command
   first: write `--password ***`.
3. Attach a cleaned copy of the log. See [Collect an incident report](incident.md) and
   [Privacy and telemetry](privacy-and-telemetry.md). Don't attach game files.

```text
## Description

## Environment
- Server commit (on Windows, also the build run number):
- Server system:
- Game: stock 1.1, or mod and version:
- Command that started the server, without the password:
- Game mode, star system, map:

## Players
- A (role, ship):
- B (role, ship):

## Steps to Reproduce
1.
2.

## Times
- Server log time (time since start):
- Clock time, and time zone:

## Expected Behavior

## Actual Behavior
- On A's screen:
- On B's screen:
- In the server log:

## Attached
- Cleaned log lines; settings with the password removed
```

## Check that it works

Read it as a stranger would. It should say how to make the fault happen, and what each player saw.

*Applies to the main branch (there are no releases yet), on Windows and Linux.*
