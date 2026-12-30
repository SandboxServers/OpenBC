# Back up your server

Keep your own files and a copy of the program and data that work. A newer download isn't the same thing, and old builds
disappear from the build page.

## When you need it

Before an upgrade, and after you change settings or the ban list.

## Steps

1. The simplest backup is a copy of the whole server folder on another drive. On Linux, that's the `OpenBC` folder with
   the program in `build`. Don't put the copy anywhere public: it can hold your password.
2. If you copy only some files, take these:
   - `server.toml`, and any other settings file you use with `--config`.
   - `banlist.txt` and `masterserver.txt`, if you have them.
   - `start.bat` on Windows. On Linux with a service, `/etc/systemd/system/openbc.service`.
   - `openbc-server.exe` (on Linux, `build/openbc-server`), with the `data` and `manifests` folders that came with it.
   - Any modules, manifest or ship data you made yourself.
3. Write down the commit, and on Windows the build run number.
4. Add any logs you want to keep, named `openbc-<date>-<time>.log`.

The server saves no scores or games. They're gone when it stops.

## Check that it works

A backup you haven't restored is a guess. [Rehearse the recovery](restore-drill.md) once.

## Related

- [Files and folders](../reference/files-and-folders.md)

*Applies to the main branch (there are no releases yet), on Windows and Linux.*
