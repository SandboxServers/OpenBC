# Start on Windows sign-in

A shortcut in your Startup folder runs your `start.bat` when you sign in. It isn't a Windows service: OpenBC has none.

## What you get

| | Start on sign-in | A service |
|---|---|---|
| Runs before anyone signs in | No | Yes |
| Has a window you can see and type into | Yes | No |
| Started again if it stops | No | Yes |
| Runs as | you | a set account |

## Prerequisites

A `start.bat` that [works when you double-click it](quickstart-windows.md).

## Set it up

1. Press Windows+R, type `shell:startup` and press Enter.
2. Right-drag your `start.bat` into that folder and choose **Create shortcuts here**. Make a shortcut, not a copy:
   `start.bat` starts the server in the folder the file itself is in.
3. So the PC doesn't sleep during a game, set **Settings**, **System**, **Power** accordingly.

## Check that it works

Sign out and in again. The server's window opens and shows the three startup lines from the
[quickstart](quickstart-windows.md#check-that-it-works).

## Stop it, or turn it off

- **Stop it for now:** press Ctrl+C in its window.
- **Turn off the automatic start:** delete the shortcut from the `shell:startup` folder. You can instead disable it in
  Task Manager's list of startup apps. Your server folder stays as it is.

If you move the server folder, delete the shortcut and make a new one.

## Related

- [Run the server as a service](run-as-a-service.md), for Linux
- [Upgrade and roll back](upgrade-and-roll-back.md)

*Applies to the main branch (there are no releases yet), on Windows. The Startup folder is standard Windows behaviour;
we didn't sign out and in to try it for this page. That `start.bat` works when run from another folder was tried.*
