#!/bin/sh
# Builds a merged header/library prefix + BLOOD_CC wrapper for Blood pkg/ui on Linux.
#
# Run inside an environment with the development packages, e.g. on NixOS:
#   nix-shell -p clang vulkan-loader vulkan-headers mesa wayland libxkbcommon \
#     libx11 libxcb xorgproto freetype harfbuzz fontconfig pkg-config unzip \
#     --run scripts/setup-linux-gui.sh
#
# Then build Vena with:
#   BLOOD_CPU=generic BLOOD_CC="$PREFIX/bin/wgpu-clang" blood build -o vena
set -eu

PREFIX="${1:-${HOME:-/tmp}/.local/share/vena-gui-sysroot}"
WGPU_VERSION="${WGPU_VERSION:-v29.0.1.1}"
# Prefer Clang (pkg/ui requires Clang 19+); ignore a pre-set CC=gcc in the environment.
if command -v clang >/dev/null 2>&1; then
    CC_BIN="$(command -v clang)"
elif [ -n "${CC:-}" ] && command -v "$CC" >/dev/null 2>&1; then
    CC_BIN="$(command -v "$CC")"
elif command -v cc >/dev/null 2>&1; then
    CC_BIN="$(command -v cc)"
else
    echo "clang or cc is required" >&2
    exit 1
fi
mkdir -p "$PREFIX/include/clang" "$PREFIX/include/glibc" "$PREFIX/include/base" "$PREFIX/lib" "$PREFIX/bin"

need_pkg() {
    command -v pkg-config >/dev/null 2>&1 || { echo "pkg-config is required" >&2; exit 1; }
    pkg-config --exists "$1" || { echo "missing development package: $1" >&2; exit 1; }
}

for pkg in wayland-client xkbcommon x11 xcb xcb-randr freetype2 harfbuzz fontconfig vulkan; do
    need_pkg "$pkg"
done

# wgpu-native v29 (only the Linux x86_64 release is used here).
if [ ! -f "$PREFIX/include/base/webgpu/webgpu.h" ]; then
    tmp="$(mktemp -d)"
    url="https://github.com/gfx-rs/wgpu-native/releases/download/${WGPU_VERSION}/wgpu-linux-x86_64-release.zip"
    echo "downloading $url"
    curl -fL --retry 3 -o "$tmp/wgpu.zip" "$url"
    unzip -q -o "$tmp/wgpu.zip" -d "$tmp/wgpu"
    cp -rL "$tmp/wgpu/include/webgpu" "$PREFIX/include/base/"
    cp -L "$tmp/wgpu/lib/libwgpu_native.so" "$PREFIX/lib/"
    rm -rf "$tmp"
fi

# Copy C library headers through pkg-config so Blood's package-root include check passes.
for pkg in wayland-client xkbcommon x11 xcb xcb-randr freetype2 harfbuzz fontconfig vulkan; do
    for inc in $(pkg-config --cflags-only-I "$pkg" | sed 's/^-I//'); do
        [ -d "$inc" ] && cp -rL --no-preserve=mode "$inc/." "$PREFIX/include/base/"
    done
done

# Keep the compiler's resource headers and libc headers in separate include
# directories: glibc headers use #include_next, which breaks when everything
# is flattened into one directory.
resource="$("$CC_BIN" -print-resource-dir)/include"
if [ -d "$resource" ]; then
    cp -rL --no-preserve=mode "$resource/." "$PREFIX/include/clang/"
fi
search="$("$CC_BIN" -E -Wp,-v -xc /dev/null 2>&1 | sed -n '/#include <...> search starts here:/,/End of search list./p' | sed '1d;$d' | sed 's/^ *//;s/ *$//')"
for d in $search; do
    [ -d "$d" ] || continue
    [ "$d" = "$resource" ] && continue
    cp -rL --no-preserve=mode "$d/." "$PREFIX/include/glibc/"
done
chmod -R u+w "$PREFIX/include"

# Collect link flags and rpaths from pkg-config (plus the bundled wgpu lib).
LIBS="-lwgpu_native"
RPATH="-Wl,-rpath,$PREFIX/lib"
LFLAGS=""
for pkg in wayland-client xkbcommon x11 xcb xcb-randr freetype2 harfbuzz fontconfig vulkan; do
    for l in $(pkg-config --libs-only-l "$pkg"); do
        case " $LIBS " in *" $l "*) ;; *) LIBS="$LIBS $l" ;; esac
    done
    for l in $(pkg-config --libs-only-L "$pkg" | tr ' ' '\n' | sed 's/^-L//'); do
        [ -n "$l" ] || continue
        LFLAGS="$LFLAGS -L$l"
        RPATH="$RPATH -Wl,-rpath,$l"
    done
done

cat > "$PREFIX/bin/wgpu-clang" <<EOF
#!/bin/sh
P='$PREFIX'
exec '$CC_BIN' \\
  -DUI_LINUX_HAS_WGPU=1 \\
  -nostdinc \\
  -I"\$P/include/clang" \\
  -I"\$P/include/glibc" \\
  -I"\$P/include/base" \\
  -L"\$P/lib" \\
  $LFLAGS \\
  $LIBS \\
  $RPATH \\
  "\$@"
EOF
chmod +x "$PREFIX/bin/wgpu-clang"

echo "wrote $PREFIX/bin/wgpu-clang"
echo "build with: BLOOD_CPU=generic BLOOD_CC=$PREFIX/bin/wgpu-clang blood build -o vena"
