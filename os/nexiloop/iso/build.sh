#!/usr/bin/env bash
# nexiloopOS live ISO: Cutefish's live-build profile (os/cutefish/packaging/iso) kept whole, with the
# nexiloop layer on top: our .debs as local packages, the Reef APT suite, the nexiloop package list,
# the nexiloop Plymouth theme and live user "nexi". Host needs live-build, apt-utils, zstd.
#   sudo os/nexiloop/iso/build.sh [WORKDIR] [DEBDIR]
set -Eeuo pipefail
[[ $EUID -eq 0 ]] || { echo "run as root" >&2; exit 1; }
HERE="$(cd "$(dirname "$0")" && pwd)"; REPO="$(cd "$HERE/../../.." && pwd)"
WORK="${1:-/workspace/infi-ai-iso/work}"; DEBS="${2:-/workspace/infi-ai-debs}"
ARCH="${ARCH:-amd64}"
SOURCE_SHA="${SOURCE_SHA:-$(git -C "$REPO" rev-parse HEAD 2>/dev/null || echo unknown)}"
mkdir -p "$WORK"; cd "$WORK"
if [[ -n "${PURGE:-}" ]]; then lb clean --purge; else lb clean; fi >/dev/null 2>&1 || true
rm -rf config auto
cp -a "$REPO/os/cutefish/packaging/iso/config" config
# Reef (Cutefish's Mac compatibility layer) suite
cp "$REPO/ci/apt/cutefish-reef.asc" config/archives/reef.key.chroot
echo "deb https://download.cutefish.org/reef trixie-nightly main" > config/archives/reef.list.chroot
cp config/archives/cutefish.key config/archives/cutefish.key.chroot 2>/dev/null || true
cp config/archives/cutefish.list config/archives/cutefish.list.chroot 2>/dev/null || true
# our packages
mkdir -p config/packages.chroot
cp "$DEBS"/*.deb config/packages.chroot/
cp "$HERE"/package-lists/*.list.chroot config/package-lists/
# Size: Wine (about 740 MB installed) is fetched by nexiloop-winapps on first use, and the
# firmware-linux-nonfree metapackage is replaced by the desktop firmware it pulls, without the
# server-only SmartNIC/switch blobs (firmware-netronome 144 MB, firmware-marvell-prestera 60 MB);
# --firmware-chroot false stops live-build adding every non-free-firmware package back.
sed -i 's/^firmware-linux-nonfree$/firmware-misc-nonfree\nfirmware-amd-graphics/' config/package-lists/firmware.list.chroot
# Hi-Fi (tabs, history, agent panel) is the browser; Chromium (~330 MB installed) is installed on
# demand from the Setup Assistant's browser page instead of shipping on the image.
# The APT package lists (~150 MB installed, stale soon after the build) are left out too
# (--apt-indices false); what installs packages on demand fetches them first when missing.
sed -i '/^chromium$/d; /^chromium-sandbox$/d' config/package-lists/*.list.chroot
# Vulkan drivers (~80 MB installed): nothing on the desktop uses Vulkan (the compositor, toolkit and
# Ask draw with GL); Windows Apps installs them with Wine, for DXVK and vkd3d.
sed -i '/^mesa-vulkan-drivers$/d' config/package-lists/*.list.chroot
# 2 GB installed-size budget: these are optional components the Setup Assistant offers (and
# nexiloop-setup-helper installs after setup), not part of the image. Wi-Fi/GPU firmware beyond Intel,
# AMD and Realtek (firmware-extra: atheros 95 MB, nvidia 63, mediatek 45, brcm80211 18, misc 13),
# Noto CJK (cjk-fonts, 89 MB; Droid Sans Fallback, 4 MB, keeps CJK text readable meanwhile), git
# (dev-tools, 48 MB). Reef with libclang-cpp19 (136 MB) is installed by nexiloop-macapps on the first
# Mac app, or by mac-apps. The arm64 GRUB packages have no use on this amd64 image.
sed -i '/^firmware-misc-nonfree$/d; /^firmware-atheros$/d; /^firmware-brcm80211$/d; /^firmware-b43-installer$/d; /^firmware-mediatek$/d; /^firmware-nvidia-graphics$/d' config/package-lists/firmware.list.chroot
sed -i 's/^fonts-noto-cjk$/fonts-droid-fallback/; /^git$/d; /^firmware-b43-installer$/d' config/package-lists/*.list.chroot
if [[ "$ARCH" == "amd64" ]]; then
  sed -i '/^grub-efi-arm64-bin$/d; /^grub-efi-arm64-signed$/d' config/package-lists/*.list.chroot
elif [[ "$ARCH" == "arm64" ]]; then
  sed -i '/^grub-pc$/d; /^grub-pc-bin$/d; /^grub-efi-amd64-bin$/d; /^grub-efi-amd64-signed$/d' config/package-lists/*.list.chroot
fi
# The input-method frontends without GTK 4 or Qt 5 (no GTK 4 or Qt 5 app on the desktop; libgtk-4 is
# ~30 MB, the Qt 5 stack the qt5 frontend pulls ~35 MB).
sed -i 's/^fcitx5-frontend-all$/fcitx5-frontend-gtk3\nfcitx5-frontend-qt6/' config/package-lists/*.list.chroot
cp -a "$HERE"/includes.chroot/. config/includes.chroot/
cp "$HERE"/hooks/*.hook.chroot config/hooks/normal/
lb config \
  --mode debian --distribution trixie --architecture "$ARCH" \
  --binary-image iso-hybrid \
  --archive-areas "main contrib non-free-firmware" \
  --firmware-chroot false \
  --apt-recommends false \
  --apt-indices false \
  --apt-source-archives false \
  --apt-options "--yes -o Dpkg::Options::=--force-confdef -o Dpkg::Options::=--force-confold" \
  --chroot-squashfs-compression-type zstd \
  --chroot-squashfs-compression-level "${SQUASHFS_LEVEL:-19}" \
  --debootstrap-options "--include=ca-certificates" \
  --iso-application "nexiloopOS" --iso-volume "nexiloopOS" --iso-publisher "nexiloopOS" \
  --bootappend-live "boot=live components quiet loglevel=3 splash plymouth.force-scale=1 username=nexi hostname=nexiloop nouveau.atomic=1"
start=$(date +%s)
# A warm tree can hold a box-store snapshot copy of the squashfs (filesystem.squashfs.box-store-snap-*):
# live-build packs everything in binary/live (and lists it in sha256sum.txt), +~650 MB. Drop it first.
find binary chroot -maxdepth 3 -name '*.box-store-snap-*' -print -delete 2>/dev/null || true
MKSQUASHFS_OPTIONS="-b 256K ${MKSQUASHFS_OPTIONS:-}" lb build
ISO="live-image-$ARCH.hybrid.iso"
[[ -f "$ISO" ]] || { echo "no ISO produced" >&2; exit 1; }
NAME="${ISO_NAME:-nexiloopos-debian-13-$ARCH-$(date +%Y%m%d)}"
if xorriso -indev "$ISO" -find / -name '*.box-store-snap-*' 2>/dev/null | grep -q .; then
  echo "ISO holds a box-store snapshot copy; remove binary/live/*.box-store-snap-* and rerun" >&2; exit 1
fi
mv "$ISO" "$NAME.iso"; [[ -f "live-image-$ARCH.packages" ]] && mv "live-image-$ARCH.packages" "$NAME.packages"
python3 - "$NAME.iso" "$SOURCE_SHA" "$ARCH" "$DEBS" "$NAME.manifest.json" <<'PY'
import glob, hashlib, json, os, sys
iso, sha, arch, debs_dir, out = sys.argv[1:6]
def h256(p):
    h = hashlib.sha256()
    with open(p, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()
debs = []
for p in sorted(glob.glob(os.path.join(debs_dir, "*.deb"))):
    debs.append({"file": os.path.basename(p), "bytes": os.path.getsize(p), "sha256": h256(p)})
manifest = {
    "source_sha": sha,
    "arch": arch,
    "iso_file": os.path.basename(iso),
    "iso_bytes": os.path.getsize(iso),
    "iso_sha256": h256(iso),
    "local_debs": debs,
}
with open(out, "w") as f:
    json.dump(manifest, f, indent=2)
PY
echo "built $NAME.iso $(du -h "$NAME.iso" | cut -f1) in $(( $(date +%s) - start )) s"
