#!/bin/sh
# Builds native/vena-tray.c into bin/vena-tray.
# Requires GTK3, libayatana-appindicator and a C compiler. On NixOS the easiest
# way is: nix-shell -p gtk3 libayatana-appindicator pkg-config --run scripts/build-tray.sh
set -eu
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
mkdir -p "$ROOT/bin"
if command -v pkg-config >/dev/null 2>&1; then
    cc -O2 -Wall -Wextra "$ROOT/native/vena-tray.c" \
        $(pkg-config --cflags --libs gtk+-3.0 ayatana-appindicator3-0.1 x11) \
        -o "$ROOT/bin/vena-tray"
else
    echo "pkg-config is required (try: nix-shell -p gtk3 libayatana-appindicator pkg-config --run scripts/build-tray.sh)" >&2
    exit 1
fi
echo "built $ROOT/bin/vena-tray"
