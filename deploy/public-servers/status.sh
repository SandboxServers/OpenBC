#!/bin/sh
# One line a server, for whoever watches over them:
#   <service> health=<healthy|unhealthy|starting|down> ended=<n> hung=<n>
# ended: times the server ended without being told to, hung ones among them; hung: times the
# health check ended it. Both count from the first start of its log volume, over updates.
cd "$(dirname "$0")" || exit 1
for name in dm tdm uvn def dmx tdmx uvnx dms tdms uvns; do
    id=$(docker compose ps -q "$name" 2>/dev/null)
    case $name in dm|tdm|uvn|def) ;; *) [ -n "$id" ] || continue ;; esac    # the others only where they run
    health=down ended='?' hung='?'
    if [ -n "$id" ]; then
        health=$(docker inspect -f '{{if .State.Running}}{{.State.Health.Status}}{{else}}down{{end}}' "$id")
        said=$(docker compose exec -T "$name" sh -c 'cat /var/log/openbc/restarts.txt 2>/dev/null; true' 2>/dev/null) && {
            ended=$(printf '%s\n' "$said" | grep -c ' ended ')
            hung=$(printf '%s\n' "$said" | grep -c ' hung$')
        }
    fi
    echo "$name health=$health ended=$ended hung=$hung"
done
