# Public test servers

Four servers in containers, one for each game mode, with eight seats for people and eight
computer captains each.

| Service | Name in the browser | Mode | UDP port |
|---|---|---|---|
| `dm` | `OpenBC \| 1.1 \| Map Rotation` | Deathmatch, a new map each round | 22101 |
| `tdm` | `OpenBC \| 1.1 \| Map Rotation` | Team Deathmatch, a new map each round | 22102 |
| `uvn` | `OpenBC \| 1.1 \| Map Rotation` | Faction Deathmatch, a new map each round | 22103 |
| `def` | `OpenBC \| 1.1 \| Space 24/7` | Defenders vs Attackers, only Space | 22104 |
| `dmx` | `OpenBC \| 1.1 \| All Maps` | Deathmatch, every map open at once | 22105 |
| `tdmx` | `OpenBC \| 1.1 \| All Maps` | Team Deathmatch, every map open at once | 22106 |
| `uvnx` | `OpenBC \| 1.1 \| All Maps` | Faction Deathmatch, every map open at once | 22107 |
| `dms` | `OpenBC \| 1.1 \| Space 24/7` | Deathmatch, only Space | 22108 |
| `tdms` | `OpenBC \| 1.1 \| Space 24/7` | Team Deathmatch, only Space | 22109 |
| `uvns` | `OpenBC \| 1.1 \| Space 24/7` | Faction Deathmatch, only Space | 22110 |

The names are the owner's. The original's host menu takes 30 characters for a game's name,
and the longest of these has 28.

**As shipped nothing is public:** the ports are bound to `127.0.0.1` and the servers announce
themselves to no master server.

## On the server

Needs Docker with Compose 2.24 or newer. Build the image of one commit, here or elsewhere:

    sh build.sh <commit>                      # prints the tag
    docker save openbc-server:<tag> | gzip > openbc-server-<tag>.tar.gz
    docker load < openbc-server-<tag>.tar.gz  # on the server

Then, in this folder:

    sh update.sh <tag>
    docker compose ps                         # every service "healthy"

## Going public

Put these two lines into `.env` beside `compose.yaml`, then `docker compose up -d`:

    OPENBC_BIND=<the host's own LAN address>
    OPENBC_PUBLIC=yes

Bind them to that one address, not to all: other programs on the host, such as games of a test
farm, then cannot reach them over another. Apply the network rules first (below), and forward the
UDP ports of those that run to that address.

## Settings

| Where | What |
|---|---|
| `settings/server.toml` | Shared by all: round length, and `torpedo_fix = false`, so that a stock game joining is asked nothing |
| `settings/banlist.txt` | What each server's own ban list starts from; after that `ban` and `unban` change the server's own |
| `.env` | `OPENBC_SERVERS` (which run: `dm tdm uvn def`), `OPENBC_MAPS` (`1,2,…,9`: a new map each round; empty: one map), `OPENBC_LOG_FLOOD_CAP` (`yes`), `OPENBC_NAMED_SHOTS_AFTER` (`1900`: from there on a stock game gets distant shots silently, so that [a long battle ends it much later](../../docs/play/unusual-behaviour.md#the-game-that-closes-in-a-long-battle); empty: never), `OPENBC_BIND`, `OPENBC_PUBLIC`, `OPENBC_LOG_DAYS`, `OPENBC_LOG_MB`, `OPENBC_PORT_DM` (`_TDM`, `_UVN`, `_DEF`), `OPENBC_SETTINGS` |
| `telemetry.env` | `OPENBC_TELEMETRY_PASSWORD`, `OPENBC_TELEMETRY_KEY` and the like. Never in the repository |

`OPENBC_MAPS` and `OPENBC_LOG_FLOOD_CAP` need a server that has `--maps` and `--log-flood-cap`.
An image without them starts all the same, and `docker compose logs` says what was left out.

**Restarts for age.** While somebody is always on a server, the game time it hands to joining
players keeps growing, and the original counts it more coarsely after some days. `restart.sh`
restarts a server that has been up two days as soon as no person is on it, and after five days at
a round's end with the players told; one server at a time, never during an update
(`OPENBC_RESTART_AFTER_HOURS`, `OPENBC_RESTART_LATEST_HOURS`). Run it from the crontab of a user
who may use Docker:

    */10 * * * * sh /path/to/public-servers/restart.sh >> /path/to/public-servers/restart.log 2>&1

**Three servers share each name.** The list shows the game mode beside it; here, in logs, in
`status.sh` and in telemetry (`service=` tag) a server goes by its service's short name.

**Which run** is what `OPENBC_SERVERS` in `.env` names; unset, it is `dm tdm uvn def`. All ten:

    OPENBC_SERVERS="dm tdm uvn def dmx tdmx uvnx dms tdms uvns"

Each needs its own `secrets/<service>/rcon.secret` and its UDP port forwarded. The six beyond the
first four are behind compose profiles, so a bare `docker compose up -d` does not start them;
`docker compose up -d <service>` or `update.sh` does. The "All Maps" servers need an image whose
server has `--all-maps`: with an older one, and `OPENBC_PUBLIC=yes`, they refuse to start, so a
rollback to such an image leaves them down.

`update.sh` puts every named server on one image. One that an override file gives another `image:`
is left alone, and said.

**To open one server only,** set `OPENBC_SERVERS=dm` in `.env` and start with `sh update.sh`, not
with a bare `docker compose up -d`, which starts all four; with `OPENBC_PUBLIC=yes` all four
would announce themselves.

A change to the settings takes effect at the next `docker compose restart`, which cuts off
whoever is playing. `OPENBC_SETTINGS=./settings-private` is for test servers of our own: there
a joining stock game is offered the torpedo fix.

Telemetry is off until `[telemetry]` in `server.toml` names a store (the lines are there,
commented out). Leave `personal = false`: names, addresses and message contents are then
hashed.

## Logs

The server's lines and the captains' are kept in a volume of each service, within an age and
a size: `OPENBC_LOG_DAYS` (30) and `OPENBC_LOG_MB` (1024, per server). **They hold players'
names and addresses.** `docker compose logs` shows only start-up failures and crashes; to
read the log:

    docker compose exec dm sh -c 'tail -n 100 "$(ls /var/log/openbc/openbc-*.log | tail -n 1)"'

With eight captains fighting and nobody else in, a server wrote 15 to 20 MB a day (measured
over five minutes), so 1024 MB holds about 50 days and the age is the limit that counts.
People add to it. Somebody who makes a server talk can fill no more than the size, and then
the oldest lines go early. Old files are only deleted while the container runs.

## What the containers may do

An ordinary user, a read-only root, no capabilities, no new privileges, 256 MB, one
processor, 64 processes. Each can write its log volume and 8 MB of memory. The servers are
on a Docker network of their own and cannot reach each other.

Docker alone does not keep them off the host's networks. **Run as root on the host, once:**

    sh firewall.sh apply

It lets them reach the internet and, if set, the telemetry, and nothing on a private network
or on the host. Set `OPENBC_BLOCK` in `firewall.env` to any public ranges of the same site,
and `OPENBC_TELEMETRY=<address>:<port>`.
`OPENBC_KEEP_OUT_UID=<user id>` keeps that user's programs on the host from reaching the
servers or their remote administration, for a test farm whose games run on the host's network.
It does not cover a game port published on a loopback address.

`apply` also installs `openbc-firewall.service`, which sets the rules at every boot before Docker
starts, from its own copy in `/etc/openbc-firewall`; run `apply` again after changing a setting.
There is no moment without rules: the new ones replace the old in one step, and what fails on
the way leaves the containers cut off or with the rules they had. `sh firewall.sh remove` takes
rules and unit away. It adds three chains, `OPENBC-OUT`, `OPENBC-HOST` and `OPENBC-KEEP`,
and a jump into each for the servers' own subnet; on a host that runs other services, compare `iptables-save` before
and after.

## Updating, and going back

    sh build.sh <commit>
    sh update.sh <tag>        # players are told; each server moves when its round ends
    sh rollback.sh            # back to the image before, at once, after a last word

`update.sh` moves empty servers at once. Where people are playing it tells them, again every two
minutes, and waits for the round's end, up to `OPENBC_WAIT_MINUTES` (25). `--anyway` moves all at
once. Run it again if it gave up: it takes only the servers still on another image.

**Telling players needs remote administration**, which needs an image whose server has it, and a
secret. The host needs no Python: the client is in the image.

    for s in dm tdm uvn def dmx tdmx uvnx dms tdms uvns; do   # one secret for each server, never shown
        mkdir -p secrets/$s && (umask 077 && openssl rand -hex 32 > secrets/$s/rcon.secret)
        sudo chown 10801 secrets/$s/rcon.secret && sudo chmod 400 secrets/$s/rcon.secret
    done

Only the server's user can read a secret. `update.sh`, `restart.sh` and `rcon.sh` run the client inside the running
container, which needs no more than the right to use Docker:

    sh rcon.sh dm status
    sh rcon.sh dm say "Back in a minute"

`shutdown` over remote administration ends the server, and compose starts it again at once: it is
a restart, and a number of captains or a password set by command is lost with it. To stop a
server use `docker compose stop dm`.

Each server then takes commands on the host's `127.0.0.1`, TCP 22211 to 22220
(`OPENBC_RCON_PORT_DM` and so on). It is not encrypted: reach it through ssh. Without it,
`update.sh` refuses while people are playing.

## Health

Every 30 s each server is asked what a server browser asks. A server that crashes is started
again. One that has not answered three times running is ended by the health check and started
again, about a minute and a half after it stopped answering.

    sh status.sh      # per server: health, ends nobody asked for, and how many were hangs

## Tests

    sh test_logkeep.sh        # Linux: the log keeper's limits, signals and exit status
    sh test_entrypoint.sh     # what the server is started with, newer and older
    sh test_update.sh         # an update tells the players first, or does nothing
    sh test_restart.sh        # who is restarted for age, and when not
    sh test_firewall.sh       # Docker: the network rules, on a made-up network

`tests/test_client_fix.c` starts a server with `settings/server.toml` and holds that a
joining game is asked nothing.

For a trial on a PC where other servers or tests run, set the `OPENBC_PORT_...` of those that run to
31801 to 31804 (the tests use ports below that).
