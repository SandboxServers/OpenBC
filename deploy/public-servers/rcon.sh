#!/bin/sh
# One command to one server's remote administration.   sh rcon.sh <dm|tdm|uvn|def> <command words>
# The secret is read through the running container and goes to rcon.py in its environment.
set -eu
cd "$(dirname "$0")"
[ $# -ge 2 ] || { echo "usage: rcon.sh <service> <command words>" >&2; exit 2; }
s=$1
shift
case $s in dm) n=1 ;; tdm) n=2 ;; uvn) n=3 ;; def) n=4 ;; *) echo "rcon.sh: no server $s" >&2; exit 2 ;; esac
port=$(sed -n "s/^OPENBC_RCON_PORT_$(echo "$s" | tr a-z A-Z)=//p" .env 2>/dev/null | tail -1)
rcon_py=rcon.py
[ -f "$rcon_py" ] || rcon_py=../../tools/rcon.py
secret=$(docker compose exec -T "$s" cat /run/openbc-secret/rcon.secret)
OPENBC_RCON_SECRET=$secret exec python3 "$rcon_py" --port "${port:-2221$n}" "$@"
