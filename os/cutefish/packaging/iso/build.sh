#!/usr/bin/env bash
set -euo pipefail

if [[ $EUID -ne 0 ]]; then
    echo "This script must be run as root." >&2
    exit 1
fi

cd "$(dirname "$0")"

ARCH="$(dpkg --print-architecture)"
# A BIOS-bootable hybrid image exists only for amd64; arm64 boots UEFI alone.
if [[ "$ARCH" == amd64 ]]; then
    IMAGE=iso-hybrid
    OPTIONS=()
    ISO="live-image-$ARCH.hybrid.iso"
else
    IMAGE=iso
    OPTIONS=(--bootloaders grub-efi)
    ISO="live-image-$ARCH.iso"
fi

lb clean --purge || true

# Prefer the exact packages built from this monorepo over the rolling upstream
# archive. live-build copies includes.chroot verbatim before hooks run.
mkdir -p config/includes.chroot/opt/nexiloop/packages
rm -f config/includes.chroot/opt/nexiloop/packages/*.deb
if compgen -G "../out/debian/*.deb" >/dev/null; then
    for package in ../out/debian/*.deb; do
        [[ "$package" == *-dbgsym_* ]] || cp "$package" config/includes.chroot/opt/nexiloop/packages/
    done
fi
if compgen -G "../../../nexiloop/packaging/out/debian/*.deb" >/dev/null; then
    cp ../../../nexiloop/packaging/out/debian/*.deb config/includes.chroot/opt/nexiloop/packages/
fi

lb config \
    --mode debian \
    --distribution trixie \
    --architecture "$ARCH" \
    --binary-image "$IMAGE" \
    "${OPTIONS[@]}" \
    --archive-areas "main contrib non-free-firmware" \
    --apt-recommends false \
    --initsystem systemd \
    --security false \
    --bootappend-live "boot=live components quiet loglevel=3 splash plymouth.force-scale=1 username=nexiloop hostname=nexiloopos nouveau.atomic=1"

lb build

if [[ ! -f "$ISO" ]]; then
    echo "Expected ISO was not produced: $ISO" >&2
    exit 1
fi

NAME="${1:-nexiloopos-debian-13-$ARCH}"
mv "$ISO" "$NAME.iso"
if [[ -f "live-image-$ARCH.packages" ]]; then
    mv "live-image-$ARCH.packages" "$NAME.packages"
fi
