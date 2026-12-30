#!/bin/sh
# Back to the image before the last update.sh. People in are cut off.
set -eu
cd "$(dirname "$0")"
before=$(sed -n 's/^OPENBC_TAG_BEFORE=//p' .env 2>/dev/null || true)
[ -n "$before" ] || { echo "nothing to go back to" >&2; exit 1; }
exec sh update.sh "$before" --anyway
