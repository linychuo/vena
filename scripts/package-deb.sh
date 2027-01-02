#!/bin/sh
# Builds a Debian package containing vena, vena-tray and mihomo.
# Requires dpkg-deb and existing ./vena and ./bin/vena-tray binaries.
set -eu

ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
VERSION="${1:-0.1.0}"
ARCH="${2:-amd64}"
OUT="$ROOT/build/deb"
STAGE="$OUT/vena_${VERSION}_${ARCH}"

if [ ! -x "$ROOT/vena" ]; then
    echo "missing $ROOT/vena; build first (BLOOD_CPU=generic blood build -o vena)" >&2
    exit 1
fi
if [ ! -x "$ROOT/bin/mihomo" ]; then
    echo "missing $ROOT/bin/mihomo; run scripts/get-mihomo.sh first" >&2
    exit 1
fi
if ! command -v dpkg-deb >/dev/null 2>&1; then
    echo "dpkg-deb is required (dpkg-dev / dpkg package)" >&2
    exit 1
fi

rm -rf "$STAGE"
mkdir -p "$STAGE/DEBIAN" "$STAGE/usr/bin" "$STAGE/usr/share/applications" \
    "$STAGE/usr/share/doc/vena" "$STAGE/usr/share/icons/hicolor/scalable/apps" \
    "$STAGE/usr/share/vena"

WGPU_LIB="${WGPU_LIB:-$ROOT/bin/libwgpu_native.so}"

cp "$ROOT/vena" "$STAGE/usr/bin/vena"
cp "$ROOT/bin/mihomo" "$STAGE/usr/bin/mihomo"
chmod 0755 "$STAGE/usr/bin/vena" "$STAGE/usr/bin/mihomo"
if [ -x "$ROOT/bin/vena-tray" ]; then
    cp "$ROOT/bin/vena-tray" "$STAGE/usr/bin/vena-tray"
    chmod 0755 "$STAGE/usr/bin/vena-tray"
fi
if [ -f "$WGPU_LIB" ]; then
    mkdir -p "$STAGE/usr/lib/vena"
    cp "$WGPU_LIB" "$STAGE/usr/lib/vena/libwgpu_native.so"
    if command -v patchelf >/dev/null 2>&1; then
        patchelf --set-rpath '$ORIGIN/../lib/vena' "$STAGE/usr/bin/vena"
    fi
fi
cp "$ROOT/assets/vena.svg" "$STAGE/usr/share/icons/hicolor/scalable/apps/vena.svg"
cp "$ROOT/assets/vena.desktop" "$STAGE/usr/share/applications/vena.desktop"
cp "$ROOT/scripts/setup-tun.sh" "$STAGE/usr/share/vena/setup-tun.sh"
chmod 0755 "$STAGE/usr/share/vena/setup-tun.sh"
cp "$ROOT/README.md" "$STAGE/usr/share/doc/vena/README.md"

cat > "$STAGE/DEBIAN/control" <<EOF
Package: vena
Version: $VERSION
Section: net
Priority: optional
Architecture: $ARCH
Maintainer: Vena
Depends: libc6 (>= 2.27), libgtk-3-0, libayatana-appindicator3-1, libwayland-client0, libxkbcommon0, libx11-6, libxcb1, libxcb-randr0, libfreetype6, libharfbuzz0b, libfontconfig1, libvulkan1
Suggests: libnotify-bin, curl, vulkan-tools
Description: Desktop proxy client for mihomo
 A native Blood desktop UI to manage Clash profiles, mihomo proxies,
 subscriptions, connections, logs, system proxy and TUN.
EOF

chmod 0755 "$STAGE/DEBIAN"
dpkg-deb --root-owner-group --build "$STAGE" "$OUT/vena_${VERSION}_${ARCH}.deb"
echo "built $OUT/vena_${VERSION}_${ARCH}.deb"
