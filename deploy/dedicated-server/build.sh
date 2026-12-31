#!/bin/sh
# Builds the image of one commit, tagged with its short name.   sh build.sh <commit>
set -eu
[ $# = 1 ] || { echo "usage: build.sh <commit>" >&2; exit 2; }
top=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
commit=$(git -C "$top" rev-parse --verify "$1^{commit}")
tag=$(git -C "$top" rev-parse --short=12 "$commit")
git -C "$top" archive --format=tar "$commit" |
    docker build -t "openbc-server:$tag" -f deploy/dedicated-server/Dockerfile -
echo "$tag"
