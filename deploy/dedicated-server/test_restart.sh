#!/bin/sh
# restart.sh against a stand-in docker and administration.   sh test_restart.sh   (Linux)
set -eu
here=$(cd "$(dirname "$0")" && pwd)
t=$(mktemp -d)
trap 'rm -rf "$t"' EXIT
mkdir "$t/bin" "$t/s"
cp "$here/restart.sh" "$here/common.sh" "$t/"
#   up-<service>      hours it has been up      people-<service>  persons on it
#   ends-<service>    status asks until its round has ended       sick-<service>  unhealthy
#   norcon            no administration
cat > "$t/bin/docker" <<'D'
#!/bin/sh
s=$STATE
case "$1 $2" in
    "compose config") printf 'alpha\nbravo\ncharlie\ndelta\n' ;;
    "compose ps") echo "id-$4" ;;
    "inspect -f")
        n=${4#id-}
        case $3 in
            *StartedAt*) date -u -d "@$(($(date +%s) - $(cat "$s/up-$n") * 3600))" +%Y-%m-%dT%H:%M:%S.123456789Z ;;
            *) if [ -f "$s/sick-$n" ]; then echo unhealthy; else echo healthy; fi ;;
        esac ;;
    "compose exec")
        case "$5" in
            python3)        # rcon.py in the container
                [ -f "$s/norcon" ] && { echo "rcon: timed out" >&2; exit 2; }
                n=$4; shift 10; exec "$(dirname "$0")/administration" $n "$@" ;;
            *) cat "$s/people-$4" ;;
        esac ;;
    "compose restart") echo "restart $5" >> "$s/log"; echo 0 > "$s/up-$5" ;;
    *) echo "stand-in docker: $*" >&2; exit 9 ;;
esac
D
cat > "$t/bin/administration" <<'P'
#!/bin/sh
# administration <service> <command words>
s=$STATE
n=$1
shift
case "$1" in
    players) i=0; while [ $i -lt "$(cat "$s/people-$n")" ]; do echo "player P$i"; i=$((i+1)); done
             echo "captain Captain" ;;
    say) shift; echo "say $n $*" >> "$s/log" ;;
    status) left=$(cat "$s/ends-$n"); echo $((left - 1)) > "$s/ends-$n"
            if [ "$left" -le 1 ]; then echo "round ended"; else echo "round running, 60 s of 1200 left"; fi ;;
esac
P
chmod +x "$t/bin/docker" "$t/bin/administration"
export STATE="$t/s" PATH="$t/bin:$PATH" OPENBC_POLL_SECONDS=1
fail() { echo "FAIL: $*" >&2; cat "$t/s/log" "$t/s/out" >&2 || true; exit 1; }
reset() {
    rm -f "$t/s"/* "$t/.env"
    : > "$t/s/log"
    for n in alpha bravo charlie delta; do echo 1 > "$t/s/up-$n"; echo 0 > "$t/s/people-$n"; echo 1 > "$t/s/ends-$n"; done
}
run() { sh "$t/restart.sh" > "$t/s/out" 2>&1; }
restarted() { sed -n 's/^restart //p' "$t/s/log" | tr '\n' ' '; }

reset; echo 47 > "$t/s/up-alpha"; run; [ -z "$(restarted)" ] || fail "restarted before two days"
reset; echo 49 > "$t/s/up-bravo"; echo 49 > "$t/s/up-charlie"; run
[ "$(restarted)" = "bravo " ] || fail "one empty server at a time"
run; [ "$(restarted)" = "bravo charlie " ] || fail "the second at the next run"
reset; echo 49 > "$t/s/up-alpha"; echo 2 > "$t/s/people-alpha"; run
[ -z "$(restarted)" ] && ! grep -q '^say' "$t/s/log" || fail "people on, not yet five days"
reset; echo 121 > "$t/s/up-alpha"; echo 2 > "$t/s/people-alpha"; echo 3 > "$t/s/ends-alpha"; run
[ "$(restarted)" = "alpha " ] && grep -q '^say alpha .*back in about a minute' "$t/s/log" || fail "overdue: told, then restarted"
[ "$(cat "$t/s/ends-alpha")" = 0 ] || fail "did not wait for the round's end"
reset; echo 121 > "$t/s/up-alpha"; echo 2 > "$t/s/people-alpha"; touch "$t/s/norcon"; run
[ -z "$(restarted)" ] && grep -q 'cannot be told' "$t/s/out" && grep -q 'rcon: timed out' "$t/s/out" || fail "restarted without a word"
reset; echo 121 > "$t/s/up-alpha"; echo 2 > "$t/s/people-alpha"; echo 100000 > "$t/s/ends-alpha"
echo OPENBC_WAIT_MINUTES=0 > "$t/.env"; run
[ -z "$(restarted)" ] || fail "restarted although the round did not end"
reset; echo 49 > "$t/s/up-alpha"; touch "$t/s/sick-delta"; run
[ -z "$(restarted)" ] || fail "restarted while another server is sick"
echo OPENBC_SERVERS=alpha > "$t/.env"; run; [ "$(restarted)" = "alpha " ] || fail "a server that is not to run counts"
reset; echo 3 > "$t/s/up-alpha"; echo OPENBC_RESTART_AFTER_HOURS=2 > "$t/.env"; run
[ "$(restarted)" = "alpha " ] || fail "the setting"
reset; echo 49 > "$t/s/up-alpha"
( exec 9> "$t/.lock"; flock 9; run ); [ -z "$(restarted)" ] || fail "ran beside an update"
echo "restart: all passed"
