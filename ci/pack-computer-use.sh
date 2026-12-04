#!/usr/bin/env bash
# Builds os/cutefish/computer-use (cargo) and packages it as nexiloop-computer-use, which diverts the
# stock /usr/bin/cutefish-computer-use (the compositor trusts only that path) and ships the MCP
# manifest for the Agent Desktop tools.
#   ci/pack-computer-use.sh [OUTDIR]
set -Eeuo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$(realpath -m "${1:-${OUT:-out/rust-debs}}")"
SRC="$here/os/cutefish/computer-use"
ARCH="${ARCH:-$(dpkg --print-architecture)}"
VER="${VER:-1.0~$(date +%Y%m%d%H%M)}"
TARGET="${CARGO_TARGET_DIR:-$here/.build/computer-use-target}"
(cd "$SRC" && CARGO_TARGET_DIR="$TARGET" cargo build --release --locked)
root=$(mktemp -d); chmod 755 "$root"; trap 'rm -rf "$root"' EXIT
install -Dm755 "$TARGET/release/cutefish-computer-use" "$root/usr/bin/cutefish-computer-use"
strip --strip-unneeded "$root/usr/bin/cutefish-computer-use"
install -Dm644 "$here/os/nexiloop/agent-desktop/nexiloop-agent-desktop.mcp.json" \
  "$root/usr/share/nexiloop/mcp/nexiloop-agent-desktop.mcp.json"
mkdir -p "$root/DEBIAN"
deps=$(cd "$root" && mkdir -p debian && touch debian/control && dpkg-shlibdeps -O -e usr/bin/cutefish-computer-use 2>/dev/null | sed 's/^shlibs:Depends=//'; rm -rf "$root/debian")
cat > "$root/DEBIAN/control" <<CTL
Package: nexiloop-computer-use
Version: $VER
Architecture: $ARCH
Maintainer: nexiloopOS <nexiloop@users.noreply.github.com>
Depends: cutefish-computer-use, ${deps:-libc6}
Section: utils
Priority: optional
Description: nexiloop fork of cutefish-computer-use (look, notch and Agent Desktop tools)
 Built from os/cutefish/computer-use. Diverts the stock MCP server binary.
CTL
cat > "$root/DEBIAN/preinst" <<'S'
#!/bin/sh
set -e
dpkg-divert --package nexiloop-computer-use --add --rename --divert /usr/bin/cutefish-computer-use.cutefish /usr/bin/cutefish-computer-use
S
cat > "$root/DEBIAN/postrm" <<'S'
#!/bin/sh
set -e
if [ "$1" = remove ] || [ "$1" = purge ]; then
  dpkg-divert --package nexiloop-computer-use --remove --rename --divert /usr/bin/cutefish-computer-use.cutefish /usr/bin/cutefish-computer-use
fi
S
chmod 755 "$root/DEBIAN/preinst" "$root/DEBIAN/postrm"
mkdir -p "$OUT"; rm -f "$OUT"/nexiloop-computer-use_*.deb
dpkg-deb --root-owner-group -Zzstd -b "$root" "$OUT/nexiloop-computer-use_${VER}_${ARCH}.deb"
