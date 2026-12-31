# Remote administration

The owner of a running server can talk to all players, list them, throw them out, ban
them and start a new round, from a script or a terminal. It is not part of the game's
protocol, and no player sees or needs it.

It is **off** unless the server is given a port and a secret, and it has **no encryption
of its own**: it listens on `127.0.0.1` only, and you reach it through ssh.

## Setting it up

Make a secret of 32 bytes (16 is the least the server takes) and keep it to yourself:

    python -c "import secrets; print(secrets.token_hex(16), end='')" > rcon.secret
    chmod 600 rcon.secret          # Linux and macOS; the server warns otherwise

Start the server with it:

    openbc-server --rcon 22200 --rcon-secret-file rcon.secret

or in `server.toml`, under `[rcon]`: `port`, `secret_file`, `bind`, `allow_public`.
Without a secret file the environment variable `OPENBC_RCON_SECRET` is read and then
removed, so that no program the server starts gets it. The secret cannot be given on the
command line. With a port and no secret, or a short one, the server does not start.

## Using it

On the server's own machine:

    python tools/rcon.py --port 22200 --secret-file rcon.secret status
    python tools/rcon.py --port 22200 --secret-file rcon.secret say "New round in a minute"

From elsewhere, forward the port through ssh and run the same against your own end:

    ssh -L 22200:127.0.0.1:22200 you@your-server

The tool ends with 0 if the command was done, 1 if the server would not, 2 if there was
no answer. It needs Python 3 and nothing else.

| Command | What it does |
|---|---|
| `status` | Build, time up, map, seats taken, round, tick times |
| `players` | One line each: `player NAME`, `captain NAME`, or `other NAME` for a player whose program says it is not the original game |
| `say TEXT` | A chat line to everybody in the game |
| `tell NAME TEXT` | A chat line to one player |
| `kick NAME` | Throws a player or a captain out |
| `ban NAME` or `ban ADDRESS` | Adds the address to the ban list (`--banlist`) and throws out whoever is on it |
| `unban ADDRESS` | Takes that line out of the ban list |
| `end` | Ends the round |
| `restart` | Ends the round if need be and starts the next at once |
| `shutdown SECONDS [TEXT]` | Tells the players, reminds them as the time runs out, and then ends the server (exit 0). 0 to 3600 |
| `shutdown cancel` | Calls it off, and tells the players |
| `password TEXT` / `password none` | The password asked of who joins from now on; players in the game stay. `password` alone says whether there is one. It is not written to the log, and it is not kept over a restart of the server |
| `captains NUMBER` | Another number of computer captains: those in the game leave and the new ones join. `captains` alone says how many. Not kept over a restart of the server |
| `help` | The command words |

A name is typed as `players` shows it: `_` for a space at its end. `--console` takes the
same commands typed into the server's window. Nothing here changes ships, damage or
scores.

The server does not start itself again. For a restart, let whatever runs it do that: a
service manager or a container's restart policy.

A ban is by address, so it takes everybody behind that address with it.

## What protects it

- The secret never goes over the line. The server sends a fresh random number, and the
  client signs it together with the command (HMAC-SHA256). The answer is signed too.
  Each number is good for one command, so nothing overheard can be sent again.
- A wrong try closes the connection and every other from the same address, and nothing is
  heard from there for 1 second, doubling to 30. Over ssh or on the machine itself every
  client has the same address, so a wrong secret holds you off as well.
- At most 4 connections; a line of at most 1024 bytes within 10 seconds; 30 seconds of
  quiet closes. The server never waits for a client.
- Every command goes into the server's log with the time and the address it came from.

**Commands and answers can be read by whoever sees the traffic.** Listening elsewhere than
`127.0.0.1` therefore needs `--rcon-allow-public` (or `allow_public = true`) as well. In a
container, binding `0.0.0.0` inside it with that option and publishing the port on the
host's `127.0.0.1` only is the intended use.

## The protocol

For other clients. The server says `openbc-rcon/1 <nonce>`; the client one line
`<mac> <command>`; the answer is `ok|no <length> <mac> <next nonce>` on a line, then
`<length>` bytes of text. Nonces and MACs are 32 bytes written as 64 hex digits; lines end
in a newline. With the nonces as their 32 bytes:

    command MAC = HMAC-SHA256(secret, "openbc-rcon/1 c" + nonce + command)
    answer MAC  = HMAC-SHA256(secret, "openbc-rcon/1 s" + nonce + next nonce + "ok\n" or "no\n" + text)
