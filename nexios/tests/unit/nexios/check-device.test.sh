#!/usr/bin/env bash
# Tests scripts/check-device.sh with fake adb and fastboot. No phone is needed.
set -uo pipefail
cd "$(dirname "$0")/../../.." || exit 2
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
export ADB=$T/adb FASTBOOT=$T/fastboot FAKE=$T

cat > "$T/adb" <<'SH'
#!/usr/bin/env bash
echo "$*" >> "$FAKE/calls"
case "$*" in
    devices) echo "List of devices attached"; cat "$FAKE/devices" ;;
    *"shell getprop") cat "$FAKE/props" ;;
    *"shell uname -r") cat "$FAKE/kernel" ;;
    *"shell df -k /data") printf 'Filesystem 1K-blocks Used Available Use%% Mounted on\n/dev/block/dm-9 99999999 1 %s 1%% /data\n' "$(cat "$FAKE/free")" ;;
    *"shell pm list packages com.android.dynsystem") cat "$FAKE/dsu" ;;
    *) echo "unexpected adb call: $*" >&2; exit 99 ;;
esac
SH
cat > "$T/fastboot" <<'SH'
#!/usr/bin/env bash
echo "fastboot $*" >> "$FAKE/calls"
[ "$*" = devices ] && cat "$FAKE/fastboot-devices"
SH
chmod +x "$T/adb" "$T/fastboot"

good() {
    printf 'PHONE1\tdevice\n' > "$T/devices"
    : > "$T/fastboot-devices"
    echo 5.10.198-android13-4 > "$T/kernel"
    echo 50000000 > "$T/free"
    echo package:com.android.dynsystem > "$T/dsu"
    cat > "$T/props" <<'P'
[ro.build.version.sdk]: [35]
[ro.build.version.release]: [15]
[ro.product.manufacturer]: [Example]
[ro.product.model]: [Phone [5G]]
[ro.product.device]: [example]
[ro.product.cpu.abilist]: [arm64-v8a,armeabi-v7a]
[ro.treble.enabled]: [true]
[ro.vendor.api_level]: [33]
[ro.boot.flash.locked]: [0]
[ro.boot.verifiedbootstate]: [orange]
[ro.boot.dynamic_partitions]: [true]
P
}
swap() { sed -i "s/^\[$1\]: .*/[$1]: [$2]/" "$T/props"; }
drop() { sed -i "/^\[$1\]/d" "$T/props"; }

PASSED=0 FAILED=0
expect() {
    local name=$1 want=$2 text=$3 out rc=0
    shift 3
    out=$(scripts/check-device.sh "$@" 2>&1) || rc=$?
    if [ "$rc" = "$want" ] && [[ "$out" == *"$text"* ]]; then PASSED=$((PASSED + 1)); echo "ok   $name"
    else FAILED=$((FAILED + 1)); echo "FAIL $name (exit $rc, wanted $want: $text)"; echo "$out"; fi
}

good; expect "good phone" 0 "CANDIDATE"
good; expect "brackets in a model name" 0 "Phone [5G]"
good; swap ro.product.cpu.abilist x86_64; expect "not ARM64" 1 "NOT SUPPORTED"
good; swap ro.treble.enabled false; expect "no Treble" 1 "NO       Treble"
good; swap ro.vendor.api_level 30; expect "old vendor" 1 "NO       Vendor version"
good; echo 4.19.191-gabc > "$T/kernel"; expect "old kernel" 1 "NO       Kernel"
good; echo 5.4.254 > "$T/kernel"; expect "kernel 5.4" 1 "NO       Kernel"
good; echo 6.1.75 > "$T/kernel"; expect "kernel 6.1" 0 "OK       Kernel"
good; swap ro.boot.flash.locked 1; swap ro.boot.verifiedbootstate green; expect "locked" 1 "NO       Bootloader"
good; drop ro.boot.flash.locked; expect "orange state only" 0 "OK       Bootloader"
good; drop ro.boot.flash.locked; drop ro.boot.verifiedbootstate; expect "unknown lock state" 3 "UNKNOWN  Bootloader"
good; drop ro.boot.dynamic_partitions; expect "no dynamic partitions" 3 "UNKNOWN  Dynamic partitions"
good; echo 4000000 > "$T/free"; expect "little storage" 3 "UNKNOWN  Free storage"
good; : > "$T/dsu"; expect "no DSU installer" 3 "UNKNOWN  DSU installer"
good; expect "saved properties leave gaps" 3 "UNKNOWN  Kernel" --props "$T/props"
good; : > "$T/devices"; expect "no phone" 2 "No Android phone found"
good; : > "$T/devices"; echo "PHONE1 fastboot" > "$T/fastboot-devices"; expect "fastboot mode" 2 "fastboot mode"
good; printf 'PHONE1\tunauthorized\n' > "$T/devices"; expect "unauthorized" 2 "USB debugging prompt"
good; printf 'A\tdevice\nB\tdevice\n' > "$T/devices"; expect "two phones" 2 "More than one device"
good; printf 'A\tdevice\nB\tdevice\n' > "$T/devices"; expect "two phones with -s" 0 "CANDIDATE" -s B
good; expect "bad option" 2 "scripts/check-device.sh" --flash

# Only read commands may ever reach the phone.
if grep -vE '^(devices|fastboot devices|-s [^ ]+ shell (getprop|uname -r|df -k /data|pm list packages com\.android\.dynsystem))$' "$T/calls"; then
    FAILED=$((FAILED + 1)); echo "FAIL a command outside the read-only list was sent"
else PASSED=$((PASSED + 1)); echo "ok   only read commands were sent"; fi

echo "$PASSED passed, $FAILED failed"
[ "$FAILED" = 0 ]
