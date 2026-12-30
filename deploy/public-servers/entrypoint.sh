#!/bin/sh
# Starts the server in an empty folder of its own, under openbc-logkeep: what the server and
# its computer captains say is kept in /var/log/openbc, within a size and an age.
# The server announces itself to the master servers only with OPENBC_PUBLIC=yes.
set -eu
home=${OPENBC_HOME:-/opt/openbc}
settings=${OPENBC_SETTINGS_FOLDER:-/var/openbc}
cd "${OPENBC_RUN_FOLDER:-/run/openbc}"
ln -sfn "$home/data" data
ln -sfn "$home/manifests" manifests

# Some settings need a server that knows the option; one that does not would refuse to
# start. It is left out then, and said.
help=$("$home/openbc-server" --help 2>&1 || true)
knows() {
    case $help in *"$1 "*) return 0 ;; esac
    echo "entrypoint: this image's server has no $1: that setting does nothing" >&2
    return 1
}

[ "${OPENBC_PUBLIC:-no}" = yes ] || set -- "$@" --no-master
# The maps a round each, by number.
if [ -n "${OPENBC_MAPS:-}" ] && knows --maps; then set -- "$@" --maps "$OPENBC_MAPS"; fi
# A line that repeats is held back, so that a talkative client cannot fill the log.
if [ "${OPENBC_LOG_FLOOD_CAP:-no}" = yes ] && knows --log-flood-cap; then
    set -- "$@" --log-flood-cap
fi
# Remote administration, where there is a secret for it. It listens on the container's
# network and compose publishes it to the host's 127.0.0.1 only.
if [ -s "$settings/rcon.secret" ] && knows --rcon; then
    set -- "$@" --rcon 22200 --rcon-bind 0.0.0.0 --rcon-allow-public \
        --rcon-secret-file "$settings/rcon.secret"
fi
exec "$home/openbc-logkeep" /var/log/openbc openbc-captains.log -- "$home/openbc-server" \
    --config "$settings/server.toml" --banlist "$settings/banlist.txt" --no-lan --no-log-file "$@"
