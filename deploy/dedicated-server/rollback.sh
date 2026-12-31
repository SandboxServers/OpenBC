#!/bin/sh
# Back to the image before the last update.sh, at once. Those playing get a last word, where
# the servers can give one, and are cut off.
set -eu
cd "$(dirname "$0")"
exec sh update.sh --before --anyway
