#!/bin/sh
# The log keeper keeps within its limits, and passes on signals and exit statuses.
#   sh test_logkeep.sh        (Linux)
set -eu
cd "$(dirname "$0")"
t=$(mktemp -d)
trap 'rm -rf "$t"' EXIT
cc -std=c11 -Wall -Wextra -Wpedantic -Werror -O2 -o "$t/keep" logkeep.c
fail() { echo "FAIL: $*" >&2; exit 1; }
total() { cat "$t/log"/openbc-* | wc -c; }
day() { date -u -d "$1 days ago" +%Y%m%d; }
mkdir "$t/log"

# 3 MB said under a limit of 1 MB: at most 1 MB stays, and it is the newest.
OPENBC_LOG_MB=1 "$t/keep" "$t/log" "$t/fifo" -- /bin/sh -c 'head -c 3000000 /dev/zero | tr "\0" a; echo; echo last-words >&2'
[ "$(total)" -le 1048576 ] || fail "over the size: $(total)"
[ "$(total)" -ge 900000 ] || fail "kept too little: $(total)"
grep -q last-words "$t/log"/openbc-* || fail "the newest line is gone, or stderr is not kept"

# Age: 30 days back goes, 29 days back stays, and a file that is not ours is left alone.
rm "$t/log"/openbc-*
echo old > "$t/log/openbc-$(day 30)-0001.log"
echo young > "$t/log/openbc-$(day 29)-0001.log"
echo other > "$t/log/notes.txt"
"$t/keep" "$t/log" "$t/fifo" -- /bin/true
[ ! -e "$t/log/openbc-$(day 30)-0001.log" ] || fail "a 30 days old file stayed"
[ -e "$t/log/openbc-$(day 29)-0001.log" ] || fail "a 29 days old file went"
[ -e "$t/log/notes.txt" ] || fail "a file of somebody else went"
OPENBC_LOG_DAYS=7 "$t/keep" "$t/log" "$t/fifo" -- /bin/true
[ ! -e "$t/log/openbc-$(day 29)-0001.log" ] || fail "OPENBC_LOG_DAYS is not heeded"

# Numbering goes on over a restart, also where the lower numbers are gone already.
rm "$t/log"/openbc-*
echo earlier > "$t/log/openbc-$(day 0)-0007.log"
"$t/keep" "$t/log" "$t/fifo" -- /bin/echo later
grep -q later "$t/log/openbc-$(day 0)-0008.log" || fail "numbering started over: $(ls "$t/log")"

# However many files there are, each counts: here the newest of 4200 is the big one.
rm "$t/log"/openbc-*
i=0; while [ $i -lt 4200 ]; do : > "$t/log/openbc-$(day 1)-$(printf %04d $i).log"; i=$((i+1)); done
head -c 2000000 /dev/zero > "$t/log/openbc-$(day 1)-9000.log"
OPENBC_LOG_MB=1 "$t/keep" "$t/log" "$t/fifo" -- /bin/true
[ "$(total)" -le 1048576 ] || fail "files past 4096 are not counted: $(total)"

# With a day's last number taken the server still starts, and its log goes on in that file.
echo full > "$t/log/openbc-$(day 0)-9999.log"
"$t/keep" "$t/log" "$t/fifo" -- /bin/echo after-the-last || fail "no start after number 9999"
grep -q after-the-last "$t/log/openbc-$(day 0)-9999.log" || fail "the last file does not go on"
rm "$t/log/openbc-$(day 0)-9999.log"

# What is written into the fifo is kept too.
"$t/keep" "$t/log" "$t/fifo" -- /bin/sh -c "echo from-a-captain > '$t/fifo'; sleep 1"
grep -q from-a-captain "$t/log"/openbc-* || fail "the fifo is not read"

# The program's exit status is this one's, and SIGTERM reaches the program.
code=0; "$t/keep" "$t/log" "$t/fifo" -- /bin/sh -c 'exit 7' 2>/dev/null || code=$?
[ $code = 7 ] || fail "exit status $code, not 7"
"$t/keep" "$t/log" "$t/fifo" -- /bin/sh -c 'trap "echo told-to-stop; exit 0" TERM; while :; do sleep 0.1; done' &
pid=$!
sleep 1; kill -TERM $pid; wait $pid || fail "not a clean stop"
grep -q told-to-stop "$t/log"/openbc-* || fail "SIGTERM did not reach the program"

# An end nobody asked for is counted, a stop on request is not.
rm -f "$t/log/restarts.txt"
"$t/keep" "$t/log" "$t/fifo" -- /bin/sh -c 'kill -KILL $$' 2>/dev/null || true
"$t/keep" "$t/log" "$t/fifo" -- /bin/sh -c 'trap "exit 0" TERM; while :; do sleep 0.1; done' &
pid=$!
sleep 1; kill -TERM $pid; wait $pid || fail "not a clean stop"
[ "$(grep -c ' ended ' "$t/log/restarts.txt")" = 1 ] || fail "ends counted: $(cat "$t/log/restarts.txt")"
grep -q ' ended 137$' "$t/log/restarts.txt" || fail "the status is not told"

# A setting that is no number stops it, rather than keeping logs without a limit.
if OPENBC_LOG_DAYS=forever "$t/keep" "$t/log" "$t/fifo" -- /bin/true 2>/dev/null; then fail "took forever"; fi
echo "logkeep: all passed"
