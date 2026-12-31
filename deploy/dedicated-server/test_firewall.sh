#!/bin/sh
# firewall.sh keeps the servers' network in: tried on a made-up network in a throwaway
# container, so that no real firewall is touched.   sh test_firewall.sh
set -eu
cd "$(dirname "$0")"
if [ "${1:-}" != inside ]; then
    image=openbc-firewall-test
    printf 'FROM ubuntu:24.04\nRUN apt-get update && apt-get install -y --no-install-recommends iptables iproute2 python3 systemd\n' |
        docker build -q -t $image - >/dev/null
    tar -cf - firewall.sh test_firewall.sh |
        docker run --rm -i --privileged --network none $image \
            sh -c 'mkdir /t && tar -xf - -C /t && sh /t/test_firewall.sh inside'
    exit
fi

mount -t tmpfs tmpfs /run
ns() { ip netns exec "$@"; }
# $1 a namespace on a wire of its own to this "host": $2 the host's address, $3 its own
wire() {
    ip netns add $1
    ip link add v$1 type veth peer name eth0 netns $1
    ip addr add $2/24 dev v$1; ip link set v$1 up
    ns $1 ip addr add $3/24 dev eth0; ns $1 ip link set eth0 up; ns $1 ip link set lo up
    ns $1 ip route add default via $2
}
wire server 172.29.40.1 172.29.40.2       # a container of ours
wire house 192.168.50.1 192.168.50.2
wire colo 198.51.100.1 198.51.100.2         # public addresses that are not to be reached
wire store 10.9.9.1 10.9.9.2                # the telemetry, on a private network
wire inet 203.0.113.1 203.0.113.2
echo 1 > /proc/sys/net/ipv4/ip_forward

cat > /run/listen.py <<'PY'
import socket, sys, threading
def udp(port):
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.bind(("0.0.0.0", port))
    while True:
        _, who = s.recvfrom(99); s.sendto(b"yes", who)
def tcp(port):
    s = socket.socket(); s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.bind(("0.0.0.0", port)); s.listen(9)
    while True:
        c, _ = s.accept(); c.send(b"yes"); c.close()
for f, p in ((udp, 7000), (tcp, 8123), (tcp, 22), (tcp, 23201), (tcp, 23208)):
    threading.Thread(target=f, args=(p,)).start()
PY
cat > /run/ask.py <<'PY'
import socket, sys
how, where, port = sys.argv[1], sys.argv[2], int(sys.argv[3])
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM if how == "udp" else socket.SOCK_STREAM)
s.settimeout(1)
try:
    s.connect((where, port))
    if how == "udp": s.send(b"?")
    sys.exit(0 if s.recv(9) == b"yes" else 1)
except OSError:
    sys.exit(1)
PY
pids=
for n in server house colo store inet; do ns $n python3 /run/listen.py & pids="$pids $!"; done
python3 /run/listen.py & pids="$pids $!"
trap 'kill $pids 2>/dev/null || true' EXIT
sleep 1

bad=0
# from the server: $1 open or shut, then what
try() {
    want=$1; shift
    if ns server python3 /run/ask.py "$@"; then got=open; else got=shut; fi
    [ $got = $want ] || { echo "FAIL: $* is $got, should be $want"; bad=1; }
}
everything() {      # $1: what the house, colo, host and the store's other port should be
    try $1 udp 192.168.50.2 7000
    try $1 udp 198.51.100.2 7000
    try $1 tcp 172.29.40.1 22
    try $1 tcp 10.9.9.2 22
}
everything open     # without the rules all of it answers: else the test sees nothing
try open udp 203.0.113.2 7000
try open tcp 10.9.9.2 8123

# no systemd in here: a stand-in that writes down what it was asked
mkdir /run/bin
printf '#!/bin/sh\necho "$*" >> /run/systemctl.log\n' > /run/bin/systemctl
chmod +x /run/bin/systemctl
export PATH=/run/bin:$PATH OPENBC_INSTALL_DIR=/run/etc OPENBC_SYSTEMD_DIR=/run/units
apply() { OPENBC_BLOCK=198.51.100.0/24 OPENBC_TELEMETRY=10.9.9.2:8123 OPENBC_KEEP_OUT_UID=1001 sh /t/firewall.sh apply; }
# A server published on an address of the host, as Docker does it: the address is rewritten
# to the container's before the OUTPUT filter sees it.
publish() { iptables -t nat -A OUTPUT -d 203.0.113.1 -p udp --dport 7000 -j DNAT --to-destination 172.29.40.2:7000; }
# from the host: $1 open or shut, $2 the user id, $3 the address
host() {
    if setpriv --reuid $2 --regid $2 --clear-groups python3 /run/ask.py ${4:-udp} $3 ${5:-7000}; then got=open; else got=shut; fi
    [ $got = $1 ] || { echo "FAIL: user $2 to $3 ${5:-7000} is $got, should be $1"; bad=1; }
}
# remote administration, published on loopback: what Docker's own program listens on
on_loopback() { for p in 23201 23208; do host $1 $2 127.0.0.1 tcp $p; done; }
kept_out() {
    host shut 1001 172.29.40.2         # straight to the container
    host shut 1001 203.0.113.1          # by the published address
    host open 1001 203.0.113.2          # that user's other traffic is left alone
    host open 0 172.29.40.2            # Docker's own, and everybody else
    host open 1002 203.0.113.1
    on_loopback shut 1001
    on_loopback open 0
    on_loopback open 1002
    host open 1001 127.0.0.1 tcp 22     # the rest of loopback is that user's as before
    host open 1001 127.0.0.1 udp 7000   # a game port there is not covered, as the script says
}
check() { [ "$1" = yes ] || { echo "FAIL: $2"; bad=1; }; }
closed() {
    everything shut
    try open udp 203.0.113.2 7000       # a master server
    try open tcp 10.9.9.2 8123          # the one way to the telemetry
    # a player who comes in is answered, from the internet and from the house
    for n in inet house; do
        ns $n python3 /run/ask.py udp 172.29.40.2 7000 || { echo "FAIL: a player from $n is not answered"; bad=1; }
    done
}

# rules of somebody else, which have to be there before and after
iptables -N DOCKER-USER
iptables -I FORWARD -j DOCKER-USER
iptables -A DOCKER-USER -s 10.200.0.0/16 -j DROP
iptables -A INPUT -p tcp --dport 9999 -j ACCEPT
iptables-save | grep '^-A' | sort > /run/before
publish
host open 1001 203.0.113.1              # without the rules it gets there: else the test sees nothing
on_loopback open 1001

apply
apply                                   # twice does no harm
closed
kept_out
[ "$(iptables -S DOCKER-USER | grep -c OPENBC)" = 1 ] && r=yes || r=no; check $r "the jump is there more than once"
grep -q 'enable openbc-firewall.service' /run/systemctl.log && r=yes || r=no; check $r "the unit is not enabled"
grep -q '^Before=docker.service' /run/units/openbc-firewall.service && r=yes || r=no; check $r "the unit is not before Docker"
! grep -q '^RequiredBy=' /run/units/openbc-firewall.service && r=yes || r=no; check $r "other containers could not start without these rules"
systemd-analyze verify /run/units/openbc-firewall.service > /run/verify 2>&1 || true
! grep -q openbc /run/verify && r=yes || r=no; check $r "systemd finds fault: $(cat /run/verify)"

# a reboot: every rule is gone, then the unit's own command, with nothing in the environment
iptables -F; iptables -X
everything open
env -i PATH=$PATH $(sed -n 's/^ExecStart=//p' /run/units/openbc-firewall.service)
closed
kept_out

# a second apply that fails leaves the rules that were there
OPENBC_BLOCK=not-a-network sh /t/firewall.sh apply 2>/dev/null && r=no || r=yes; check $r "a bad setting was taken"
closed

# a first apply that fails leaves the containers cut off, not open
sh /t/firewall.sh remove
everything open
OPENBC_BLOCK=not-a-network sh /t/firewall.sh apply 2>/dev/null && r=no || r=yes; check $r "a bad setting was taken"
everything shut
try shut udp 203.0.113.2 7000

# the first DROP that cannot be put in stops the apply and leaves no empty chain behind
iptables -F; iptables -X
mkdir /run/broken
printf '#!/bin/sh\ncase "$*" in *"-A OPENBC-OUT -j DROP"*) exit 1 ;; esac\nexec %s "$@"\n' "$(command -v iptables)" > /run/broken/iptables
chmod +x /run/broken/iptables
PATH=/run/broken:$PATH sh /t/firewall.sh apply 2>/dev/null && r=no || r=yes; check $r "applied without its first DROP"
! iptables -S OPENBC-OUT >/dev/null 2>&1 && r=yes || r=no; check $r "an empty chain is left, which a retry would take for a guard"

# remove: ours gone, theirs as before
iptables -F; iptables -X
iptables -N DOCKER-USER; iptables -I FORWARD -j DOCKER-USER
iptables -A DOCKER-USER -s 10.200.0.0/16 -j DROP
iptables -A INPUT -p tcp --dport 9999 -j ACCEPT
apply
sh /t/firewall.sh remove
everything open
publish
host open 1001 203.0.113.1
on_loopback open 1001
iptables -t nat -F
iptables-save | grep '^-A' | sort > /run/after
diff /run/before /run/after && r=yes || r=no; check $r "somebody else's rules are not as before"
[ ! -e /run/units/openbc-firewall.service ] && r=yes || r=no; check $r "remove leaves the unit"

[ $bad = 0 ] && echo "firewall: all passed"
exit $bad
