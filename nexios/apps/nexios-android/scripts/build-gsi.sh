#!/usr/bin/env bash
# Builds a NexiOS generic system image (GSI) from Google's plain Android 16 GSI.
#
#   scripts/build-gsi.sh [arm64|x86_64]
#
# arm64 is for Treble phones with an unlocked bootloader; x86_64 is for emulator tests.
# This script never talks to a device. Google asks that GSIs are not redistributed,
# so build the image on your own computer and keep it there.
set -euo pipefail
cd "$(dirname "$0")/.."

ARCH=${1:-arm64}
BASE=https://dl.google.com/developers/android/baklava/images/gsi
case "$ARCH" in
    arm64)
        ZIP=aosp_arm64-exp-BP4A.251205.006-14401865-2171cf0e.zip
        SHA=2171cf0ea849f8eaa399f4bad2165fab80b0fd9e98d37723a705dca6c41e49ea ;;
    x86_64)
        ZIP=aosp_x86_64-exp-BP4A.251205.006-14401865-aa5d832e.zip
        SHA=aa5d832edfb7e4c05138b459b21a219039048f65bc103ac38e25e410fa561512 ;;
    *) echo "Expected arm64 or x86_64" >&2; exit 2 ;;
esac

ANDROID_HOME=${ANDROID_HOME:-$HOME/android-sdk}
CACHE=${CACHE:-$HOME/nexios-gsi}
WORK=$CACHE/$ARCH
OUT=${OUT:-$CACHE/out/$ARCH}
AVBTOOL=${AVBTOOL:-avbtool}
SHELL_APK=${SHELL_APK:-shell/build/outputs/apk/release/shell-release.apk}
BROWSER_APK=${BROWSER_APK:-browser/build/outputs/apk/release/browser-release.apk}
PKG=com.nexiloop.nexios

for tool in curl unzip e2fsck resize2fs debugfs setfattr openssl gzip python3 "$AVBTOOL"; do
    command -v "$tool" >/dev/null || { echo "Missing tool: $tool" >&2; exit 1; }
done
APKSIGNER=$(find "$ANDROID_HOME/build-tools" -name apksigner -type f | sort -V | tail -1)
[ -n "$APKSIGNER" ] || { echo "Install Android build-tools in $ANDROID_HOME" >&2; exit 1; }

if [ "${SKIP_GRADLE:-0}" != 1 ]; then
    [ -f keys/platform.p12 ] || scripts/fetch-platform-key.sh
    ./gradlew :shell:assembleRelease :browser:assembleRelease -q
fi
mkdir -p "$WORK" "$OUT"
exec 9>"$WORK/build.lock"
flock -n 9 || { echo "Another $ARCH build is running" >&2; exit 1; }

if ! echo "$SHA  $CACHE/$ZIP" | sha256sum -c --status 2>/dev/null; then
    curl -fL --retry 3 -o "$CACHE/$ZIP.part" "$BASE/$ZIP"
    echo "$SHA  $CACHE/$ZIP.part" | sha256sum -c --status || { echo "Checksum mismatch: $ZIP" >&2; exit 1; }
    mv "$CACHE/$ZIP.part" "$CACHE/$ZIP"
fi
unzip -oq "$CACHE/$ZIP" system.img -d "$WORK"
IMG=$WORK/system.img
PATCH=$(debugfs -R 'cat /system/build.prop' "$IMG" 2>/dev/null | sed -n 's/^ro.build.version.security_patch=//p')

# The shell only gets its system permissions if it carries the image's platform signature.
cert() { "$APKSIGNER" verify --print-certs --min-sdk-version 34 "$1" 2>/dev/null | sed -n 's/.*certificate SHA-256 digest: //p' | head -1; }
debugfs -R "dump /system/framework/framework-res.apk $WORK/framework-res.apk" "$IMG" 2>/dev/null
IMAGE_CERT=$(cert "$WORK/framework-res.apk")
if [ -z "$IMAGE_CERT" ] || [ "$IMAGE_CERT" != "$(cert "$SHELL_APK")" ]; then
    echo "The shell is not signed with this image's platform key" >&2
    exit 1
fi

check_fs() {
    local rc=0
    e2fsck -fy "$@" >"$WORK/fsck.log" 2>&1 || rc=$?
    if (( rc > 1 )); then cat "$WORK/fsck.log" >&2; return 1; fi
}
"$AVBTOOL" erase_footer --image "$IMG" 2>/dev/null || true
check_fs "$IMG"
truncate -s +256M "$IMG"
resize2fs "$IMG" >/dev/null 2>&1
# The stock image shares blocks between files and cannot be written until that is undone.
check_fs -E unshare_blocks "$IMG"

M=$WORK/mnt
mkdir -p "$M"
trap 'sudo umount "$M" 2>/dev/null || true' EXIT
sudo mount -o loop,rw "$IMG" "$M"

label() { sudo setfattr -h -n security.selinux -v "u:object_r:system_file:s0" "$1"; }
folder() { [ -d "$1" ] || { sudo install -d -o root -g root -m 755 "$1"; label "$1"; }; }
place() {
    folder "$(dirname "$2")"
    sudo install -o root -g root -m 644 "$1" "$2"
    label "$2"
}
E=$M/system/system_ext
P=$M/system/product
for f in Gallery2 DeskClock QuickSearchBox Music Browser2 PhotoTable; do sudo rm -rf "$P/app/$f"; done
sudo rm -rf "$E/priv-app/Launcher3QuickStep" "$E/etc/permissions/com.android.launcher3.xml" \
    "$E/priv-app/ThemePicker" "$E/etc/permissions/android.software.theme_picker.xml" \
    "$M/system/app/EasterEgg" "$M/system/app/BasicDreams" \
    "$M/system/priv-app/LiveWallpapersPicker" "$M/system/priv-app/DeviceDiagnostics"

folder "$E/priv-app/NexiShell"
place "$SHELL_APK" "$E/priv-app/NexiShell/NexiShell.apk"
place "$BROWSER_APK" "$E/app/NexiBrowser/NexiBrowser.apk"

{
    echo '<?xml version="1.0" encoding="utf-8"?>'
    echo "<permissions><privapp-permissions package=\"$PKG\">"
    grep -o 'uses-permission android:name="[^"]*"' shell/src/main/AndroidManifest.xml | sed 's/.*name="//;s/"//' | sort -u |
        sed 's/.*/    <permission name="&"\/>/'
    echo '</privapp-permissions></permissions>'
} > "$WORK/privapp.xml"
{
    echo '<?xml version="1.0" encoding="utf-8"?>'
    echo "<exceptions><exception package=\"$PKG\">"
    for x in READ_MEDIA_IMAGES READ_MEDIA_VIDEO READ_MEDIA_AUDIO POST_NOTIFICATIONS CAMERA RECORD_AUDIO READ_CONTACTS READ_CALL_LOG CALL_PHONE READ_SMS SEND_SMS RECEIVE_SMS \
             ANSWER_PHONE_CALLS READ_PHONE_STATE ACCESS_FINE_LOCATION ACCESS_COARSE_LOCATION BLUETOOTH_CONNECT BLUETOOTH_SCAN; do
        echo "    <permission name=\"android.permission.$x\" fixed=\"false\"/>"
    done
    echo '</exception></exceptions>'
} > "$WORK/default.xml"
place "$WORK/privapp.xml" "$E/etc/permissions/privapp-permissions-$PKG.xml"
place "$WORK/default.xml" "$E/etc/default-permissions/$PKG.xml"

VERSION=$(grep -o 'versionName = "[^"]*"' shell/build.gradle.kts | cut -d'"' -f2)
printf '\n# NexiOS\nro.nexios.version=%s\n' "$VERSION" | sudo tee -a "$P/etc/build.prop" >/dev/null

sudo umount "$M"
trap - EXIT
check_fs "$IMG"
resize2fs -M "$IMG" >/dev/null 2>&1
check_fs "$IMG"

# A fresh dm-verity tree under a key made on this computer. No phone trusts this key,
# so the image boots only where the bootloader is unlocked.
[ -f "$CACHE/avb.pem" ] || (umask 077; openssl genrsa -out "$CACHE/avb.pem" 4096 2>/dev/null)
FS_BYTES=$(stat -c %s "$IMG")
PART_BYTES=$(( (FS_BYTES * 102 / 100 + 1048575) / 1048576 * 1048576 ))
"$AVBTOOL" add_hashtree_footer --image "$IMG" --partition_name system --partition_size "$PART_BYTES" \
    --hash_algorithm sha256 --do_not_generate_fec --algorithm SHA256_RSA4096 --key "$CACHE/avb.pem" \
    --prop "com.android.build.system.os_version:16" \
    --prop "com.android.build.system.security_patch:$PATCH"

NAME=nexios-$VERSION-gsi-$ARCH
mv "$IMG" "$OUT/$NAME.img"
gzip -1 -c "$OUT/$NAME.img" > "$OUT/$NAME.img.gz"
RAW_BYTES=$(stat -c %s "$OUT/$NAME.img")
python3 - "$OUT/$NAME.json" <<PY
import json, sys
json.dump({
    "name": "$NAME", "arch": "$ARCH", "android": 16, "sdk": 36,
    "security_patch": "$PATCH", "raw_bytes": $RAW_BYTES,
    "base": "$ZIP", "base_sha256": "$SHA",
    "shell_sha256": "$(sha256sum "$SHELL_APK" | cut -d' ' -f1)",
}, open(sys.argv[1], "w"), indent=2)
PY
(cd "$OUT" && sha256sum "$NAME.img" "$NAME.img.gz" "$NAME.json" > SHA256SUMS && cat SHA256SUMS)
echo "Image: $OUT/$NAME.img"
