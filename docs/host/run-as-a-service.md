# Run the server as a service

A service starts your server with the PC and restarts it if it fails. On Linux, use systemd. OpenBC has no Windows
service, so on Windows you can start it when you sign in.

## Prerequisites

A server that [works when you start it yourself](README.md). Stop it first, so the port is free.

## Linux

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

   `WorkingDirectory` matters: the server looks there for its files. `--no-log-file` leaves the log to the system's
   journal. Remove `--no-master` for a [public server](public-or-private.md).

3. Start it now and at every boot:

   ```bash
   sudo systemctl daemon-reload
   sudo systemctl enable --now openbc
   ```

**Check:** `systemctl status openbc` says `active (running)`. `journalctl -u openbc -f` shows the log.

`sudo systemctl stop openbc` stops it and tells the players first. A service takes no typed commands, so you can't
`kick`.

## Windows

1. Press Windows+R, type `shell:startup` and press Enter.
2. Right-drag your `start.bat` into that folder and choose **Create shortcuts here**.
3. Set the PC not to sleep, in **Settings**, **System**, **Power**.

The server now starts when you sign in, in a window you can see and type into. It doesn't start before you sign in,
and it isn't restarted if it stops.

**Check:** sign out and in again. The server's window opens.

*Applies to the main branch (there are no releases yet), on Windows and Linux.*

<!-- to revisit when in main: server.toml setting: unlisted but found at home -->
