#!/bin/sh
# Sets up Linux TUN support for Vena.
# - grants cap_net_admin/cap_net_raw to bin/mihomo (no root needed at runtime)
# - adds an ip rule so mihomo's own outgoing traffic (routing-mark 0x868) uses the
#   main routing table and does not loop back into the TUN device
# - --with-dns additionally points /etc/resolv.conf at public DNS servers so system
#   lookups work through mihomo's TUN DNS hijack (backs up the original file)
# Requires sudo. Re-run after re-downloading mihomo.
# Usage: sudo ./scripts/setup-tun.sh [--with-dns] | [--remove]
set -eu

ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
BIN="$ROOT/bin/mihomo"
MARK="0x868"
PREF="8999"
RESOLV="/etc/resolv.conf"
BACKUP="/etc/resolv.conf.vena.bak"
CMD="${1:-}"

if [ ! -x "$BIN" ]; then
    echo "mihomo binary not found: $BIN" >&2
    echo "run scripts/get-mihomo.sh first" >&2
    exit 1
fi

if [ "$CMD" = "--remove" ]; then
    sudo ip rule del fwmark "$MARK" lookup main pref "$PREF" 2>/dev/null || true
    sudo setcap -r "$BIN" 2>/dev/null || true
    if [ -f "$BACKUP" ]; then
        sudo cp -p "$BACKUP" "$RESOLV"
        sudo rm -f "$BACKUP"
        echo "restored $RESOLV from backup"
    fi
    echo "removed: file capabilities, fwmark $MARK ip rule, optional DNS override"
    exit 0
fi

if ! command -v setcap >/dev/null 2>&1; then
    echo "setcap is required (libcap / libcap2-bin)" >&2
    exit 1
fi
if ! command -v ip >/dev/null 2>&1; then
    echo "ip (iproute2) is required" >&2
    exit 1
fi
if [ ! -c /dev/net/tun ]; then
    echo "warning: /dev/net/tun does not exist; load the tun module or run in a host that exposes it" >&2
fi

sudo setcap cap_net_admin,cap_net_raw+eip "$BIN"
if ! ip rule show | grep -q "fwmark $MARK"; then
    sudo ip rule add fwmark "$MARK" lookup main pref "$PREF"
fi

if [ "$CMD" = "--with-dns" ]; then
    if [ ! -f "$BACKUP" ]; then
        sudo cp -p "$RESOLV" "$BACKUP"
    fi
    printf 'nameserver 223.5.5.5\nnameserver 1.1.1.1\n' | sudo tee "$RESOLV" >/dev/null
    echo "system DNS set to 223.5.5.5 / 1.1.1.1 (backup: $BACKUP)"
fi

echo "capabilities on $BIN:"
getcap "$BIN" || true
echo "ip rule:"
ip rule show | grep "fwmark $MARK" || true
echo "done. Start with: vena --tun"
if [ "$CMD" = "--with-dns" ]; then
    echo "DNS override active; undo with: sudo $0 --remove"
fi
