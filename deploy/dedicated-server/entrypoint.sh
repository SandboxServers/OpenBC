#!/bin/sh
# Starts the server in an empty folder of its own, under openbc-logkeep: what the server and
# its computer players say is kept in /var/log/openbc, within a size and an age.
# The server announces itself to the master servers only with OPENBC_PUBLIC=yes.
set -eu
home=${OPENBC_HOME:-/opt/openbc}
settings=${OPENBC_SETTINGS_FOLDER:-/var/openbc}
secret=${OPENBC_SECRET_FOLDER:-/run/openbc-secret}/rcon.secret      # this server's own
state=${OPENBC_STATE_FOLDER:-/var/lib/openbc}                       # what the server writes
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
[ -z "${OPENBC_GAME_PORT:-}" ] || set -- "$@" -p "$OPENBC_GAME_PORT"
# A public server runs only the script files listed for its mod. (The arguments here are the
# service's own; settings can say the same in server.toml.)
if [ "${OPENBC_PUBLIC:-no}" = yes ]; then
    # The key may be quoted, dotted (data.key) or in an inline table; a comment says nothing.
    said() { case " $* " in *" $flag "*) return 0 ;; esac
             q="[\"']?"
             sed 's/#.*//' "$settings/server.toml" 2>/dev/null |
                 grep -Eq "(^|[{,.[:space:]])$q$key$q[[:space:]]*=$value"; }
    flag=--allow-unknown-scripts key=allow_unknown_scripts value='[[:space:]]*true'
    if said "$@"; then
        echo "entrypoint: a public server must not allow unknown scripts" >&2
        exit 1
    fi
    flag=--scripts key=scripts value=
    if [ "${OPENBC_MODDED:-no}" = yes ] && ! said "$@"; then
        echo "entrypoint: a public modded server without its mod's scripts (--scripts)" >&2
        exit 1
    fi
fi
# The maps a round each, by number.
if [ -n "${OPENBC_MAPS:-}" ] && knows --maps; then set -- "$@" --maps "$OPENBC_MAPS"; fi
# Every map at once, in the players' warp menu.
if [ "${OPENBC_ALL_MAPS:-no}" = yes ] && knows --all-maps; then
    set -- "$@" --all-maps
fi
# Such a server's name says so: it is not to be on the public list without it.
if [ "${OPENBC_PUBLIC:-no}" = yes ] && [ "${OPENBC_ALL_MAPS:-no}" = yes ]; then
    case $help in
        *"--all-maps "*) ;;
        *) echo "entrypoint: this image's server has no --all-maps: not announced under that name" >&2
           exit 1 ;;
    esac
fi
# From this count on, a stock game that has taken in that much gets distant shots silently,
# so that a long battle ends it much later.
if [ -n "${OPENBC_NAMED_SHOTS_AFTER:-}" ] && knows --named-shots-after; then
    set -- "$@" --named-shots-after "$OPENBC_NAMED_SHOTS_AFTER"
fi
# A line that repeats is held back, so that a talkative client cannot fill the log.
if [ "${OPENBC_LOG_FLOOD_CAP:-no}" = yes ] && knows --log-flood-cap; then
    set -- "$@" --log-flood-cap
fi
# A server without the log cap also lacks the defences that came with it: it is not to be
# announced to everybody.
if [ "${OPENBC_PUBLIC:-no}" = yes ]; then
    case $help in
        *"--log-flood-cap "*) ;;
        *) echo "entrypoint: this image's server has no --log-flood-cap: too old to be public" >&2
           exit 1 ;;
    esac
fi
# Remote administration, where there is a secret for it. It listens on the container's
# network and compose publishes it to the host's 127.0.0.1 only.
if [ -s "$secret" ] && knows --rcon; then
    set -- "$@" --rcon 9000 --rcon-bind 0.0.0.0 --rcon-allow-public \
        --rcon-secret-file "$secret"
fi
# The ban list is written by the server (rcon ban), so it lives in its own volume. It starts
# as a copy of the one in the settings.
if [ ! -e "$state/banlist.txt" ] && [ -e "$settings/banlist.txt" ]; then
    cat "$settings/banlist.txt" > "$state/banlist.txt"
fi
exec "$home/openbc-logkeep" /var/log/openbc openbc-captains.log -- "$home/openbc-server" \
    --config "$settings/server.toml" --banlist "$state/banlist.txt" --no-lan --no-log-file "$@"
