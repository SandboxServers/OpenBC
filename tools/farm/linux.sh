#!/usr/bin/env bash
# A farm worker on a Linux server: our worker and the games under Proton, in a container
# that has no rights of its own. See docs/guides/test-farm.md.
#
#   linux.sh install join-NAME.cmd    fetch what is needed, join, start (and after reboots)
#   linux.sh start | stop | status
#   linux.sh remove [--image]         take everything away again
#
# Run as an ordinary user who may use docker. The scheduler is reached at the address in
# the join file, which for a tunnel is this server's own 127.0.0.1.
#
# Settings, from the environment: OPENBC_FARM_DIR (~/openbc-farm), OPENBC_CONTAINER
# (openbc-farm-worker), OPENBC_MEMORY (half of the machine's), OPENBC_CPU_SHARES (128,
# a low priority), OPENBC_PROTON and OPENBC_PROTON_SHA (the version and its archive's).
set -euo pipefail

VERSION=${OPENBC_PROTON:-GE-Proton11-20}
SHA=${OPENBC_PROTON_SHA:-7a5212a5ef8329daebd726afa45db6281f8e9d7d7b1f9da17db3020f8c22bff1}
PROTON_URL=https://github.com/GloriousEggroll/proton-ge-custom/releases/download
IMAGES="registry.gitlab.steamos.cloud/steamrt/steamrt4/platform:latest
registry.gitlab.steamos.cloud/steamrt/4/platform:latest"
DIR=${OPENBC_FARM_DIR:-$HOME/openbc-farm}
DIR=${DIR%/}
NAME=${OPENBC_CONTAINER:-openbc-farm-worker}
W=$DIR/data/w

die() { echo "linux.sh: $*" >&2; exit 1; }

memory() {
    if [ -n "${OPENBC_MEMORY:-}" ]; then echo "$OPENBC_MEMORY"; return; fi
    awk '/^MemTotal:/ { printf "%dm\n", $2 / 2048 }' /proc/meminfo
}

# in_container "docker run's own options" COMMAND...
in_container() {
    local how=$1; shift
    # shellcheck disable=SC2086
    docker run $how --network host --cap-drop ALL --security-opt no-new-privileges \
        --pids-limit 2000 --cpu-shares "${OPENBC_CPU_SHARES:-128}" --memory "$(memory)" \
        --user "$(id -u):$(id -g)" -v "$DIR/data:/farm" -v "$DIR/proton/$VERSION-x86_64:/proton:ro" \
        -e HOME=/farm/home -e STEAM_COMPAT_DATA_PATH=/farm/pfx \
        -e STEAM_COMPAT_CLIENT_INSTALL_PATH=/farm/steam -e WINEDEBUG="${WINEDEBUG:--all}" \
        -e PROTONFIXES_DISABLE=1 -e UMU_ID=0 -e SteamAppId=0 -e SteamGameId=0 -w /farm \
        "$(cat "$DIR/image.name")" "$@"
}

proton() {      # proton "options" PROGRAM ARGS...
    local how=$1; shift
    in_container "$how" /proton/proton run "$@"
}

worker() {      # worker "options" farm.py's arguments...
    local how=$1; shift
    proton "$how" 'Z:\farm\w\python\python.exe' -E -s -B 'Z:\farm\w\farm\farm.py' "$@"
}

check() {
    [ "$(id -u)" != 0 ] || die "run as an ordinary user, not as root"
    local tool
    for tool in docker curl python3 sha256sum tar; do
        command -v "$tool" >/dev/null || die "$tool is needed"
    done
    docker info >/dev/null 2>&1 || die "this user may not use docker"
}

# Ours to write into and to take away: marked so, or a worker was set up in it.
marked() { [ -f "$DIR/.openbc-farm" ] || [ -f "$W/worker.json" ]; }

# A container of our name that does not have our folder is somebody else's.
own_container() {
    local mounts
    mounts=$(docker inspect --type container \
        --format '{{range .Mounts}}{{.Source}}:{{.Destination}};{{end}}' "$NAME" 2>/dev/null) ||
        return 0        # there is none
    case ";$mounts" in
        *";$DIR/data:/farm;"*) ;;
        *) die "the container $NAME does not use $DIR: left alone" ;;
    esac
}

# One of the join file's "rem key=value" lines.
kit() { tr -d '\r' < "$1" | sed -n "s/^rem $2=//p" | head -1; }

# The hashes the join file checks its downloads against: python.zip's, then farm.zip's.
hashes() { tr -d '\r' < "$1" | sed -n 's/.*findstr.exe \/i \/x "\([0-9a-f]\{64\}\)".*/\1/p'; }

get_proton() {
    local archive=$DIR/proton/$VERSION.tar.gz
    [ -f "$DIR/proton/$VERSION-x86_64/proton" ] && return
    [ -f "$archive" ] || curl -sSfL -o "$archive" "$PROTON_URL/$VERSION/$VERSION-x86_64.tar.gz"
    echo "$SHA  $archive" | sha256sum -c >/dev/null ||
        die "$archive is not the expected download: delete it and try again"
    nice -n 19 tar -xzf "$archive" -C "$DIR/proton"
    rm -f "$archive"
}

get_image() {
    local image
    [ -s "$DIR/image.name" ] && return
    for image in $IMAGES; do
        if docker pull -q "$image" >/dev/null; then
            # By digest from now on: what was tried is what runs.
            docker image inspect --format '{{index .RepoDigests 0}}' "$image" > "$DIR/image.name"
            return
        fi
    done
    die "none of the runtime images could be fetched"
}

# No screen and no sound: told to the prefix, while nothing runs in it.
set_prefix() {
    local reg
    for reg in "$DIR/data/pfx/pfx/user.reg" "$DIR/data/pfx/user.reg"; do
        [ -f "$reg" ] && break
    done
    [ -f "$reg" ] || die "Proton made no prefix in $DIR/data/pfx"
    python3 - "$reg" <<'EOF'
import sys

path = sys.argv[1]
with open(path, encoding="utf-8", errors="surrogateescape", newline="") as f:
    text = f.read()
section = "[Software\\\\Wine\\\\Drivers]"
if '"Graphics"="null"' not in text:
    wanted = '"Graphics"="null"\n"Audio"=""\n'
    at = text.find(section)
    if at < 0:
        text += f"\n{section}\n{wanted}"
    else:
        at = text.index("\n", at) + 1
        text = text[:at] + wanted + text[at:]
    with open(path, "w", encoding="utf-8", errors="surrogateescape", newline="") as f:
        f.write(text)
EOF
}

join() {
    local file=$1 address name python_hash farm_hash one
    address=$(kit "$file" scheduler)
    name=join-$(kit "$file" name).cmd
    [ -n "$address" ] || die "$file is not a join file"
    { read -r python_hash; read -r farm_hash; } < <(hashes "$file")
    for one in python farm; do
        curl --noproxy '*' -sSf -o "$W/$one.zip" "http://$address/boot/$one.zip" ||
            die "the scheduler at $address gave no $one.zip: is the tunnel up, the join file fresh?"
    done
    echo "$python_hash  $W/python.zip" | sha256sum -c >/dev/null || die "python.zip is not what the join file expects"
    echo "$farm_hash  $W/farm.zip" | sha256sum -c >/dev/null || die "farm.zip is not what the join file expects"
    for one in python farm; do
        rm -rf "${W:?}/$one"
        mkdir -p "$W/$one"
        python3 -m zipfile -e "$W/$one.zip" "$W/$one"
        rm "$W/$one.zip"
    done
    (umask 077; cp "$file" "$W/$name")
    worker "--rm --name $NAME-join" join --dir 'Z:\farm\w' --kit "Z:\\farm\\w\\$name"
    [ -f "$W/worker.key" ] || die "not joined: see above"
    rm -f "$W/$name"    # its secret is used up
}

start() {
    [ -f "$W/worker.key" ] || die "not installed: linux.sh install join-NAME.cmd"
    own_container
    docker rm -f "$NAME" >/dev/null 2>&1 || true
    rm -f "$W/stop"
    worker "-d --init --restart unless-stopped --name $NAME" work --dir 'Z:\farm\w' >/dev/null
    echo "started: $NAME"
}

stop() {
    own_container
    # First: Docker would start a worker again as soon as it has stopped by itself.
    docker update --restart no "$NAME" >/dev/null 2>&1 || true
    [ -d "$W" ] || return 0
    : > "$W/stop"       # the worker ends its fights; then nothing starts it again
    local i
    for i in $(seq "${OPENBC_STOP_WAIT:-40}"); do
        [ -n "$(docker ps -q --filter "name=^$NAME\$" --filter status=running)" ] || break
        sleep 1
    done
    docker stop "$NAME" >/dev/null 2>&1 || true
}

status() {
    docker ps -a --filter "name=^$NAME\$" --format '{{.Names}}: {{.Status}}'
    [ ! -f "$W/worker.log" ] || tail -n 5 "$W/worker.log"
    [ ! -d "$DIR" ] || du -sh "$DIR" 2>/dev/null
}

install() {
    [ $# -eq 1 ] && [ -f "$1" ] || die "linux.sh install join-NAME.cmd"
    check
    [ ! -e "$DIR" ] || marked || [ -z "$(ls -A "$DIR" 2>&1)" ] ||
        die "$DIR is there already and is not the farm's folder: left alone"
    own_container
    # The fights' ports (see wire and worker): the container shares the host's network.
    if [ ! -f "$W/worker.key" ] && command -v ss >/dev/null &&
            ss -Hlunt 2>/dev/null | grep -qE ':22[67][0-9][0-9] '; then
        die "ports 22600-22799, which the games use, are in use here"
    fi
    mkdir -p "$DIR"
    : > "$DIR/.openbc-farm"     # remove takes away only a folder with this
    chmod 700 "$DIR"
    mkdir -p "$DIR/proton" "$DIR/data/pfx" "$DIR/data/steam" "$DIR/data/home" "$W"
    : > "$W/link.a"
    ln -f "$W/link.a" "$W/link.b" 2>/dev/null || die "$DIR: a disk without hard links"
    rm -f "$W/link.a" "$W/link.b"
    get_proton
    get_image
    if [ ! -f "$W/worker.key" ]; then
        echo "making the prefix"
        proton "--rm --name $NAME-first" cmd.exe /c ver >/dev/null
        set_prefix
        join "$1"
    fi
    start
}

remove() {
    check
    [ ! -e "$DIR" ] || marked ||
        die "$DIR does not look like the farm's folder: left alone"
    local image=""
    [ ! -s "$DIR/image.name" ] || image=$(cat "$DIR/image.name")
    stop
    docker rm -f "$NAME" >/dev/null 2>&1 || true
    rm -rf "${DIR:?}"
    if [ "${1:-}" = --image ] && [ -n "$image" ]; then
        docker rmi "$image" >/dev/null || echo "the image is used by something else: left"
    fi
    echo "removed. On the scheduler's PC: farm.py forget NAME"
}

what=${1:-}
[ $# -eq 0 ] || shift
case $what in
    install) install "$@" ;;
    start)   check; start ;;
    stop)    check; stop ;;
    status)  check; status ;;
    remove)  remove "$@" ;;
    *)       die "install join-NAME.cmd | start | stop | status | remove [--image]" ;;
esac
