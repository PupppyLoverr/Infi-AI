#!/usr/bin/env bash
# Prepares a debian:trixie container for the nexiloop builds: base tools, the Cutefish APT suite
# (trixie-nightly, the same one ci/host-setup.sh and the ISO use) and the listed packages.
#   tools/ci/ci-apt.sh [package ...]
set -Eeuo pipefail
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
export DEBIAN_FRONTEND=noninteractive
apt-get update -q
apt-get install -y -q --no-install-recommends ca-certificates curl gnupg git rsync sudo
install -Dm644 "$REPO/ci/apt/cutefish.asc" /etc/apt/keyrings/cutefish.asc
echo 'deb [signed-by=/etc/apt/keyrings/cutefish.asc] https://download.cutefish.org/debian trixie-nightly main' \
  > /etc/apt/sources.list.d/cutefish.list
apt-get update -q
(( $# == 0 )) || apt-get install -y -q --no-install-recommends "$@"
