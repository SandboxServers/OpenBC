#!/bin/sh
# update.sh tells players and waits for their round's end, and changes nothing where it cannot
# tell them. Docker and the servers are stand-ins.   sh test_update.sh
set -eu
here=$(cd "$(dirname "$0")" && pwd)
t=$(mktemp -d)
trap 'rm -rf "$t"' EXIT
mkdir "$t/bin" "$t/s"
cp "$here/common.sh" "$t/"; cp "$here/update.sh" "$here/rollback.sh" "$t/"
# The stand-ins keep what is true in files under $t/s:
#   img-<service>     the image it runs          people-<service>  how many people
#   ends-<service>    status asks until its round has ended         norcon  no administration
cat > "$t/bin/docker" <<'D'
#!/bin/sh
s=$STATE
case "$1 $2" in
    "image inspect") exit 0 ;;
    "compose config") if [ -f "$s/own-$4" ]; then cat "$s/own-$4"; else echo "openbc-server:$OPENBC_TAG"; fi ;;
    "compose ps") [ -f "$s/img-$4" ] && echo "id-$4"; exit 0 ;;
    "inspect -f") cat "$s/img-${4#id-}" ;;
    "compose exec")
        case "$5" in
            python3)        # rcon.py in the container
                [ -f "$s/norcon" ] && { echo "rcon: timed out" >&2; exit 2; }
                n=$4; shift 10; exec "$(dirname "$0")/administration" $n "$@" ;;
            *) cat "$s/people-$4" ;;
        esac ;;
    "compose up") echo "openbc-server:$OPENBC_TAG" > "$s/img-$4"; echo "up $4" >> "$s/log" ;;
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
    say) echo "say $n" >> "$s/log"; shift; echo "$*" >> "$s/lines" ;;
    status) left=$(cat "$s/ends-$n"); echo $((left - 1)) > "$s/ends-$n"
            if [ "$left" -le 1 ]; then echo "round ended"; else echo "round running, 60 s of 1200 left"; fi ;;
esac
P
chmod +x "$t/bin/docker" "$t/bin/administration"
export STATE="$t/s" PATH="$t/bin:$PATH" OPENBC_POLL_SECONDS=1 OPENBC_LAST_WORD_SECONDS=0
fail() { echo "FAIL: $*" >&2; cat "$t/s/log" >&2 || true; exit 1; }
reset() {
    rm -f "$t/s"/* "$t/.env"
    for n in dm tdm uvn def; do echo openbc-server:old > "$t/s/img-$n"; echo 0 > "$t/s/people-$n"; echo 1 > "$t/s/ends-$n"; done
    echo OPENBC_TAG=old > "$t/.env"
    : > "$t/s/log"
}
on() { [ "$(cat "$t/s/img-$1")" = "openbc-server:$2" ] || fail "$1 is not on $2"; }
run() { sh "$t/update.sh" "$@" > "$t/s/out" 2>&1; }

reset; run new || fail "empty servers: $(cat "$t/s/out")"
for n in dm tdm uvn def; do on $n new; done
! grep -q say "$t/s/log" || fail "spoke to empty servers"
grep -q '^OPENBC_TAG_BEFORE=old' "$t/.env" || fail "the way back is not noted"

reset; echo 2 > "$t/s/people-tdm"; echo 3 > "$t/s/ends-tdm"
run new || fail "a round to wait for: $(cat "$t/s/out")"
grep -q 'back in about a minute' "$t/s/lines" || fail "not told that the server comes back"
on tdm new
[ "$(grep -n 'say tdm' "$t/s/log" | head -1 | cut -d: -f1)" -lt "$(grep -n 'up tdm' "$t/s/log" | cut -d: -f1)" ] || fail "not told first"
[ "$(cat "$t/s/ends-tdm")" = 0 ] || fail "did not wait for the round's end"
[ "$(tail -1 "$t/s/log")" = "up tdm" ] || fail "the others waited for tdm"

reset; echo 1 > "$t/s/people-uvn"; touch "$t/s/norcon"
! run new || fail "updated over people it cannot tell"
for n in dm tdm uvn def; do on $n old; done
grep -q '^OPENBC_TAG=old' "$t/.env" || fail "a refused update changed .env"
rm -f "$t/s/norcon" "$t/s/lines"
run new --anyway || fail "--anyway"
grep -q 'back in about a minute' "$t/s/lines" || fail "the last word does not say it comes back"
for n in dm tdm uvn def; do on $n new; done

reset; echo 1 > "$t/s/people-def"; echo 99999 > "$t/s/ends-def"
! OPENBC_WAIT_MINUTES=0 run new || fail "a round that does not end counted as done"
on def old; on dm new
echo 0 > "$t/s/people-def"; run new || fail "run again"
on def new
grep -q '^OPENBC_TAG_BEFORE=old' "$t/.env" || fail "a second run lost the way back"
sh "$t/rollback.sh" > /dev/null 2>&1 || fail "rollback"
for n in dm tdm uvn def; do on $n old; done
reset; rm "$t/s"/img-*; echo 'OPENBC_SERVERS="dm"' >> "$t/.env"
run new || fail "one server: $(cat "$t/s/out")"
on dm new
for n in tdm uvn def; do [ ! -e "$t/s/img-$n" ] || fail "$n was started though only dm is to run"; done
reset; rm "$t/s"/img-*; echo 'OPENBC_SERVERS="dm dmx"' >> "$t/.env"; echo 0 > "$t/s/people-dmx"
run new || fail "the fifth server: $(cat "$t/s/out")"
on dm new; on dmx new
reset; echo 'OPENBC_SERVERS="dm dmx"' >> "$t/.env"; echo openbc-server:maps > "$t/s/own-dmx"
echo openbc-server:maps > "$t/s/img-dmx"; echo 3 > "$t/s/people-dmx"
run new || fail "one with its own image: $(cat "$t/s/out")"
on dm new; on dmx maps
! grep -q 'dmx' "$t/s/log" || fail "a server with its own image was spoken to or moved"
all="dm tdm uvn def dmx tdmx uvnx dms tdms uvns"
reset; rm "$t/s"/img-*; echo "OPENBC_SERVERS=\"$all\"" >> "$t/.env"
for n in $all; do echo 0 > "$t/s/people-$n"; done
run new || fail "all ten: $(cat "$t/s/out")"
for n in $all; do on $n new; done
echo "update: all passed"
