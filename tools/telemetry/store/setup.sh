#!/bin/sh
# Puts the telemetry store (a ClickHouse of its own, in docker) on the machine this runs on,
# or brings it up to date. Run it from a folder that holds it, server.xml and schema.sql:
#     sh setup.sh
# (with cap.sh beside it, which it has cron run every five minutes)
# NAME, PORT and KEEP_FREE_GB may be set, to make a second store to try things on.
# The store answers on 127.0.0.1:$PORT only; reach it from elsewhere through ssh. It makes
# three passwords of its own, in secrets/, readable by this account alone:
#     admin   - everything, from inside the container only
#     writer  - may add rows to the openbc database
#     reader  - may read it
# Remove it, with all it holds:  sh setup.sh remove
set -eu
cd "$(dirname "$0")"
NAME=${NAME:-openbc-clickhouse}
PORT=${PORT:-18123}
IMAGE=${IMAGE:-clickhouse/clickhouse-server:26.3.62.3}

if [ "${1:-}" = remove ]; then
    docker rm -f "$NAME" 2>/dev/null || true
    docker volume rm "$NAME-data" 2>/dev/null || true
    if [ "$NAME" = openbc-clickhouse ]; then
        crontab -l 2>/dev/null | grep -v openbc-cap | crontab - || true
    fi
    echo "removed; this folder, with the passwords, is left: rm -r $(pwd)"
    exit 0
fi

umask 077
mkdir -p secrets conf
for who in admin writer reader; do
    if [ ! -s "secrets/$who" ]; then
        secret=$(openssl rand -hex 24)
        [ ${#secret} -eq 48 ] || { echo "could not make a password for $who" >&2; exit 1; }
        printf %s "$secret" > "secrets/$who"
    fi
done
hash() { sha256sum "secrets/$1" | cut -d' ' -f1; }

cat > conf/users.xml <<END
<clickhouse>
  <profiles>
    <openbc_writer>
      <max_threads>2</max_threads>
      <max_insert_threads>1</max_insert_threads>
      <max_memory_usage>2000000000</max_memory_usage>
    </openbc_writer>
    <openbc_reader>
      <readonly>2</readonly>
      <max_threads>4</max_threads>
      <max_memory_usage>2000000000</max_memory_usage>
      <max_execution_time>60</max_execution_time>
    </openbc_reader>
  </profiles>
  <users>
    <default remove="1"/>
    <admin>
      <password_sha256_hex>$(hash admin)</password_sha256_hex>
      <networks><ip>127.0.0.1</ip><ip>::1</ip></networks>
      <profile>default</profile>
      <quota>default</quota>
      <access_management>1</access_management>
    </admin>
    <writer>
      <password_sha256_hex>$(hash writer)</password_sha256_hex>
      <networks><ip>::/0</ip></networks>
      <profile>openbc_writer</profile>
      <quota>default</quota>
      <grants>
        <query>GRANT SELECT, INSERT ON openbc.*</query>
      </grants>
    </writer>
    <reader>
      <password_sha256_hex>$(hash reader)</password_sha256_hex>
      <networks><ip>::/0</ip></networks>
      <profile>openbc_reader</profile>
      <quota>default</quota>
      <grants>
        <query>GRANT SELECT ON openbc.*</query>
      </grants>
    </reader>
  </users>
</clickhouse>
END
cp server.xml conf/server.xml
if [ -n "${KEEP_FREE_GB:-}" ]; then
    sed -i "s/>214748364800</>$((KEEP_FREE_GB * 1073741824))</" conf/server.xml
fi
# The server runs as another user inside; the files hold hashes only, no passwords.
chmod 755 conf
chmod 644 conf/users.xml conf/server.xml

docker rm -f "$NAME" 2>/dev/null || true
docker run -d --name "$NAME" --restart unless-stopped \
    --memory 8g --memory-swap 8g --cpus 4 --cpu-shares 512 --pids-limit 4096 \
    --ulimit nofile=262144:262144 \
    --log-opt max-size=10m --log-opt max-file=3 \
    -p "127.0.0.1:$PORT:8123" \
    -e CLICKHOUSE_SKIP_USER_SETUP=1 \
    -v "$NAME-data:/var/lib/clickhouse" \
    -v "$(pwd)/conf/server.xml:/etc/clickhouse-server/config.d/openbc.xml:ro" \
    -v "$(pwd)/conf/users.xml:/etc/clickhouse-server/users.d/openbc.xml:ro" \
    "$IMAGE" >/dev/null

# The password goes in by stdin, so that it is on no command line.
ask() {
    docker exec -i "$NAME" sh -c 'read -r CLICKHOUSE_PASSWORD; export CLICKHOUSE_PASSWORD;
        exec clickhouse-client --user admin "$@"' sh "$@"
}
tries=0
until { cat secrets/admin; echo; } | ask --query 'SELECT 1' >/dev/null 2>&1; do
    tries=$((tries + 1))
    [ "$tries" -lt 60 ] || { docker logs --tail 30 "$NAME"; exit 1; }
    sleep 1
done
{ cat secrets/admin; echo; cat schema.sql; } | ask --multiquery
if [ "$NAME" = openbc-clickhouse ]; then
    ( crontab -l 2>/dev/null | grep -v openbc-cap || true
      echo "*/5 * * * * sh '$(pwd)/cap.sh' >> '$(pwd)/cap.log' 2>&1 # openbc-cap" ) | crontab -
fi
echo "the store is up on 127.0.0.1:$PORT"
