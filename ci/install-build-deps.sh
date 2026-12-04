#!/usr/bin/env bash
# Installs the Build-Depends of the Cutefish packages we fork (compositor, toolkit, dm, installer, computer-use, apps).
set -Eeuo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)/os/cutefish/packaging/debian"
deps=$(for c in "$here"/*/debian/control; do
  awk '/^Build-Depends:/{f=1;sub(/^Build-Depends:/,"")} f&&/^[A-Z][A-Za-z-]*:/&&!/^Build-Depends:/{f=0} f' "$c"
done | tr ',' '\n' | sed 's/([^)]*)//g; s/\[[^]]*\]//g; s/<[^>]*>//g; s/|.*//' | awk '{print $1}' | grep -v '^$' | grep -v '^cutefish' | sort -u)
export DEBIAN_FRONTEND=noninteractive
SUDO=()
[ "${EUID:-$(id -u)}" -ne 0 ] && SUDO=(sudo)
"${SUDO[@]}" apt-get install -y -q --no-install-recommends $deps
