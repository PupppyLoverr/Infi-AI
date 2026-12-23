#!/usr/bin/env bash
# nexiloopOS live ISO: Cutefish's live-build profile (os/cutefish/packaging/iso) kept whole, with the
# nexiloop layer on top: our .debs as local packages, the Reef APT suite, the nexiloop package list,
# the nexiloop Plymouth theme and live user "nexi". Host needs live-build, apt-utils, zstd.
#   sudo os/nexiloop/iso/build.sh [WORKDIR] [DEBDIR] [NAME]
# amd64 and arm64 (arm64 boots UEFI only). Dev builds compress the squashfs with lz4 (fast to
# build and boot in CI); NEXILOOP_RELEASE=1 uses zstd for the released image.
set -Eeuo pipefail
[[ $EUID -eq 0 ]] || { echo "run as root" >&2; exit 1; }
HERE="$(cd "$(dirname "$0")" && pwd)"; REPO="$(cd "$HERE/../../.." && pwd)"
WORK="${1:-/workspace/infi-ai-iso/work}"; DEBS="${2:-/workspace/infi-ai-debs}"
ARCH="${ARCH:-$(dpkg --print-architecture)}"
NAME="${3:-nexiloopos-debian-13-$ARCH-$(date +%Y%m%d)}"
if [[ "$ARCH" == amd64 ]]; then IMAGE=iso-hybrid; BOOTOPTS=(); else IMAGE=iso; BOOTOPTS=(--bootloaders grub-efi); fi
COMP=lz4; [[ "${NEXILOOP_RELEASE:-0}" == 1 ]] && COMP=zstd
mkdir -p "$WORK"; cd "$WORK"
if [[ -n "${PURGE:-}" ]]; then lb clean --purge; else lb clean; fi >/dev/null 2>&1 || true
rm -rf config auto
cp -a "$REPO/os/cutefish/packaging/iso/config" config
# Reef (Cutefish's Mac compatibility layer) suite
cp "$REPO/ci/apt/cutefish-reef.asc" config/archives/reef.key.chroot
echo "deb https://download.cutefish.org/reef trixie-nightly main" > config/archives/reef.list.chroot
cp config/archives/cutefish.key config/archives/cutefish.key.chroot 2>/dev/null || true
cp config/archives/cutefish.list config/archives/cutefish.list.chroot 2>/dev/null || true
# Our packages, served by live-build from a local repository. A local repository has an empty
# origin, and the pin below prefers it over any version number, so our builds always win over
# Cutefish's published packages of the same name (the toolkit repack, for one).
mkdir -p config/packages.chroot
if compgen -G "$DEBS/*.deb" >/dev/null; then
  cp "$DEBS"/*.deb config/packages.chroot/
  rm -f config/packages.chroot/*-dbgsym_*.deb
  # A/B: packages left to Cutefish's published build (skip.list).
  while read -r pkg; do
    [[ -z "$pkg" || "$pkg" == \#* ]] && continue
    if [[ "$pkg" == ALL ]]; then rm -f config/packages.chroot/*.deb; continue; fi
    if [[ "$pkg" == ALL-BUT\ * ]]; then
      for f in config/packages.chroot/*.deb; do d="$(basename "$f")"; d="${d%%_*}"
        [[ " ${pkg#ALL-BUT } " == *" $d "* ]] || rm -f "$f"; done
      continue
    fi
    rm -f config/packages.chroot/"${pkg}"_*.deb; echo "A/B: using Cutefish's published $pkg"
  done < "$HERE/skip.list"
  # Keep only debs for this architecture (or all).
  for f in config/packages.chroot/*.deb; do
    [[ -e "$f" ]] || continue
    a=$(dpkg-deb -f "$f" Architecture); [[ "$a" == all || "$a" == "$ARCH" ]] || rm -f "$f"
  done
fi
# Optional components (ours/optional.list): not installed, but carried in the image so the Setup
# Assistant and Launchpad can install them (nexiloop-setup-helper --install ID) with what they need.
mkdir -p config/includes.chroot/usr/share/nexiloop/optional
while read -r pkg; do
  [[ -z "$pkg" || "$pkg" == \#* ]] && continue
  for f in config/packages.chroot/"${pkg}"_*.deb; do
    [[ -e "$f" ]] && mv "$f" config/includes.chroot/usr/share/nexiloop/optional/ && echo "optional: $pkg"
  done
done < "$HERE/ours/optional.list"
printf 'Package: *\nPin: origin ""\nPin-Priority: 1001\n' > config/archives/nexiloop-local.pref.chroot
# Our package names, each listed only when its .deb was built.
while read -r pkg; do
  [[ -z "$pkg" || "$pkg" == \#* ]] && continue
  compgen -G "config/packages.chroot/${pkg}_*.deb" >/dev/null && echo "$pkg"
done < "$HERE/ours/built.list" > config/package-lists/nexiloop-built.list.chroot
ls config/packages.chroot/ > ours-used.txt 2>/dev/null || true
echo "our packages in the image: $(wc -l < config/package-lists/nexiloop-built.list.chroot)"
cp "$HERE"/package-lists/*.list.chroot config/package-lists/
# Size: Wine (about 740 MB installed) is fetched by nexiloop-winapps on first use, and the
# firmware-linux-nonfree metapackage is replaced by the desktop firmware it pulls, without the
# server-only SmartNIC/switch blobs (firmware-netronome 144 MB, firmware-marvell-prestera 60 MB);
# --firmware-chroot false stops live-build adding every non-free-firmware package back.
sed -i 's/^firmware-linux-nonfree$/firmware-misc-nonfree\nfirmware-amd-graphics/' config/package-lists/firmware.list.chroot
# Ask (tabs, history, agent panel) is the browser; Chromium (~330 MB installed) is installed on
# demand from the Setup Assistant's browser page instead of shipping on the image.
# The APT package lists (~150 MB installed, stale soon after the build) are left out too
# (--apt-indices false); what installs packages on demand fetches them first when missing.
sed -i '/^chromium$/d; /^chromium-sandbox$/d' config/package-lists/*.list.chroot
# Vulkan drivers (~80 MB installed) are not listed: the compositor, toolkit and Ask draw with GL; nexiloop
# Notes (shipped since the 7 Dec 2026 user test, which found only an install stub) brings them as its
# dependency. Before that: nothing on the desktop used Vulkan (the compositor, toolkit and
# Ask draw with GL); Windows Apps installs them with Wine, for DXVK and vkd3d.
sed -i '/^mesa-vulkan-drivers$/d' config/package-lists/*.list.chroot
# 2 GB installed-size budget: these are optional components the Setup Assistant offers (and
# nexiloop-setup-helper installs after setup), not part of the image. Wi-Fi/GPU firmware beyond Intel,
# AMD and Realtek (firmware-extra: atheros 95 MB, nvidia 63, mediatek 45, brcm80211 18, misc 13),
# Noto CJK (cjk-fonts, 89 MB; Droid Sans Fallback, 4 MB, keeps CJK text readable meanwhile), git
# (dev-tools, 48 MB). Reef with libclang-cpp19 (136 MB) is installed by nexiloop-macapps on the first
# Mac app, or by mac-apps. The arm64 GRUB packages have no use on this amd64 image.
sed -i '/^firmware-misc-nonfree$/d; /^firmware-atheros$/d; /^firmware-brcm80211$/d; /^firmware-mediatek$/d; /^firmware-nvidia-graphics$/d' config/package-lists/firmware.list.chroot
sed -i 's/^fonts-noto-cjk$/fonts-droid-fallback/; /^git$/d; /^grub-efi-arm64-bin$/d; /^grub-efi-arm64-signed$/d' config/package-lists/*.list.chroot
# (the arm64 GRUB lines sit inside '#if ARCHITECTURES arm64' blocks, which live-build drops on amd64)
# The input-method frontends without GTK 4 or Qt 5 (no GTK 4 or Qt 5 app on the desktop; libgtk-4 is
# ~30 MB, the Qt 5 stack the qt5 frontend pulls ~35 MB).
sed -i 's/^fcitx5-frontend-all$/fcitx5-frontend-gtk3\nfcitx5-frontend-qt6/' config/package-lists/*.list.chroot
cp -a "$HERE"/includes.chroot/. config/includes.chroot/ 2>/dev/null || true
cp "$HERE"/hooks/*.hook.chroot config/hooks/normal/ 2>/dev/null || true
cp "$HERE"/hooks/*.hook.binary config/hooks/normal/ 2>/dev/null || true
# Installer fast mode image (live/rootfs.img.zst): off by default, it roughly doubles the ISO.
[[ "${NEXILOOP_FAST_IMAGE:-0}" == 1 ]] && cp "$HERE"/hooks-optional/9000-nexiloop-fast-image.hook.binary config/hooks/normal/
# security on: the package build container (debian:trixie + security) links the newer libavcodec61 (7.1.6, trixie-security); the ISO must see the same archive
lb config \
  --mode debian --distribution trixie --architecture "$ARCH" \
  --binary-image "$IMAGE" "${BOOTOPTS[@]}" \
  --archive-areas "main contrib non-free-firmware" \
  --firmware-chroot false \
  --apt-recommends false \
  --security true \
  --apt-indices false \
  --apt-source-archives false \
  --apt-options "--yes -o Dpkg::Options::=--force-confdef -o Dpkg::Options::=--force-confold" \
  --chroot-squashfs-compression-type "$COMP" \
  --debootstrap-options "--include=ca-certificates" \
  --iso-application "nexiloopOS" --iso-volume "nexiloopOS" --iso-publisher "nexiloopOS" \
  --bootappend-live "boot=live components quiet loglevel=3 splash plymouth.force-scale=1 username=nexi user-fullname=nexiloop hostname=nexiloop nouveau.atomic=1"
start=$(date +%s)
# A warm tree can hold a box-store snapshot copy of the squashfs (filesystem.squashfs.box-store-snap-*):
# live-build packs everything in binary/live (and lists it in sha256sum.txt), +~650 MB. Drop it first.
find binary chroot -maxdepth 3 -name '*.box-store-snap-*' -print -delete 2>/dev/null || true
lb build
ISO="live-image-$ARCH.hybrid.iso"; [[ "$ARCH" == amd64 ]] || ISO="live-image-$ARCH.iso"
[[ -f "$ISO" ]] || { echo "no ISO produced" >&2; exit 1; }
if xorriso -indev "$ISO" -find / -name '*.box-store-snap-*' 2>/dev/null | grep -q .; then
  echo "ISO holds a box-store snapshot copy; remove binary/live/*.box-store-snap-* and rerun" >&2; exit 1
fi
mv "$ISO" "$NAME.iso"; [[ -f "live-image-$ARCH.packages" ]] && mv "live-image-$ARCH.packages" "$NAME.packages"
echo "built $NAME.iso $(du -h "$NAME.iso" | cut -f1) in $(( $(date +%s) - start )) s"
