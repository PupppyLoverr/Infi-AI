#!/usr/bin/env bash
set -euo pipefail
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export HOME="$tmp" XDG_DATA_HOME="$tmp/data" XDG_CONFIG_HOME="$tmp/config"
export XDG_CACHE_HOME="$tmp/cache" XDG_RUNTIME_DIR="$tmp"
export FLATPAK_USER_DIR="$tmp/user" FLATPAK_SYSTEM_DIR="$tmp/system"
cd "$tmp"
arch=$(flatpak --default-arch)
id=org.example.StoreCheck
ref="app/$id/$arch/stable"
mkdir -p runtime/usr/lib runtime/files runtime/export app/files/bin app/export
echo fixture > runtime/usr/lib/test-data
printf '[Runtime]\nname=org.example.Platform\n' > runtime/metadata
printf '[Application]\nname=%s\nruntime=org.example.Platform/%s/stable\ncommand=check\n' "$id" "$arch" > app/metadata
flatpak build-export --runtime repo runtime stable
echo first > app/files/bin/check
flatpak build-export repo app stable
flatpak remote-add --user --no-gpg-verify local-test "file://$tmp/repo"
"$1" install "$ref"
active="$FLATPAK_USER_DIR/$ref/active/files/bin/check"
grep -qx first "$active"
echo second > app/files/bin/check
flatpak build-export repo app stable
"$1" update "$ref"
grep -qx second "$active"
"$1" remove "$ref"
test ! -e "$active"
