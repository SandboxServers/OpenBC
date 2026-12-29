# Back up your server

You only need to copy your own files. Everything else can be downloaded again.

## When you need it

Before an upgrade, and after you change settings or the ban list.

## Steps

Copy these from the server folder to another drive or a cloud folder:

- `server.toml`, and any other settings file you use with `--config`. It may hold your password.
- `banlist.txt` and `masterserver.txt`, if you have them.
- `start.bat` on Windows. On Linux with a service, `/etc/systemd/system/openbc.service`.
- Any manifest or ship data you made yourself, under `manifests` and `data`.
- Logs you want to keep, named `openbc-<date>-<time>.log`.

The server saves no scores or games. They're gone when it stops.

## Check that it works

Put the files into a [fresh copy](upgrade-and-roll-back.md) and start it. Your server name appears in the first lines.

## Related

- [Files and folders](../reference/files-and-folders.md)

*Applies to the main branch (there are no releases yet), on Windows and Linux.*
