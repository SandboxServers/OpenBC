#!/bin/sh
# What the servers' network may reach: the internet, for the master servers, and the one
# way to the telemetry. Not this host, not a private network, not the other containers.
# Players who come in are answered wherever they are. Run as root on the Docker host.
#   sh firewall.sh apply    sets the rules, now and at every boot before Docker starts
#   sh firewall.sh remove   takes rules and boot unit away (stop the containers first)
#   sh firewall.sh show
# Settings (not in the repository), from the environment or firewall.env beside this:
#   OPENBC_BLOCK      further networks to keep the servers out of, such as a colo's own
#                     public ranges, separated by blanks
#   OPENBC_TELEMETRY  <address>:<port> the telemetry is sent to (TCP)
#   OPENBC_KEEP_OUT_UID  a user id whose programs on this host must not reach the servers,
#                     such as another program's on the host's network, or use their remote
#                     administration. A game port published on a loopback address is not
#                     covered: publish the servers on another one.
#   OPENBC_RCON_PORTS  the administration ports compose.yaml publishes on 127.0.0.1, as
#                     first:last (23201:23208)
#
# Never a moment without rules: a first DROP goes in before anything else, the full rules
# then replace it in one step (iptables-restore), and whatever fails on the way leaves the
# containers cut off, or with the rules they had.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
keep=${OPENBC_INSTALL_DIR:-/etc/openbc-firewall}        # what the boot unit runs
units=${OPENBC_SYSTEMD_DIR:-/etc/systemd/system}
unit=openbc-firewall.service
[ ! -f "$here/firewall.env" ] || . "$here/firewall.env"
from=172.29.40.0/24                    # as in compose.yaml
private="0.0.0.0/8 10.0.0.0/8 100.64.0.0/10 127.0.0.0/8 169.254.0.0/16 172.16.0.0/12
         192.168.0.0/16 198.18.0.0/15 224.0.0.0/4 240.0.0.0/4"

ipt() { iptables -w 10 "$@"; }

# A chain that is not there yet starts as one that drops everything.
shut() {
    if ipt -N "$1" 2>/dev/null; then
        # Without its DROP the new chain would pass for one that guards: away with it.
        ipt -A "$1" -j DROP || { ipt -X "$1"; return 1; }
    else
        ipt -S "$1" >/dev/null
    fi
}

# The jump into a chain of ours, first in line.
jump() {
    ipt -C "$1" -s $from -j "$2" 2>/dev/null || ipt -I "$1" 1 -s $from -j "$2"
}

rules() {
    echo '*filter'
    echo ':OPENBC-OUT - [0:0]'          # through the host, to elsewhere
    echo ':OPENBC-HOST - [0:0]'         # to the host itself
    echo ':OPENBC-KEEP - [0:0]'         # from the host's own programs to the servers
    # OUTPUT sees the address after Docker has rewritten a published one to the container's.
    [ -z "${OPENBC_KEEP_OUT_UID:-}" ] ||
        {
            echo "-A OPENBC-KEEP -d $from -m owner --uid-owner $OPENBC_KEEP_OUT_UID -j DROP"
            # Those on loopback keep their address: Docker's own program carries them on.
            echo "-A OPENBC-KEEP -p tcp -d 127.0.0.0/8 --dport ${OPENBC_RCON_PORTS:-23201:23208}" \
                "-m owner --uid-owner $OPENBC_KEEP_OUT_UID -j DROP"
        }
    for chain in OPENBC-OUT OPENBC-HOST; do
        echo "-A $chain -m conntrack --ctstate ESTABLISHED,RELATED -j RETURN"
        [ -z "${OPENBC_TELEMETRY:-}" ] ||
            echo "-A $chain -p tcp -d ${OPENBC_TELEMETRY%:*} --dport ${OPENBC_TELEMETRY##*:} -j RETURN"
    done
    for net in $private ${OPENBC_BLOCK:-}; do
        echo "-A OPENBC-OUT -d $net -j DROP"
    done
    echo '-A OPENBC-HOST -j DROP'
    echo 'COMMIT'
}

load() {
    shut OPENBC-OUT
    shut OPENBC-HOST
    ipt -N DOCKER-USER 2>/dev/null || ipt -S DOCKER-USER >/dev/null
    ipt -C FORWARD -j DOCKER-USER 2>/dev/null || ipt -I FORWARD 1 -j DOCKER-USER
    jump DOCKER-USER OPENBC-OUT
    jump INPUT OPENBC-HOST
    ipt -N OPENBC-KEEP 2>/dev/null || ipt -S OPENBC-KEEP >/dev/null
    ipt -C OUTPUT -d $from -j OPENBC-KEEP 2>/dev/null || ipt -I OUTPUT 1 -d $from -j OPENBC-KEEP
    ipt -C OUTPUT -p tcp -d 127.0.0.0/8 -j OPENBC-KEEP 2>/dev/null ||
        ipt -I OUTPUT 1 -p tcp -d 127.0.0.0/8 -j OPENBC-KEEP
    rules | iptables-restore -w 10 --noflush        # all chains at once, or none
}

install_unit() {
    mkdir -p "$keep" "$units"
    [ "$here" = "$keep" ] || cp "$here/firewall.sh" "$keep/firewall.sh"
    {
        printf "OPENBC_BLOCK='%s'\n" "${OPENBC_BLOCK:-}"
        printf "OPENBC_TELEMETRY='%s'\n" "${OPENBC_TELEMETRY:-}"
        printf "OPENBC_KEEP_OUT_UID='%s'\n" "${OPENBC_KEEP_OUT_UID:-}"
        printf "OPENBC_RCON_PORTS='%s'\n" "${OPENBC_RCON_PORTS:-}"
    } > "$keep/firewall.env.new"
    mv "$keep/firewall.env.new" "$keep/firewall.env"
    cat > "$units/$unit" <<UNIT
[Unit]
Description=Network rules of the OpenBC servers
Before=docker.service

# Wanted, not required: other containers on this machine must start even if these rules
# cannot be loaded. The unit then shows as failed (systemctl status openbc-firewall).
[Service]
Type=oneshot
RemainAfterExit=yes
ExecStart=/bin/sh $keep/firewall.sh boot

[Install]
WantedBy=multi-user.target docker.service
UNIT
    systemctl daemon-reload
    systemctl enable "$unit"
}

remove() {
    if [ -f "$units/$unit" ]; then
        systemctl disable "$unit"
        rm -f "$units/$unit"
        systemctl daemon-reload
    fi
    rm -f "$keep/firewall.sh" "$keep/firewall.env"
    while ipt -D DOCKER-USER -s $from -j OPENBC-OUT 2>/dev/null; do :; done
    while ipt -D INPUT -s $from -j OPENBC-HOST 2>/dev/null; do :; done
    while ipt -D OUTPUT -d $from -j OPENBC-KEEP 2>/dev/null; do :; done
    while ipt -D OUTPUT -p tcp -d 127.0.0.0/8 -j OPENBC-KEEP 2>/dev/null; do :; done
    for chain in OPENBC-OUT OPENBC-HOST OPENBC-KEEP; do
        ipt -F $chain 2>/dev/null || continue
        ipt -X $chain
    done
}

case "${1:-}" in
    apply) load; install_unit ;;
    boot) load ;;
    remove) remove ;;
    show) ipt -S OPENBC-OUT; ipt -S OPENBC-HOST; ipt -S OPENBC-KEEP ;;
    *) echo "usage: sh firewall.sh apply | remove | show" >&2; exit 2 ;;
esac
