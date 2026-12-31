#!/bin/sh
# One command to one server's remote administration.   sh rcon.sh <service> <command words>
# The client runs inside the server's container, where its secret is.
set -eu
cd "$(dirname "$0")"
[ $# -ge 2 ] || { echo "usage: rcon.sh <service> <command words>" >&2; exit 2; }
s=$1
shift
[ -f .env ] || : > .env
. ./common.sh
rcon "$s" "$@"
