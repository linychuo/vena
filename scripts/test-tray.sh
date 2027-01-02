#!/bin/sh
# Compiles the tray helper with warnings as errors and checks its CLI.
# Requires GTK3, libayatana-appindicator and pkg-config.
set -eu
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
OUT="${TMPDIR:-/tmp}/vena-tray-test.$$"
trap 'rm -f "$OUT"' EXIT

if ! command -v pkg-config >/dev/null 2>&1; then
    echo "pkg-config is required (try: nix-shell -p gtk3 libayatana-appindicator pkg-config --run scripts/test-tray.sh)" >&2
    exit 1
fi
pkg-config --exists gtk+-3.0 ayatana-appindicator3-0.1 x11 || {
    echo "missing development packages: gtk+-3.0, ayatana-appindicator3-0.1, x11" >&2
    exit 1
}
"${CC:-cc}" -O2 -Wall -Wextra -Werror "$ROOT/native/vena-tray.c" \
    $(pkg-config --cflags --libs gtk+-3.0 ayatana-appindicator3-0.1 x11) -o "$OUT"
"$OUT" --help | grep -q "usage: vena-tray"
echo "vena-tray test passed"
