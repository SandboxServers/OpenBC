# What update.sh and restart.sh share. Sourced from the folder they are in, after .env exists.

# One of them at a time: two would restart two servers at once. "lock wait" waits its turn,
# "lock try" fails when another holds it.
lock() {
    command -v flock >/dev/null 2>&1 || return 0
    exec 9> .lock
    if [ "$1" = try ]; then flock -n 9; else flock -w 3600 9; fi
}
setting() { v=$(sed -n "s/^$1=//p" .env); echo "${v:-$2}"; }
# rcon <service> <command words>: the answer; fails, saying why on stderr, where the server
# cannot be administered. The client runs inside the server's own container: the secret stays
# there, and the host's firewall rules (OPENBC_KEEP_OUT_UID) are not in the way.
rcon() {
    name=$1
    shift
    docker compose exec -T "$name" python3 /opt/openbc/rcon.py --port 9000 \
        --secret-file /run/openbc-secret/rcon.secret "$@"
}
running_on() {      # the image a service runs, nothing if it does not run
    id=$(docker compose ps -q "$1" 2>/dev/null) || return 0
    [ -z "$id" ] || docker inspect -f '{{if .State.Running}}{{.Config.Image}}{{end}}' "$id"
}
people_on() {       # a number, or ? when the server does not answer
    if said=$(rcon "$1" players 2>/dev/null); then
        printf '%s\n' "$said" | grep -c '^player ' || true
    else
        docker compose exec -T "$1" sh -c 'exec /opt/openbc/openbc-probe "$OPENBC_GAME_PORT"' 2>/dev/null || echo '?'
    fi
}
# Every server of compose.yaml, or those OPENBC_SERVERS names in .env.
servers=$(setting OPENBC_SERVERS "")
servers=${servers#\"}
servers=${servers%\"}
# A list that cannot be had stops whatever asked: an empty one would pass for done.
if [ -z "$servers" ]; then
    servers=$(OPENBC_TAG=${OPENBC_TAG:-none} docker compose config --services) && [ -n "$servers" ] ||
        { echo "cannot read the servers from compose.yaml" >&2; exit 1; }
    servers=$(printf '%s\n' "$servers" | sort)
fi
