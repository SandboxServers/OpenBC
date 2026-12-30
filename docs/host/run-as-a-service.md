# Run the server as a service

A Linux service starts your server with the PC and starts it again if it fails. OpenBC has no Windows service; on
Windows you can [start it when you sign in](windows-sign-in.md).

## Prerequisites

- A Linux PC that uses systemd.
- A server that [works when you start it yourself](quickstart-linux.md). Stop it first, so the port is free.

## Set it up

1. Create the service file:

   ```bash
   sudo nano /etc/systemd/system/openbc.service
   ```

2. Paste this. Replace `<user>` with your user name, and change the paths if your `OpenBC` folder is elsewhere.

   ```ini
   [Unit]
   Description=OpenBC server
   Wants=network-online.target
   After=network-online.target

   [Service]
   User=<user>
   WorkingDirectory=/home/<user>/OpenBC
   ExecStart=/home/<user>/OpenBC/build/openbc-server --no-master --no-log-file
   Restart=on-failure

   [Install]
   WantedBy=multi-user.target
   ```

   `WorkingDirectory` matters: the server looks there for its files, and doesn't start without them. Remove
   `--no-master` for a [listed server](public-or-private.md), and check that `server.toml` doesn't say `public = false`.

3. Start it now and at every boot:

   ```bash
   sudo systemctl daemon-reload
   sudo systemctl enable --now openbc
   ```

## Check that it works

```bash
systemctl status openbc
sudo journalctl -u openbc -b
```

The status says `active (running)`, and the journal shows the three startup lines from the
[quickstart](quickstart-linux.md#check-that-it-works).

Then restart the PC and run the two commands again. That shows the server comes back by itself.

## Stop, start and restart

```bash
sudo systemctl stop openbc
sudo systemctl start openbc
sudo systemctl restart openbc
```

Stopping tells the players first. A restart ends the running game, and scores aren't kept. Restart after you change
`server.toml`. A service takes no typed commands, so you can't `kick`; use the
[ban list](passwords-and-bans.md#refuse-the-next-join) to keep somebody out from their next join.

## Where the output goes

With `--no-log-file`, everything the server prints goes to the system's journal: the startup lines, the log and error
messages. To follow it, or to copy one day's lines without dates and your PC's name:

```bash
sudo journalctl -u openbc -f
sudo journalctl -u openbc --since today -o cat
```

## If it doesn't stay running

When the server can't start, for example because the port is taken or the settings are wrong, systemd tries a few times
and then gives up. The journal says why. Fix the cause, then:

```bash
sudo systemctl reset-failed openbc
sudo systemctl start openbc
```

## Turn it off again

```bash
sudo systemctl disable --now openbc
```

To remove it altogether, delete `/etc/systemd/system/openbc.service` and run `sudo systemctl daemon-reload`. You can
then start the server by hand as in the [quickstart](quickstart-linux.md), from the same folder.

## Related

- [Read the log](read-the-log.md)
- [Upgrade and roll back](upgrade-and-roll-back.md)

*Applies to the main branch (there are no releases yet), on Linux. The unit file passed `systemd-analyze verify`, and
starting, restarting, stopping and the journal were tried with a temporary user service under WSL. Start at boot wasn't
tried.*
