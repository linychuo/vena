#!/bin/sh
set -eu

BLOOD="${BLOOD:-blood}"
if [ ! -x "$BLOOD" ] && [ -x /tmp/opencode/tools/blood-q ]; then
    BLOOD=/tmp/opencode/tools/blood-q
fi

"$BLOOD" check --all-errors
"$BLOOD" test
