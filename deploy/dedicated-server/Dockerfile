# openbc-server with openbc-bot beside it, native Linux. The build context is a `git archive`
# of one commit (build.sh), so the image holds that commit and nothing else.
# Ubuntu 24.04: the toolchain the project's Linux builds are tested with.
FROM ubuntu:24.04 AS build
RUN apt-get update && apt-get install -y --no-install-recommends gcc libc6-dev make python3
WORKDIR /src
COPY . .
# A warning fails the build: an image is not made of a build that has one.
RUN make server bot 2>&1 | tee /tmp/make.log && test -x build/openbc-server && test -x build/openbc-bot \
    && ! grep -q 'warning:' /tmp/make.log
RUN gcc -std=c11 -Wall -Wextra -Wpedantic -Werror -O2 -o build/openbc-probe deploy/dedicated-server/probe.c \
    && gcc -std=c11 -Wall -Wextra -Wpedantic -Werror -O2 -o build/openbc-logkeep deploy/dedicated-server/logkeep.c

FROM ubuntu:24.04
# Python is for rcon.py, run inside the container by update.sh, restart.sh and rcon.sh.
RUN apt-get update && apt-get install -y --no-install-recommends python3 && rm -rf /var/lib/apt/lists/*
RUN useradd --uid 10900 --no-create-home --shell /usr/sbin/nologin openbc \
    && install -d -o openbc -g openbc -m 0750 /var/log/openbc /run/openbc /var/lib/openbc
COPY --from=build /src/build/openbc-server /src/build/openbc-bot /src/build/openbc-probe /src/build/openbc-logkeep /opt/openbc/
COPY --from=build /src/tools/rcon.py /opt/openbc/rcon.py
COPY --from=build /src/data /opt/openbc/data
COPY --from=build /src/manifests /opt/openbc/manifests
COPY --from=build --chmod=755 /src/deploy/dedicated-server/entrypoint.sh /src/deploy/dedicated-server/health.sh /opt/openbc/
USER openbc
ENTRYPOINT ["/opt/openbc/entrypoint.sh"]
