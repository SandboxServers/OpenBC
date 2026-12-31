#!/bin/sh
# What the server is started with, for an image whose server knows the newer options and for
# one that does not.   sh test_entrypoint.sh
set -eu
here=$(cd "$(dirname "$0")" && pwd)
t=$(mktemp -d)
trap 'rm -rf "$t"' EXIT
mkdir "$t/home" "$t/run" "$t/settings" "$t/secret" "$t/state"
printf '#!/bin/sh\ncat "%s/help"\n' "$t" > "$t/home/openbc-server"
printf '#!/bin/sh\nshift 4\necho "$*" > "%s/started"\n' "$t" > "$t/home/openbc-logkeep"
chmod +x "$t/home/openbc-server" "$t/home/openbc-logkeep"
export OPENBC_HOME="$t/home" OPENBC_RUN_FOLDER="$t/run" OPENBC_SETTINGS_FOLDER="$t/settings"
export OPENBC_SECRET_FOLDER="$t/secret" OPENBC_STATE_FOLDER="$t/state"
echo 192.0.2.7 > "$t/settings/banlist.txt"
fail() { echo "FAIL: $*" >&2; cat "$t/started" "$t/said" >&2; exit 1; }
export OPENBC_GAME_PORT=1
start() { sh "$here/entrypoint.sh" 2> "$t/said"; }
has() { grep -q -- "$1" "$t/started"; }
newer() { printf '  --maps <n,n,...>   x\n  --maps-shuffled    x\n  --log-flood-cap    x\n  --named-shots-after <n>  x\n  --rcon <port>   x\n  --all-maps   x\n' > "$t/help"; }
older() { printf '  --max <n>   x\n  --maps-shuffled    x\n' > "$t/help"; }

export OPENBC_MAPS=1,2,3 OPENBC_LOG_FLOOD_CAP=yes OPENBC_NAMED_SHOTS_AFTER=1900 OPENBC_ALL_MAPS=yes
echo a-secret-of-sixteen-bytes > "$t/secret/rcon.secret"
newer; start
has '--maps 1,2,3' && has '--all-maps' && has '--named-shots-after 1900' && has '--log-flood-cap' && has '--rcon 9000' && has '--no-master' || fail "newer server"
[ ! -s "$t/said" ] || fail "complained about a server that knows them"
has "--banlist $t/state/banlist.txt" && grep -q 192.0.2.7 "$t/state/banlist.txt" || fail "ban list not copied"
echo 192.0.2.9 >> "$t/state/banlist.txt"; start
grep -q 192.0.2.9 "$t/state/banlist.txt" || fail "a ban is lost at a restart"
older; rm "$t/started"
! OPENBC_PUBLIC=yes start && [ ! -e "$t/started" ] || fail "an old server was announced to everybody"
start
! has '--maps' && ! has '--log-flood-cap' && ! has '--rcon' && ! has '--named' && ! has '--all-maps' || fail "an option an older server refuses"
[ "$(grep -c 'does nothing' "$t/said")" = 5 ] || fail "what is left out is not said"
newer; rm "$t/secret/rcon.secret"
OPENBC_ALL_MAPS=no OPENBC_MAPS= OPENBC_NAMED_SHOTS_AFTER= OPENBC_LOG_FLOOD_CAP=no OPENBC_PUBLIC=yes start
! has '--maps' && ! has '--all-maps' && ! has '--named' && ! has '--log-flood-cap' && ! has '--rcon' && ! has '--no-master' || fail "switched off"
has '-p 1' || fail "the game port is not passed"
printf '  --log-flood-cap    x\n' > "$t/help"; rm "$t/started"
! OPENBC_ALL_MAPS=yes OPENBC_PUBLIC=yes start && [ ! -e "$t/started" ] || fail "announced as all maps without them"
OPENBC_ALL_MAPS=yes OPENBC_PUBLIC=no start && ! has '--all-maps' || fail "a private one does not start"
newer; echo 'torpedo_fix = false' > "$t/settings/server.toml"
startwith() { sh "$here/entrypoint.sh" "$@" 2> "$t/said"; }
! OPENBC_PUBLIC=yes startwith --allow-unknown-scripts || fail "public with unknown scripts, by argument"
printf '[data]\nallow_unknown_scripts = true\n' > "$t/settings/server.toml"
! OPENBC_PUBLIC=yes startwith -p 1 || fail "public with unknown scripts, by the settings"
OPENBC_PUBLIC=no startwith -p 1 || fail "a private one may"
printf '# allow_unknown_scripts = true\n' > "$t/settings/server.toml"
OPENBC_PUBLIC=yes startwith -p 1 || fail "a commented line counts"
! OPENBC_MODDED=yes OPENBC_PUBLIC=yes startwith -p 1 || fail "public modded without scripts"
OPENBC_MODDED=yes OPENBC_PUBLIC=yes startwith --scripts /x || fail "public modded with scripts"
echo "entrypoint: all passed"
