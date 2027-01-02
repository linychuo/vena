#!/bin/sh
# Builds a relocatable Vena tarball (Vena + vena-tray + wgpu-native lib + icon).
# Used by the GitHub release workflow and as the artifact consumed by
# linychuo/nix-packages. Requires patchelf.
set -eu

ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
VERSION="${1:-0.1.0}"
ARCH="${2:-x86_64}"
WGPU_LIB="${WGPU_LIB:-$ROOT/bin/libwgpu_native.so}"
NAME="vena-${VERSION}-linux-${ARCH}"
BASE="$ROOT/build/tarball"
STAGE="$BASE/$NAME"
OUT="$ROOT/build/${NAME}.tar.gz"

if [ ! -x "$ROOT/vena" ]; then
    echo "missing $ROOT/vena; build first" >&2
    exit 1
fi
if [ ! -x "$ROOT/bin/vena-tray" ]; then
    echo "missing $ROOT/bin/vena-tray; run scripts/build-tray.sh first" >&2
    exit 1
fi
if [ ! -f "$WGPU_LIB" ]; then
    echo "missing $WGPU_LIB (copy it from the sysroot lib/)" >&2
    exit 1
fi
if ! command -v patchelf >/dev/null 2>&1; then
    echo "patchelf is required" >&2
    exit 1
fi

rm -rf "$STAGE"
mkdir -p "$STAGE/bin" "$STAGE/lib" "$STAGE/share/icons/hicolor/scalable/apps" "$STAGE/share/vena"

cp "$ROOT/vena" "$STAGE/bin/.vena-unwrapped"
cp "$ROOT/bin/vena-tray" "$STAGE/bin/vena-tray"
cp "$WGPU_LIB" "$STAGE/lib/libwgpu_native.so"
cp "$ROOT/assets/vena.svg" "$STAGE/share/icons/hicolor/scalable/apps/vena.svg"
cp "$ROOT/scripts/setup-tun.sh" "$STAGE/share/vena/setup-tun.sh"
chmod 0755 "$STAGE/share/vena/setup-tun.sh"
cp "$ROOT/README.md" "$STAGE/README.md"
chmod 0755 "$STAGE/bin/.vena-unwrapped" "$STAGE/bin/vena-tray"

patchelf --set-rpath '$ORIGIN/../lib' "$STAGE/bin/.vena-unwrapped"

cat > "$STAGE/bin/vena" <<'EOF'
#!/bin/sh
HERE="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
if [ -n "$LD_LIBRARY_PATH" ]; then
  export LD_LIBRARY_PATH="$HERE/../lib:$LD_LIBRARY_PATH"
else
  export LD_LIBRARY_PATH="$HERE/../lib"
fi
export VENA_TRAY="$HERE/vena-tray"
export VENA_BIN="$HERE/vena"
export VENA_ICON="$HERE/../share/icons/hicolor/scalable/apps/vena.svg"
export VENA_SETUP_TUN="$HERE/../share/vena/setup-tun.sh"
exec "$HERE/.vena-unwrapped" "$@"
EOF
chmod 0755 "$STAGE/bin/vena"

mkdir -p "$ROOT/build"
rm -f "$OUT"
tar -C "$BASE" -czf "$OUT" "$NAME"
echo "built $OUT"
