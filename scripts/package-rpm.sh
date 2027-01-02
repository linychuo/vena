#!/bin/sh
# Builds an RPM containing vena, vena-tray and mihomo.
# Requires rpmbuild (on NixOS: nix-shell -p rpm --run scripts/package-rpm.sh).
set -eu

ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
VERSION="${1:-0.1.0}"
ARCH="${2:-x86_64}"
TOP="$ROOT/build/rpm"
OUT="$ROOT/build/rpm/RPMS"

if [ ! -x "$ROOT/vena" ]; then
    echo "missing $ROOT/vena; build first" >&2
    exit 1
fi
if [ ! -x "$ROOT/bin/mihomo" ]; then
    echo "missing $ROOT/bin/mihomo; run scripts/get-mihomo.sh first" >&2
    exit 1
fi
if ! command -v rpmbuild >/dev/null 2>&1; then
    echo "rpmbuild is required (try: nix-shell -p rpm --run scripts/package-rpm.sh)" >&2
    exit 1
fi

rm -rf "$TOP"
mkdir -p "$TOP/SPECS" "$TOP/BUILD" "$TOP/RPMS" "$TOP/SRPMS" "$TOP/SOURCES"

spec="$TOP/SPECS/vena.spec"
{
    echo "Name: vena"
    echo "Version: $VERSION"
    echo "Release: 1"
    echo "Summary: Desktop proxy client for mihomo"
    echo "License: Proprietary"
    echo "BuildArch: $ARCH"
    echo "AutoReqProv: no"
    echo "Requires: glibc, gtk3, libayatana-appindicator"
    echo
    echo "%description"
    echo "A native Blood desktop UI to manage Clash profiles, mihomo proxies,"
    echo "subscriptions, connections, logs, system proxy and TUN."
    echo
    echo "%install"
    echo "mkdir -p %{buildroot}/usr/bin"
    echo "mkdir -p %{buildroot}/usr/share/applications"
    echo "mkdir -p %{buildroot}/usr/share/icons/hicolor/scalable/apps"
    echo "mkdir -p %{buildroot}/usr/share/doc/vena"
    echo "mkdir -p %{buildroot}/usr/share/vena"
    echo "cp '$ROOT/vena' %{buildroot}/usr/bin/vena"
    echo "cp '$ROOT/bin/mihomo' %{buildroot}/usr/bin/mihomo"
    if [ -x "$ROOT/bin/vena-tray" ]; then
        echo "cp '$ROOT/bin/vena-tray' %{buildroot}/usr/bin/vena-tray"
    fi
    if [ -f "${WGPU_LIB:-$ROOT/bin/libwgpu_native.so}" ]; then
        echo "mkdir -p %{buildroot}/usr/lib/vena"
        echo "cp '${WGPU_LIB:-$ROOT/bin/libwgpu_native.so}' %{buildroot}/usr/lib/vena/libwgpu_native.so"
        echo "if command -v patchelf >/dev/null 2>&1; then patchelf --set-rpath '\$ORIGIN/../lib/vena' %{buildroot}/usr/bin/vena; fi"
    fi
    echo "cp '$ROOT/assets/vena.svg' %{buildroot}/usr/share/icons/hicolor/scalable/apps/vena.svg"
    echo "cp '$ROOT/assets/vena.desktop' %{buildroot}/usr/share/applications/vena.desktop"
    echo "cp '$ROOT/scripts/setup-tun.sh' %{buildroot}/usr/share/vena/setup-tun.sh"
    echo "chmod 0755 %{buildroot}/usr/share/vena/setup-tun.sh"
    echo "cp '$ROOT/README.md' %{buildroot}/usr/share/doc/vena/README.md"
    echo
    echo "%files"
    echo "/usr/bin/vena"
    echo "/usr/bin/mihomo"
    if [ -x "$ROOT/bin/vena-tray" ]; then
        echo "/usr/bin/vena-tray"
    fi
    if [ -f "${WGPU_LIB:-$ROOT/bin/libwgpu_native.so}" ]; then
        echo "/usr/lib/vena/libwgpu_native.so"
    fi
    echo "/usr/share/applications/vena.desktop"
    echo "/usr/share/icons/hicolor/scalable/apps/vena.svg"
    echo "/usr/share/vena/setup-tun.sh"
    echo "/usr/share/doc/vena/README.md"
} > "$spec"

rpmbuild --define "_topdir $TOP" -bb "$spec"
echo "built $(find "$OUT" -name 'vena-*.rpm' | head -1)"
