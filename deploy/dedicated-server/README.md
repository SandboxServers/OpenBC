# Dedicated servers in containers

OpenBC servers for stock Bridge Commander clients, each in a container of its own, on a Linux
host with Docker and Compose. `compose.yaml` holds two examples to start from.

## What each container does

- Runs read-only, as an unprivileged user (uid 10900), with no capabilities and with limits on
  memory, processor and processes. The servers cannot reach each other.
- Keeps its log within an age and a size (`OPENBC_LOG_DAYS`, `OPENBC_LOG_MB`). **Logs hold
  players' addresses.**
- Is checked every half minute; a server that stops answering is restarted.
- Announces itself to the master servers only with `OPENBC_PUBLIC=yes`. It then refuses an image
  whose server has no log flood cap, and unknown scripts.

## Start

Make each server a secret for its administration first: a container started without the folder
leaves one owned by root behind.

    for s in deathmatch teams; do
        mkdir -p secrets/$s && (umask 077 && openssl rand -hex 32 > secrets/$s/rcon.secret)
        sudo chmod 400 secrets/$s/rcon.secret && sudo chmod 700 secrets/$s
        sudo chown -R 10900 secrets/$s
    done

(Started already? `sudo chown -R "$USER" secrets`, then the lines above, then
`docker compose restart`.)

The ports are published on `127.0.0.1`, and nothing is announced, unless a file `.env` says so.
To serve others, write it before the first start:

    OPENBC_BIND=<the host's own address to serve on>
    OPENBC_PUBLIC=yes

Then

    sh build.sh <commit>                     # an image of that commit, tagged with its short name
    sh update.sh <tag>                       # starts every server on it
    sh status.sh                             # one line a server

and forward each server's UDP game port to that address. After a later change to `.env`, apply it
with `docker compose up -d`, which restarts the servers it changes.

## Your servers

A server is one block in `compose.yaml`. To add one, copy a block and change:

| What | Where |
|---|---|
| Name in the server list | `-n` under `command` |
| Game mode | `-m`: `Mission1` Deathmatch, `Mission2` Team Deathmatch, `Mission3` Factions, `Mission5` Starbase |
| Seats and computer players | `--max`, `--captains` |
| Game port | `OPENBC_GAME_PORT` and `ports` (the same number) |
| Administration port | the `127.0.0.1:...:9000/tcp` entry |
| Volumes and secret folder | the block's own name, also in the `volumes:` list at the end |
| Maps | `OPENBC_MAPS` for a new one each round, or `--system <n>` for one; `OPENBC_ALL_MAPS: "yes"` for all at once, if the server has it |

`settings/server.toml` is shared: round length and whatever else
[server.toml](../../docs/reference/server-toml.md) knows. `settings/banlist.txt` is what each
server's own ban list starts from. A change to the settings takes effect at the next
`docker compose restart`, which cuts off whoever is playing.

In `.env`: `OPENBC_SERVERS` names those the scripts handle (default: all),
`OPENBC_NAMED_SHOTS_AFTER` (for example `1900`) sends stock games distant shots silently, so that
[a long battle ends them much later](../../docs/play/unusual-behaviour.md#the-game-that-closes-in-a-long-battle).

## Administration

With the secrets made at the start:

    sh rcon.sh deathmatch status
    sh rcon.sh deathmatch say "Back in a minute"

The commands are in [Remote administration](../../docs/guides/remote-administration.md). The port
is also published on the host's `127.0.0.1` for a client of your own; it is not encrypted, so
reach it from elsewhere through `ssh -L` only. `shutdown` ends the server and compose starts it
again; to stop one use `docker compose stop <service>`.

## A newer image

    sh build.sh <commit>
    sh update.sh <tag>           # players are told; each server moves when its round ends or is empty
    sh rollback.sh               # back to the image before, at once

`--anyway` after the tag moves all at once after a last word. A server that an override file gives
another `image:` is left alone.

## Restarts for age

While somebody is always on a server, the game time it hands to joining players keeps growing, and
the original counts it more coarsely after some days. `restart.sh` restarts a server that has been
up two days once nobody is on it, and after five days at a round's end with the players told, one
at a time (`OPENBC_RESTART_AFTER_HOURS`, `OPENBC_RESTART_LATEST_HOURS`):

    */10 * * * * sh /path/to/dedicated-server/restart.sh >> /path/to/dedicated-server/restart.log 2>&1

## Network rules (optional, as root)

    sh firewall.sh apply         # and `show`, `remove`

**Not yet tried on a real host.** The rules have run only in a throwaway container with its own
network namespaces (`test_firewall.sh`). Try them on a machine you can still reach another way.

The rules let the containers answer players and reach the internet, and keep them away from the
host and from private networks: a server that somebody broke into gets no further. `apply` also
installs a unit that puts them back before Docker at every start of the host. Set in the
environment when applying: `OPENBC_BLOCK` (further networks to keep out of),
`OPENBC_TELEMETRY=<address>:<port>`, and `OPENBC_KEEP_OUT_UID=<user id>` with
`OPENBC_RCON_PORTS=<first:last>` (default 23201:23208) to keep that user's programs on the host
away from the servers and their administration ports. If the rules cannot be set at a start of
the host, Docker and its containers start without them, so look after each restart:
`systemctl is-active openbc-firewall`.

The server answers questions from 127.0.0.0/8 without limit, so that its own health
check gets through a flood. That relies on the host not accepting packets from outside
that claim such an address: leave `net.ipv4.conf.*.route_localnet` at 0, the kernel's
default. With it set to 1, forged packets could get past the reply limit.

## Tests

    sh test_entrypoint.sh     # what the server is started with
    sh test_probe.sh          # what the health check and the scripts hear (Linux)
    sh test_logkeep.sh        # the log keeper's limits, signals and exit status (Linux)
    sh test_update.sh         # an update tells the players first, or does nothing
    sh test_restart.sh        # who is restarted for age, and when not
    sh test_firewall.sh       # the network rules, in a throwaway privileged container
