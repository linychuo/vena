#!/bin/sh
# Downloads a pinned mihomo release into ./bin/mihomo.
set -eu

VERSION="${MIHOMO_VERSION:-v1.19.36}"
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
OUT_DIR="$ROOT/bin"
OUT="$OUT_DIR/mihomo"

os="$(uname -s)"
arch="$(uname -m)"

case "$os:$arch" in
    Linux:x86_64) asset="mihomo-linux-amd64-compatible-${VERSION}.gz"; zip=false ;;
    Linux:aarch64|Linux:arm64) asset="mihomo-linux-arm64-${VERSION}.gz"; zip=false ;;
    Darwin:arm64) asset="mihomo-darwin-arm64-${VERSION}.gz"; zip=false ;;
    Darwin:x86_64) asset="mihomo-darwin-amd64-${VERSION}.gz"; zip=false ;;
    *) echo "unsupported platform: $os $arch" >&2; exit 1 ;;
esac

mkdir -p "$OUT_DIR"
url="https://github.com/MetaCubeX/mihomo/releases/download/${VERSION}/${asset}"
tmp="$OUT_DIR/.mihomo.download"
echo "downloading $url"
curl -fL --retry 3 -o "$tmp" "$url"
gunzip -c "$tmp" > "$OUT"
rm -f "$tmp"
chmod +x "$OUT"
echo "installed $OUT"
"$OUT" -v
