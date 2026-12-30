#!/bin/sh
# Starts the server in an empty folder of its own, under openbc-logkeep: what the server and
# its computer captains say is kept in /var/log/openbc, within a size and an age.
# The server announces itself to the master servers only with OPENBC_PUBLIC=yes.
set -eu
cd /run/openbc
ln -sfn /opt/openbc/data data
ln -sfn /opt/openbc/manifests manifests
[ "${OPENBC_PUBLIC:-no}" = yes ] || set -- "$@" --no-master
# Remote administration, where there is a secret for it and the image's server has it. It
# listens on the container's network and compose publishes it to the host's 127.0.0.1 only.
[ ! -s /var/openbc/rcon.secret ] || set -- "$@" --rcon 22200 --rcon-bind 0.0.0.0 \
    --rcon-allow-public --rcon-secret-file /var/openbc/rcon.secret
exec /opt/openbc/openbc-logkeep /var/log/openbc openbc-captains.log -- /opt/openbc/openbc-server --config /var/openbc/server.toml --banlist /var/openbc/banlist.txt \
    --no-lan --no-log-file "$@"
