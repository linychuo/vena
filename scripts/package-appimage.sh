#!/bin/sh
# Builds a Vena AppImage from an existing ./vena + ./bin/vena-tray + ./bin/mihomo.
# Requires appimagetool on PATH (or APPIMAGETOOL=/path/to/appimagetool).
# On NixOS try: nix-shell -p appimagekit --run scripts/package-appimage.sh
set -eu

ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
VERSION="${1:-0.1.0}"
ARCH="${2:-x86_64}"
APPDIR="$ROOT/build/AppDir"
OUT="$ROOT/build/Vena-${VERSION}-${ARCH}.AppImage"

if [ ! -x "$ROOT/vena" ]; then
    echo "missing $ROOT/vena; build first" >&2
    exit 1
fi
if [ ! -x "$ROOT/bin/mihomo" ]; then
    echo "missing $ROOT/bin/mihomo; run scripts/get-mihomo.sh first" >&2
    exit 1
fi
APPIMAGETOOL="${APPIMAGETOOL:-appimagetool}"
if ! command -v "$APPIMAGETOOL" >/dev/null 2>&1; then
    echo "appimagetool is required (set APPIMAGETOOL=/path/to/appimagetool)" >&2
    exit 1
fi

rm -rf "$APPDIR"
mkdir -p "$APPDIR/usr/bin" "$APPDIR/usr/lib" \
    "$APPDIR/usr/share/applications" "$APPDIR/usr/share/icons/hicolor/scalable/apps" \
    "$APPDIR/usr/share/vena"

cp "$ROOT/vena" "$APPDIR/usr/bin/vena"
cp "$ROOT/bin/mihomo" "$APPDIR/usr/bin/mihomo"
chmod 0755 "$APPDIR/usr/bin/vena" "$APPDIR/usr/bin/mihomo"
if [ -x "$ROOT/bin/vena-tray" ]; then
    cp "$ROOT/bin/vena-tray" "$APPDIR/usr/bin/vena-tray"
    chmod 0755 "$APPDIR/usr/bin/vena-tray"
fi
cp "$ROOT/assets/vena.desktop" "$APPDIR/vena.desktop"
cp "$ROOT/assets/vena.svg" "$APPDIR/vena.svg"
cp "$ROOT/assets/vena.svg" "$APPDIR/.DirIcon"
cp "$ROOT/assets/vena.svg" "$APPDIR/usr/share/icons/hicolor/scalable/apps/vena.svg"
cp "$ROOT/scripts/setup-tun.sh" "$APPDIR/usr/share/vena/setup-tun.sh"
chmod 0755 "$APPDIR/usr/share/vena/setup-tun.sh"

# Bundle the non-glibc shared libraries the binaries need. The Vulkan loader is
# bundled, but the Vulkan ICD (GPU driver) must be provided by the host.
for bin in "$APPDIR/usr/bin/vena" "$APPDIR/usr/bin/mihomo" "$APPDIR/usr/bin/vena-tray"; do
    [ -x "$bin" ] || continue
    ldd "$bin" 2>/dev/null | while read -r _ arrow path _; do
        [ "$arrow" = "=>" ] || continue
        [ -n "$path" ] && [ -f "$path" ] || continue
        case "$path" in
            */ld-linux*|*/libc.so.*|*/libm.so.*|*/libpthread.so.*|*/libdl.so.*|*/librt.so.*|*/libgcc_s.so.*|*/libresolv.so.*|*/libutil.so.*) continue ;;
        esac
        base="$(basename "$path")"
        [ -f "$APPDIR/usr/lib/$base" ] || cp -L "$path" "$APPDIR/usr/lib/$base"
    done
done

if command -v patchelf >/dev/null 2>&1; then
    for bin in "$APPDIR/usr/bin/vena" "$APPDIR/usr/bin/mihomo" "$APPDIR/usr/bin/vena-tray"; do
        [ -x "$bin" ] || continue
        patchelf --set-rpath '$ORIGIN/../lib' "$bin" 2>/dev/null || true
    done
fi

cat > "$APPDIR/AppRun" <<'EOF'
#!/bin/sh
HERE="$(CDPATH= cd -- "$(dirname -- "$(readlink -f "$0")")" && pwd)"
export LD_LIBRARY_PATH="$HERE/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export VENA_ICON="$HERE/vena.svg"
exec "$HERE/usr/bin/vena" "$@"
EOF
chmod 0755 "$APPDIR/AppRun"

ARCH="$ARCH" "$APPIMAGETOOL" "$APPDIR" "$OUT"
echo "built $OUT"
