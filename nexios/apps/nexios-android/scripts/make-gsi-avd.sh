#!/usr/bin/env bash
# Puts the x86_64 NexiOS GSI in the system partition of an Android 16 emulator disk and makes
# an AVD for it. The vendor partition and kernel stay as they are, as on a phone.
#
#   scripts/build-gsi.sh x86_64 && scripts/make-gsi-avd.sh
#   emulator -avd NexiGsi
#
# ADB=1 turns on debugging without a prompt in the emulator's copy, for automated tests.
# The GSI file itself keeps Android's secure defaults.
#
# Needs lpdump, lpunpack and lpmake (LP=folder that holds them) and the SDK package
# "system-images;android-36;default;x86_64". Only files on this computer are changed.
set -euo pipefail

ANDROID_HOME=${ANDROID_HOME:-$HOME/android-sdk}
CACHE=${CACHE:-$HOME/nexios-gsi}
LP=${LP:-$HOME/nexios-image/lp/bin}
STOCK=$ANDROID_HOME/system-images/android-36/default/x86_64
OUT=$ANDROID_HOME/system-images/nexios-gsi/default/x86_64
WORK=$CACHE/avd
GSI=${1:-$(find "$CACHE/out/x86_64" -name 'nexios-*-gsi-x86_64.img' 2>/dev/null | sort -V | tail -1)}

[ -f "$GSI" ] || { echo "Run scripts/build-gsi.sh x86_64 first" >&2; exit 1; }
[ -f "$STOCK/system.img" ] || { echo "Install system-images;android-36;default;x86_64 first" >&2; exit 1; }
for t in "$LP/lpdump" "$LP/lpunpack" "$LP/lpmake" sfdisk; do
    command -v "$t" >/dev/null || { echo "Missing tool: $t" >&2; exit 1; }
done

rm -rf "$WORK" "$OUT"
mkdir -p "$WORK/parts" "$OUT"

# The stock disk holds vbmeta at 1 MiB and super at 2 MiB.
dd if="$STOCK/system.img" of="$WORK/super.img" bs=1M skip=2 status=none
truncate -s "$("$LP/lpdump" "$WORK/super.img" | awk '/^  Size:/ {print $2; exit}')" "$WORK/super.img"
"$LP/lpunpack" "$WORK/super.img" "$WORK/parts"

if [ "${ADB:-0}" = 1 ]; then
    cp "$GSI" "$WORK/system.img"
    GSI=$WORK/system.img
    mkdir "$WORK/mnt"
    trap 'sudo umount "$WORK/mnt" 2>/dev/null || true' EXIT
    sudo mount -o loop,rw "$GSI" "$WORK/mnt"
    sudo sed -i 's/^ro.adb.secure=1$/ro.adb.secure=0/' "$WORK/mnt/system/build.prop"
    echo 'persist.sys.usb.config=adb' | sudo tee -a "$WORK/mnt/system/build.prop" >/dev/null
    sudo setfattr -n security.selinux -v u:object_r:system_file:s0 "$WORK/mnt/system/build.prop"
    sudo umount "$WORK/mnt"
    trap - EXIT
fi

# The GSI brings its own product and system_ext, so those partitions are left out.
SUPER_BYTES=$((4 * 1024 * 1024 * 1024))
ARGS=(--partition "system:readonly:$(stat -c %s "$GSI"):main" --image "system=$GSI")
for p in system_dlkm vendor; do
    ARGS+=(--partition "$p:readonly:$(stat -c %s "$WORK/parts/$p.img"):main" --image "$p=$WORK/parts/$p.img")
done
"$LP/lpmake" --metadata-size 65536 --metadata-slots 2 --super-name super --device "super:$SUPER_BYTES" \
    --group "main:$((SUPER_BYTES - 4 * 1024 * 1024))" "${ARGS[@]}" --output "$WORK/super.new.img"

find "$STOCK" -mindepth 1 -maxdepth 1 ! -name system.img ! -name package.xml -exec cp -r {} "$OUT/" \;
truncate -s $((SUPER_BYTES + 3 * 1024 * 1024)) "$OUT/system.img"
sfdisk -q "$OUT/system.img" <<EOF
label: gpt
start=2048, size=2048, name=vbmeta
start=4096, size=$((SUPER_BYTES / 512)), name=super
EOF
dd if="$STOCK/system.img" of="$OUT/system.img" bs=1M skip=1 seek=1 count=1 conv=notrunc status=none
dd if="$WORK/super.new.img" of="$OUT/system.img" bs=1M seek=2 conv=notrunc,sparse status=none
rm -rf "$WORK"

# Same state as a phone with an unlocked bootloader and verification turned off in vbmeta.
python3 - "$OUT" <<'PY'
import hashlib, re, sys
out = sys.argv[1]
start = 2048 * 512
with open(out + "/system.img", "r+b") as f:
    f.seek(start + 120)
    f.write((3).to_bytes(4, "big"))
    f.seek(start + 12)
    n = 256 + int.from_bytes(f.read(8), "big") + int.from_bytes(f.read(8), "big")
    f.seek(start)
    digest = hashlib.sha256(f.read(n)).hexdigest()
path = out + "/VerifiedBootParams.textproto"
text = open(path).read()
text = re.sub(r"vbmeta\.size=\d+", "vbmeta.size=%d" % n, text)
text = re.sub(r"digest=[0-9a-f]+", "digest=" + digest, text)
open(path, "w").write(text + 'param: "androidboot.verifiedbootstate=orange"\n')
PY

AVD=${ANDROID_AVD_HOME:-$HOME/.android/avd}
mkdir -p "$AVD/NexiGsi.avd"
cat > "$AVD/NexiGsi.ini" <<EOF
avd.ini.encoding=UTF-8
path=$AVD/NexiGsi.avd
target=android-36
EOF
cat > "$AVD/NexiGsi.avd/config.ini" <<EOF
AvdId=NexiGsi
PlayStore.enabled=false
abi.type=x86_64
avd.ini.displayname=NexiGsi
disk.dataPartition.size=8G
hw.cpu.arch=x86_64
hw.cpu.ncore=4
hw.gpu.enabled=yes
hw.gpu.mode=auto
hw.keyboard=yes
hw.lcd.density=420
hw.lcd.height=2400
hw.lcd.width=1080
hw.mainKeys=no
hw.ramSize=4096
image.sysdir.1=system-images/nexios-gsi/default/x86_64/
tag.id=default
EOF
echo "AVD ready: emulator -avd NexiGsi"
