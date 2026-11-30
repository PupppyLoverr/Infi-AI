#!/usr/bin/env bash
# Builds the nexiloopOS live ISO: Cutefish's live-build profile
# (os/cutefish/packaging/iso) with our overlay (os/nexiloop/iso/config) on top.
# Run as root on Debian 13 with live-build installed (CI runs it in a
# debian:trixie container). Usage: build.sh NAME [WORKDIR]
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
name="${1:-nexiloopOS-debian-13-$(dpkg --print-architecture)}"
work="${2:-$here/work}"

mkdir -p "$work"
# Keep live-build's package cache between builds (CI restores it).
find "$work" -mindepth 1 -maxdepth 1 ! -name cache -exec rm -rf {} +
cp -a "$root/os/cutefish/packaging/iso/." "$work/"
cp -a "$here/config/." "$work/config/"

# Package-list edits: drop what nexiloopOS does not ship by default.
if [[ -f "$here/remove.list" ]]; then
    while read -r pkg; do
        [[ -z "$pkg" || "$pkg" == \#* ]] && continue
        sed -i "/^${pkg}\$/d" "$work"/config/package-lists/*.list.chroot
    done < "$here/remove.list"
fi

# Our live user and host name.
sed -i 's/username=cutefish hostname=cutefish/username=nexiloop hostname=nexiloop/' "$work/build.sh"

cd "$work"
./build.sh "$name"
ls -l "$name.iso"
