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

# Our own builds of the packages (os/nexiloop/iso/packages, filled by CI from
# the package workflow) go into the image ahead of Cutefish's published ones:
# live-build serves them from a local repository, and a local repository has
# an empty origin, which the pin below prefers over any version number.
if compgen -G "$here/packages/*.deb" >/dev/null; then
    mkdir -p "$work/config/packages.chroot"
    cp "$here"/packages/*.deb "$work/config/packages.chroot/"
    # live-build installs every package here: leave out debug and build-only ones.
    rm -f "$work"/config/packages.chroot/*-dbgsym_*.deb "$work"/config/packages.chroot/*-dev_*.deb
    # Packages left to Cutefish's published build (for A/B tests), one per line.
    if [[ -f "$here/skip.list" ]]; then
        while read -r pkg; do
            [[ -z "$pkg" || "$pkg" == \#* ]] && continue
            if [[ "$pkg" == ALL ]]; then rm -f "$work"/config/packages.chroot/*.deb; continue; fi
            # ALL-BUT name: only that one of ours stays.
            if [[ "$pkg" == ALL-BUT\ * ]]; then
                for f in "$work"/config/packages.chroot/*.deb; do
                    deb="$(basename "$f")"; deb="${deb%%_*}"
                    [[ " ${pkg#ALL-BUT } " == *" $deb "* ]] || rm -f "$f"
                done
                continue
            fi
            rm -f "$work/config/packages.chroot/${pkg}_"*.deb
            echo "Using Cutefish's published $pkg"
        done < "$here/skip.list"
    fi
    cat > "$work/config/archives/nexiloop-local.pref.chroot" <<'PREF'
Package: *
Pin: origin ""
Pin-Priority: 1001
PREF
    echo "Using $(ls "$work"/config/packages.chroot/*.deb | wc -l) nexiloop-built packages"
    # Our own packages exist only in our builds: list those that were built.
    while read -r pkg; do
        [[ -z "$pkg" || "$pkg" == \#* ]] && continue
        compgen -G "$work/config/packages.chroot/${pkg}_*.deb" >/dev/null && echo "$pkg"
    done < "$here/ours/built.list" > "$work/config/package-lists/nexiloop-built.list.chroot"
fi

# Additions from Debian itself.
cp "$here/ours/"*.list.chroot "$work/config/package-lists/"

# Test builds (CI pushes) compress fast; releases (NEXILOOP_RELEASE=1) small.
if [[ "${NEXILOOP_RELEASE:-0}" != 1 ]]; then
    sed -i 's|^lb config \\|lb config --chroot-squashfs-compression-type lz4 \\|' "$work/build.sh"
fi

# Our live user and host name.
sed -i 's/username=cutefish hostname=cutefish/username=nexiloop hostname=nexiloop/' "$work/build.sh"

cd "$work"
./build.sh "$name"
ls -l "$name.iso"
