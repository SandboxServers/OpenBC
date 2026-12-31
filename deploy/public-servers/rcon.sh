#!/bin/sh
# One command to one server's remote administration.   sh rcon.sh <service> <command words>     (dm tdm uvn def dmx tdmx uvnx dms tdms uvns)
# The client runs inside the server's container, where its secret is.
set -eu
cd "$(dirname "$0")"
[ $# -ge 2 ] || { echo "usage: rcon.sh <service> <command words>" >&2; exit 2; }
s=$1
shift
case $s in dm|tdm|uvn|def|dmx|tdmx|uvnx|dms|tdms|uvns) ;; *) echo "rcon.sh: no server $s" >&2; exit 2 ;; esac
[ -f .env ] || : > .env
. ./common.sh
rcon "$s" "$@"
