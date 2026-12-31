#!/bin/sh
# The probe: what it prints for people, for none between two rounds, for a lost question
# and for silence.   sh test_probe.sh        (Linux, python3)
set -eu
cd "$(dirname "$0")"
t=$(mktemp -d)
trap 'rm -rf "$t"' EXIT
cc -std=c11 -Wall -Wextra -Wpedantic -Werror -O2 -o "$t/probe" probe.c
cat > "$t/server.py" <<'PY'
import socket, sys
people, mode, deaf = sys.argv[1], sys.argv[2], int(sys.argv[3])
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.bind(("127.0.0.1", 0))
s.settimeout(10); print(s.getsockname()[1], flush=True)
while True:
    try: _, who = s.recvfrom(999)
    except OSError: break
    if deaf > 0: deaf -= 1; continue
    s.sendto(("\\gamename\\bcommander\\numplayers\\%s\\gamemode\\%s\\final\\" % (people, mode)).encode(), who)
    break
PY
fail() { echo "FAIL: $*" >&2; exit 1; }
# <people> <gamemode> <questions lost>: what the probe prints
ask() {
    python3 "$t/server.py" "$@" > "$t/up" &
    server=$!
    n=0
    while ! grep -q . "$t/up"; do
        n=$((n + 1))
        [ $n -le 100 ] && kill -0 $server 2>/dev/null || { echo "no stand-in server"; return; }
        sleep 0.1
    done
    "$t/probe" "$(cat "$t/up")" 2>/dev/null || echo failed
    wait $server
}
[ "$(ask 3 openplaying 0)" = 3 ] || fail "people"
[ "$(ask 0 openplaying 0)" = 0 ] || fail "an empty server"
[ "$(ask 0 debriefing 0)" = "?" ] || fail "nobody counted between two rounds is not nobody there"
[ "$(ask 2 debriefing 0)" = 2 ] || fail "people between two rounds"
[ "$(ask 1 openplaying 3)" = 1 ] || fail "three lost questions"
[ "$("$t/probe" "$(cat "$t/up")" 2>/dev/null || echo failed)" = failed ] || fail "silence"
echo "probe: all passed"
