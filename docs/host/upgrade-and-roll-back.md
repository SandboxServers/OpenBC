# Upgrade and roll back

Put the new version in a new folder, try it there, and keep the old folder. To go back, you start the old one again.

## Prerequisites

- Know which commit you run. On Linux, `git log -1 --oneline` in the folder shows it. On Windows, it's the commit and
  build run number you wrote down. The server itself doesn't say.
- A [backup](back-up.md).
- A list of what you changed yourself: settings, ban list, `start.bat` or service file, your own data, manifest or
  modules.

## Get the new version

Each program goes with the `data` and `manifests` of its own commit. Downloading two things at the same time doesn't
make them match.

- **Windows:** follow steps 1 to 3 of the [quickstart](quickstart-windows.md#steps), into a new folder.
- **Linux:** from the folder above `OpenBC`:

  ```bash
  git clone https://github.com/SandboxServers/OpenBC.git OpenBC-new
  cd OpenBC-new
  git rev-parse --short HEAD
  make server
  ```

Write down the new commit.

## Bring your changes over

Copy your own files from your list into the new folder. Compare `server.toml` before you replace it, because keys can
change between commits:

```bash
diff ../OpenBC/server.toml server.toml
```

On Windows, use `fc` with the two files' paths.

## Try it before you switch

Start the new one beside the old one, on another port, and run the test you'd run for a new server:

```bash
./build/openbc-server --no-master --no-lan -p 22102
```

On Windows, run `.\openbc-server.exe --no-master --no-lan -p 22102` in the new folder. Join it from the game's LAN
search.

Switch only if all of these hold:

- the three startup lines are right, and there is no `config: warning:` you don't understand
- a player who got in before still gets in
- two players see each other's ship and watch it turn

## Switch

Stop both. Then start the new one as you usually do. On Linux with a [service](run-as-a-service.md), swap the folder
names so the paths stay the same. Run this from the folder above them:

```bash
sudo systemctl stop openbc
mv OpenBC OpenBC-old
mv OpenBC-new OpenBC
sudo systemctl start openbc
```

On Windows, if you [start on sign-in](windows-sign-in.md), make the shortcut again from the new folder's `start.bat`.

## Roll back

Decide beforehand what sends you back: a player who can't join or can't see others, a server that stops by itself, or
something that worked and no longer does.

Stop the server and start the old folder's copy. With the Linux service:

```bash
sudo systemctl stop openbc
mv OpenBC OpenBC-new
mv OpenBC-old OpenBC
sudo systemctl start openbc
```

Keep the new folder's log, and [report what went wrong](report-a-bug.md).

*Applies to the main branch (there are no releases yet), on Windows and Linux.*

<!-- to revisit when in main: --version with the exact build -->
