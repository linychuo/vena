#!/bin/sh
set -eu

ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
BLOOD="${BLOOD:-blood}"
if [ ! -x "$BLOOD" ] && [ -x /tmp/opencode/tools/blood-q ]; then
    BLOOD=/tmp/opencode/tools/blood-q
fi

cd "$ROOT"
"$BLOOD" check --all-errors
"$BLOOD" test
"$BLOOD" build --release --opt 3 -o "$ROOT/marrow"
