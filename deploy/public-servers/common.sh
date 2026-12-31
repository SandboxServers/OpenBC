# What update.sh and restart.sh share. Sourced from the folder they are in, after .env exists.

# One of them at a time: two would restart two servers at once. "lock wait" waits its turn,
# "lock try" fails when another holds it.
lock() {
    command -v flock >/dev/null 2>&1 || return 0
    exec 9> .lock
    if [ "$1" = try ]; then flock -n 9; else flock -w 3600 9; fi
}
setting() { v=$(sed -n "s/^$1=//p" .env); echo "${v:-$2}"; }
upper() { echo "$1" | tr a-z A-Z; }
game_port() {
    case $1 in dm) setting OPENBC_PORT_DM 22101 ;; tdm) setting OPENBC_PORT_TDM 22102 ;;
               uvn) setting OPENBC_PORT_UVN 22103 ;; def) setting OPENBC_PORT_DEF 22104 ;;
               dmx) setting OPENBC_PORT_DMX 22105 ;;
               tdmx) setting OPENBC_PORT_TDMX 22106 ;;
               uvnx) setting OPENBC_PORT_UVNX 22107 ;;
               dms) setting OPENBC_PORT_DMS 22108 ;;
               tdms) setting OPENBC_PORT_TDMS 22109 ;;
               uvns) setting OPENBC_PORT_UVNS 22110 ;; esac
}
# rcon <service> <command words>: the answer; fails, saying why on stderr, where the server
# cannot be administered. The client runs inside the server's own container: the secret stays
# there, and the host's firewall rules (OPENBC_KEEP_OUT_UID) are not in the way.
rcon() {
    name=$1
    shift
    docker compose exec -T "$name" python3 /opt/openbc/rcon.py --port 22200 \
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
        docker compose exec -T "$1" /opt/openbc/openbc-probe "$(game_port "$1")" 2>/dev/null || echo '?'
    fi
}
servers=$(setting OPENBC_SERVERS "dm tdm uvn def")
servers=${servers#\"}
servers=${servers%\"}
