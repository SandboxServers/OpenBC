# Upgrade and roll back

Put each new version in a new folder and keep the old one. To go back, you start the old one again.

## Prerequisites

- Know which version you run. On Linux, `git log -1 --oneline` in the folder shows it. On Windows, it's the build run
  number you wrote down and the date you downloaded the files. The server itself doesn't say.
- A [backup](back-up.md) of your settings.

## Upgrade

1. Stop the server.
2. Get the new version into a new folder.
   - **Windows:** follow steps 1 to 4 of the [quickstart](quickstart-windows.md#steps). Take the files and the program
     at the same time, so they match.
   - **Linux:** from the folder above `OpenBC`:

     ```bash
     git clone https://github.com/SandboxServers/OpenBC.git OpenBC-new
     cd OpenBC-new
     make server
     ```

3. Copy your own files from the old folder: `server.toml`, and `banlist.txt`, `masterserver.txt` and `start.bat` if you
   have them.
4. Start the new one. On Linux with a [service](run-as-a-service.md), rename the folders so the paths stay the same.
   Run this from the folder above them:

   ```bash
   mv OpenBC OpenBC-old
   mv OpenBC-new OpenBC
   sudo systemctl start openbc
   ```

**Check:** read the first lines for `config: warning:`, then join once and see a friend's ship.

## Roll back

Stop the server and start the old folder's copy. With the Linux service, rename the folders back first.

On Windows, update the shortcut in the Startup folder if you made one.

## Related

- [Report a bug](report-a-bug.md), if the new version does something worse.

*Applies to the main branch (there are no releases yet), on Windows and Linux.*

<!-- to revisit when in main: --version with the exact build -->
