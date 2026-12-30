#!/bin/sh
# firewall.sh keeps the servers' network in: tried on a made-up network in a throwaway
# container, so that no real firewall is touched.   sh test_firewall.sh
set -eu
cd "$(dirname "$0")"
if [ "${1:-}" != inside ]; then
    image=openbc-firewall-test
    printf 'FROM ubuntu:24.04\nRUN apt-get update && apt-get install -y --no-install-recommends iptables iproute2 python3\n' |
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
wire server 172.31.221.1 172.31.221.2       # a container of ours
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
for f, p in ((udp, 7000), (tcp, 8123), (tcp, 22)):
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
    try $1 tcp 172.31.221.1 22
    try $1 tcp 10.9.9.2 22
}
everything open     # without the rules all of it answers: else the test sees nothing
try open udp 203.0.113.2 7000
try open tcp 10.9.9.2 8123

OPENBC_BLOCK=198.51.100.0/24 OPENBC_TELEMETRY=10.9.9.2:8123 sh /t/firewall.sh apply
OPENBC_BLOCK=198.51.100.0/24 OPENBC_TELEMETRY=10.9.9.2:8123 sh /t/firewall.sh apply   # twice does no harm
everything shut
try open udp 203.0.113.2 7000       # a master server
try open tcp 10.9.9.2 8123          # the one way to the telemetry
# a player who comes in is answered, from the internet and from the house
for n in inet house; do
    ns $n python3 /run/ask.py udp 172.31.221.2 7000 || { echo "FAIL: a player from $n is not answered"; bad=1; }
done

sh /t/firewall.sh remove
everything open
[ "$(iptables -S | grep -c OPENBC)" = 0 ] || { echo "FAIL: remove leaves rules"; bad=1; }
[ $bad = 0 ] && echo "firewall: all passed"
exit $bad
