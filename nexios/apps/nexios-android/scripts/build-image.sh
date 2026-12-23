#!/bin/bash
# Builds the NexiOS emulator system image from the stock AOSP 16 image:
# bakes the shell in as a privileged system app, removes the stock apps it replaces, and repacks.
#
#   scripts/build-image.sh [x86_64|arm64-v8a]   (sudo, e2fsprogs, attr, and LP tools)
#
# Both targets are virtual devices. Neither includes a physical phone's boot or vendor image.
set -euo pipefail
cd "$(dirname "$0")/.."

ANDROID_HOME=${ANDROID_HOME:-$HOME/android-sdk}
ABI=${1:-x86_64}
case "$ABI" in
    x86_64) ISA=x86_64; NAME=NexiOS ;;
    arm64-v8a) ISA=arm64; NAME=NexiOSArm ;;
    *) echo "Expected x86_64 or arm64-v8a" >&2; exit 2 ;;
esac
STOCK=$ANDROID_HOME/system-images/android-36/default/$ABI
OUT=$ANDROID_HOME/system-images/nexios/default/$ABI
WORK=${WORK:-$HOME/nexios-image}
LP=${LP:-$WORK/lp/bin}
if [ "$ISA" != x86_64 ]; then WORK=$WORK/$ISA; fi
APK=shell/build/outputs/apk/release/shell-release.apk
BROWSER=browser/build/outputs/apk/release/browser-release.apk
PKG=com.nexiloop.nexios

# Stock apps NexiOS replaces or has no use for.
REMOVE_PRODUCT="app/Gallery2 app/DeskClock app/QuickSearchBox app/Music app/Browser2 app/PhotoTable"
REMOVE_SYSTEM_EXT="priv-app/Launcher3QuickStep etc/permissions/com.android.launcher3.xml priv-app/ThemePicker etc/permissions/android.software.theme_picker.xml"
REMOVE_SYSTEM="system/app/EasterEgg system/app/BasicDreams system/priv-app/LiveWallpapersPicker system/priv-app/DeviceDiagnostics"

test -f "$STOCK/system.img" || { echo "Install system-images;android-36;default;$ABI first" >&2; exit 1; }
./gradlew :shell:assembleRelease :browser:assembleRelease -q
mkdir -p "$WORK/parts" "$WORK/work" "$WORK/mnt"
exec 9>"$WORK/build.lock"
flock -n 9 || { echo "Image build in progress" >&2; exit 1; }

# The stock system.img is a GPT disk: vbmeta (sectors 2048-4095) and super (from 4096).
dd if="$STOCK/system.img" of="$WORK/super.img" bs=1M skip=2 status=none
SUPER_BYTES=$("$LP/lpdump" "$WORK/super.img" | awk '/^  Size:/ {print $2; exit}')
truncate -s "$SUPER_BYTES" "$WORK/super.img"
rm -f "$WORK"/parts/*.img
"$LP/lpunpack" "$WORK/super.img" "$WORK/parts"

label() { sudo setfattr -h -n security.selinux -v "u:object_r:$1:s0" "$2"; }
place() { # place <src> <dst> : a root-owned, world-readable system file
    sudo install -D -o root -g root -m 644 "$1" "$2"
    label system_file "$2"
    local d; d=$(dirname "$2")
    sudo chmod 755 "$d"; label system_file "$d"
}

check_fs() {
    local rc=0
    e2fsck -fy "$@" >"$WORK/fsck.log" 2>&1 || rc=$?
    if (( rc > 1 )); then cat "$WORK/fsck.log" >&2; return 1; fi
}
open_part() {
    local p=$1 img=$WORK/work/$1.img
    cp "$WORK/parts/$p.img" "$img"
    truncate -s +64M "$img"
    check_fs "$img"
    resize2fs "$img" >/dev/null 2>&1
    # Stock partitions share identical blocks between files and cannot be written until that is undone.
    check_fs -E unshare_blocks "$img"
    mkdir -p "$WORK/mnt/$p"
    sudo mount -o loop,rw "$img" "$WORK/mnt/$p"
}
close_part() {
    local p=$1 img=$WORK/work/$1.img
    sudo umount "$WORK/mnt/$p"
    check_fs "$img"
    resize2fs -M "$img" >/dev/null 2>&1
    check_fs "$img"
}

trap 'for p in system system_ext product; do sudo umount "$WORK/mnt/$p" 2>/dev/null || true; done' EXIT
for p in system system_ext product; do open_part $p; done

for f in $REMOVE_PRODUCT; do sudo rm -rf "$WORK/mnt/product/$f"; done
for f in $REMOVE_SYSTEM_EXT; do sudo rm -rf "$WORK/mnt/system_ext/$f"; done
for f in $REMOVE_SYSTEM; do sudo rm -rf "$WORK/mnt/system/$f"; done

E=$WORK/mnt/system_ext
place "$APK" "$E/priv-app/NexiShell/NexiShell.apk"
place "$BROWSER" "$E/app/NexiBrowser/NexiBrowser.apk"

# Ahead-of-time compiled code for the shell, made by scripts/precompile.sh on a booted image.
if [ -f "$WORK/odex/NexiShell.odex" ] && [ "$(cat "$WORK/odex/apk.sha256")" = "$(sha256sum "$APK" | cut -d' ' -f1)" ]; then
    for f in "$WORK"/odex/NexiShell.{odex,vdex,art}; do
        [ -f "$f" ] && place "$f" "$E/priv-app/NexiShell/oat/$ISA/$(basename "$f")"
    done
    label system_file "$E/priv-app/NexiShell/oat"; sudo chmod 755 "$E/priv-app/NexiShell/oat"
fi

# Allowlist of the privileged permissions the shell holds, and its runtime permissions granted from first boot.
PERMS=$(grep -o 'uses-permission android:name="[^"]*"' shell/src/main/AndroidManifest.xml | sed 's/.*name="//;s/"//' | sort -u)
T=$(mktemp -d)
{
    echo '<?xml version="1.0" encoding="utf-8"?>'
    echo '<permissions>'
    echo "    <privapp-permissions package=\"$PKG\">"
    for x in $PERMS; do echo "        <permission name=\"$x\"/>"; done
    echo '    </privapp-permissions>'
    echo '</permissions>'
} > "$T/privapp.xml"
{
    echo '<?xml version="1.0" encoding="utf-8"?>'
    echo '<exceptions>'
    echo "    <exception package=\"$PKG\">"
    for x in READ_MEDIA_IMAGES READ_MEDIA_VIDEO READ_MEDIA_AUDIO POST_NOTIFICATIONS CAMERA RECORD_AUDIO READ_CONTACTS READ_CALL_LOG CALL_PHONE READ_SMS SEND_SMS RECEIVE_SMS \
             ANSWER_PHONE_CALLS READ_PHONE_STATE ACCESS_FINE_LOCATION ACCESS_COARSE_LOCATION BLUETOOTH_CONNECT BLUETOOTH_SCAN; do
        echo "        <permission name=\"android.permission.$x\" fixed=\"false\"/>"
    done
    echo '    </exception>'
    echo '</exceptions>'
} > "$T/default.xml"
place "$T/privapp.xml" "$E/etc/permissions/privapp-permissions-$PKG.xml"
place "$T/default.xml" "$E/etc/default-permissions/$PKG.xml"
rm "$T/privapp.xml" "$T/default.xml"
rmdir "$T"

VERSION=$(grep -o 'versionName = "[^"]*"' shell/build.gradle.kts | cut -d'"' -f2)
printf '\n# NexiOS\nro.nexios.version=%s\n' "$VERSION" | sudo tee -a "$WORK/mnt/product/etc/build.prop" >/dev/null

for p in system system_ext product; do close_part $p; done
trap - EXIT

size() { stat -c %s "$1"; }
GROUP=emulator_dynamic_partitions
ARGS=()
for p in system system_dlkm system_ext product vendor; do
    img=$WORK/work/$p.img; [ -f "$img" ] || img=$WORK/parts/$p.img
    ARGS+=(--partition "$p:readonly:$(size "$img"):$GROUP" --image "$p=$img")
done
"$LP/lpmake" --metadata-size 65536 --metadata-slots 2 --super-name super --device "super:$SUPER_BYTES" \
    --group "$GROUP:$(( SUPER_BYTES - 4*1024*1024 ))" "${ARGS[@]}" --output "$WORK/super.new.img"

mkdir -p "$OUT"
for f in "$STOCK"/*; do
    [ "$(basename "$f")" = system.img ] || cp -r "$f" "$OUT/"
done
cp "$STOCK/system.img" "$OUT/system.img.tmp"
dd if="$WORK/super.new.img" of="$OUT/system.img.tmp" bs=1M seek=2 conv=notrunc status=none
mv "$OUT/system.img.tmp" "$OUT/system.img"

# The partitions no longer match the stock hash trees: mark vbmeta as verification-disabled and update its digest.
python3 - "$OUT" <<'PY'
import hashlib, re, sys
out = sys.argv[1]
with open(out + "/system.img", "r+b") as f:
    f.seek(2048 * 512 + 120)
    f.write((3).to_bytes(4, "big"))
    tp = open(out + "/VerifiedBootParams.textproto").read()
    # With verification off only the top-level vbmeta is read: header, authentication block, auxiliary block.
    f.seek(2048 * 512 + 12)
    n = 256 + int.from_bytes(f.read(8), "big") + int.from_bytes(f.read(8), "big")
    f.seek(2048 * 512)
    digest = hashlib.sha256(f.read(n)).hexdigest()
    tp = re.sub(r"vbmeta\.size=\d+", "vbmeta.size=%d" % n, tp)
tp = re.sub(r"digest=[0-9a-f]+", "digest=" + digest, tp)
# The edited vbmeta no longer carries a valid signature, which init only accepts on an unlocked device.
tp += 'param: "androidboot.verifiedbootstate=orange"\n'
open(out + "/VerifiedBootParams.textproto", "w").write(tp)
PY
sed -i 's/^Pkg.Desc=.*/Pkg.Desc=NexiOS System Image/' "$OUT/source.properties" 2>/dev/null || true

# An AVD that boots the image.
AVD=$HOME/.android/avd
if [ -d "$AVD/NexiPhone.avd" ] && [ ! -d "$AVD/$NAME.avd" ]; then
    mkdir -p "$AVD/$NAME.avd"
    sed "s#system-images/android-36/default/x86_64/#system-images/nexios/default/$ABI/#;s/NexiPhone/$NAME/g;s/^abi.type *= *.*/abi.type = $ABI/;s/^hw.cpu.arch *= *.*/hw.cpu.arch = $ISA/" "$AVD/NexiPhone.avd/config.ini" > "$AVD/$NAME.avd/config.ini"
    sed "s/NexiPhone/$NAME/g" "$AVD/NexiPhone.ini" > "$AVD/$NAME.ini"
fi

echo "Partitions (bytes):"
for p in system system_dlkm system_ext product vendor; do
    img=$WORK/work/$p.img; [ -f "$img" ] || img=$WORK/parts/$p.img
    printf '  %-12s %s\n' "$p" "$(size "$img")"
done
echo "Image: $OUT"
