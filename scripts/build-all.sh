#!/bin/sh
# Builds Vena end-to-end on Linux: sysroot wrapper, tray helper, mihomo, binary.
# Environment overrides:
#   BLOOD        blood compiler binary (default: blood on PATH or ~/.local/blood/blood)
#   BLOOD_CC     compiler wrapper (default: $VENA_SYSROOT/bin/wgpu-clang)
#   VENA_SYSROOT sysroot prefix (default: $HOME/.local/share/vena-gui-sysroot)
#   BLOOD_CPU    passed through (default: generic)
set -eu
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
PREFIX="${VENA_SYSROOT:-${HOME:-/tmp}/.local/share/vena-gui-sysroot}"

if [ -z "${BLOOD:-}" ]; then
    if command -v blood >/dev/null 2>&1; then
        BLOOD="$(command -v blood)"
    elif [ -x "${HOME:-/tmp}/.local/blood/blood" ]; then
        BLOOD="${HOME:-/tmp}/.local/blood/blood"
    else
        echo "blood compiler not found; install Blood 0.0.30 or set BLOOD=/path/to/blood" >&2
        exit 1
    fi
fi

if [ ! -x "$PREFIX/bin/wgpu-clang" ]; then
    "$ROOT/scripts/setup-linux-gui.sh" "$PREFIX"
fi
if [ ! -x "$ROOT/bin/vena-tray" ]; then
    "$ROOT/scripts/build-tray.sh"
fi
if [ ! -x "$ROOT/bin/mihomo" ]; then
    "$ROOT/scripts/get-mihomo.sh"
fi

export BLOOD_CC="${BLOOD_CC:-$PREFIX/bin/wgpu-clang}"
export BLOOD_CPU="${BLOOD_CPU:-generic}"
"$BLOOD" check
"$BLOOD" test
"$BLOOD" build -o "$ROOT/vena"
echo "built $ROOT/vena"
