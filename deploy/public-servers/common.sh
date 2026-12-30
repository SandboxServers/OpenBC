# What update.sh and restart.sh share. Sourced from the folder they are in, after .env exists.

# One of them at a time: two would restart two servers at once. "lock wait" waits its turn,
# "lock try" fails when another holds it.
lock() {
    command -v flock >/dev/null 2>&1 || return 0
    exec 9> .lock
    if [ "$1" = try ]; then flock -n 9; else flock -w 3600 9; fi
}
rcon_py=rcon.py
[ -f "$rcon_py" ] || rcon_py=../../tools/rcon.py

setting() { v=$(sed -n "s/^$1=//p" .env); echo "${v:-$2}"; }
upper() { echo "$1" | tr a-z A-Z; }
game_port() {
    case $1 in dm) setting OPENBC_PORT_DM 22101 ;; tdm) setting OPENBC_PORT_TDM 22102 ;;
               uvn) setting OPENBC_PORT_UVN 22103 ;; def) setting OPENBC_PORT_DEF 22104 ;; esac
}
rcon_port() {
    case $1 in dm) setting OPENBC_RCON_PORT_DM 22211 ;; tdm) setting OPENBC_RCON_PORT_TDM 22212 ;;
               uvn) setting OPENBC_RCON_PORT_UVN 22213 ;; def) setting OPENBC_RCON_PORT_DEF 22214 ;; esac
}
# rcon <service> <command words>: the answer; fails where there is no remote administration.
rcon() {
    name=$1
    shift
    secret=$(docker compose exec -T "$name" cat /run/openbc-secret/rcon.secret 2>/dev/null) || return 1
    [ -n "$secret" ] || return 1
    OPENBC_RCON_SECRET=$secret python3 "$rcon_py" --port "$(rcon_port "$name")" "$@" 2>/dev/null
}
running_on() {      # the image a service runs, nothing if it does not run
    id=$(docker compose ps -q "$1" 2>/dev/null) || return 0
    [ -z "$id" ] || docker inspect -f '{{if .State.Running}}{{.Config.Image}}{{end}}' "$id"
}
people_on() {       # a number, or ? when the server does not answer
    if said=$(rcon "$1" players); then
        printf '%s\n' "$said" | grep -c '^player ' || true
    else
        docker compose exec -T "$1" /opt/openbc/openbc-probe "$(game_port "$1")" 2>/dev/null || echo '?'
    fi
}
servers=$(setting OPENBC_SERVERS "dm tdm uvn def")
servers=${servers#\"}
servers=${servers%\"}
