#!/bin/sh
# What the servers' network may reach: the internet, for the master servers, and the one
# way to the telemetry. Not this host, not a private network, not the other containers.
# Players who come in are answered wherever they are. Run as root on the Docker host, and
# again after a reboot.
#   sh firewall.sh apply | remove | show
# Settings (not in the repository), from the environment or firewall.env beside this:
#   OPENBC_BLOCK      further networks to keep the servers out of, such as a colo's own
#                     public ranges, separated by blanks
#   OPENBC_TELEMETRY  <address>:<port> the telemetry is sent to (TCP)
set -eu
here=$(dirname "$0")
[ ! -f "$here/firewall.env" ] || . "$here/firewall.env"
from=172.31.221.0/24                    # as in compose.yaml
private="0.0.0.0/8 10.0.0.0/8 100.64.0.0/10 127.0.0.0/8 169.254.0.0/16 172.16.0.0/12
         192.168.0.0/16 198.18.0.0/15 224.0.0.0/4 240.0.0.0/4"

remove() {
    while iptables -D DOCKER-USER -s $from -j OPENBC-OUT 2>/dev/null; do :; done
    while iptables -D INPUT -s $from -j OPENBC-HOST 2>/dev/null; do :; done
    for chain in OPENBC-OUT OPENBC-HOST; do
        iptables -F $chain 2>/dev/null || continue
        iptables -X $chain
    done
}

apply() {
    remove
    iptables -N OPENBC-OUT              # through the host, to elsewhere
    iptables -N OPENBC-HOST             # to the host itself
    iptables -A OPENBC-OUT -m conntrack --ctstate ESTABLISHED,RELATED -j RETURN
    iptables -A OPENBC-HOST -m conntrack --ctstate ESTABLISHED,RELATED -j RETURN
    if [ -n "${OPENBC_TELEMETRY:-}" ]; then
        iptables -A OPENBC-OUT -p tcp -d "${OPENBC_TELEMETRY%:*}" --dport "${OPENBC_TELEMETRY##*:}" -j RETURN
        iptables -A OPENBC-HOST -p tcp -d "${OPENBC_TELEMETRY%:*}" --dport "${OPENBC_TELEMETRY##*:}" -j RETURN
    fi
    for net in $private ${OPENBC_BLOCK:-}; do
        iptables -A OPENBC-OUT -d "$net" -j DROP
    done
    iptables -A OPENBC-HOST -j DROP
    iptables -N DOCKER-USER 2>/dev/null || true
    iptables -C FORWARD -j DOCKER-USER 2>/dev/null || iptables -I FORWARD -j DOCKER-USER
    iptables -I DOCKER-USER -s $from -j OPENBC-OUT
    iptables -I INPUT -s $from -j OPENBC-HOST
}

case "${1:-}" in
    apply) apply ;;
    remove) remove ;;
    show) iptables -S OPENBC-OUT; iptables -S OPENBC-HOST ;;
    *) echo "usage: sh firewall.sh apply | remove | show" >&2; exit 2 ;;
esac
