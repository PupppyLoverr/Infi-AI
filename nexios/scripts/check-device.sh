#!/usr/bin/env bash
# Read-only check: could this Android phone try the NexiOS ARM64 generic image (GSI)?
#
#   scripts/check-device.sh [-s SERIAL]
#   scripts/check-device.sh --props FILE    (check saved `adb shell getprop` output)
#
# On the phone it only runs getprop, df, uname and pm list. It never reboots, unlocks,
# erases, flashes or installs. A phone in fastboot mode is reported but not queried.
#
# Exit: 0 candidate, 1 not supported, 2 usage or connection problem, 3 something unknown.
set -euo pipefail

ADB=${ADB:-adb}
FASTBOOT=${FASTBOOT:-fastboot}
SERIAL=''
PROPS_FILE=''

usage() { sed -n '2,10s/^# \{0,1\}//p' "$0"; }
while [ $# -gt 0 ]; do
    case "$1" in
        -s) SERIAL=${2:?-s needs a serial}; shift 2 ;;
        --props) PROPS_FILE=${2:?--props needs a file}; shift 2 ;;
        -h|--help) usage; exit 0 ;;
        *) usage >&2; exit 2 ;;
    esac
done

FREE_KB='' KERNEL='' DSU_PACKAGE=''
if [ -n "$PROPS_FILE" ]; then
    [ -r "$PROPS_FILE" ] || { echo "Cannot read $PROPS_FILE" >&2; exit 2; }
    PROPS=$(tr -d '\r' < "$PROPS_FILE")
else
    command -v "$ADB" >/dev/null || { echo "adb not found. Install Android platform-tools." >&2; exit 2; }
    LIST=$("$ADB" devices | tr -d '\r' | awk 'NR > 1 && NF >= 2 {print $1, $2}')
    if [ -z "$SERIAL" ]; then
        COUNT=$(printf '%s' "$LIST" | grep -c . || true)
        if [ "$COUNT" -gt 1 ]; then
            echo "More than one device is connected. Choose one with -s:" >&2
            printf '%s\n' "$LIST" >&2
            exit 2
        fi
        SERIAL=${LIST%% *}
    fi
    STATE=$(printf '%s\n' "$LIST" | awk -v s="$SERIAL" '$1 == s {print $2}')
    case "$STATE" in
        device) ;;
        unauthorized) echo "Unlock the phone and accept the USB debugging prompt, then run this again." >&2; exit 2 ;;
        "")
            if command -v "$FASTBOOT" >/dev/null && [ -n "$("$FASTBOOT" devices 2>/dev/null)" ]; then
                echo "A phone is in fastboot mode. Start Android normally, then run this again." >&2
            else
                echo "No Android phone found. Turn on USB debugging and connect it by USB." >&2
            fi
            exit 2 ;;
        *) echo "The phone is in '$STATE' state. Start Android normally, then run this again." >&2; exit 2 ;;
    esac
    remote() { "$ADB" -s "$SERIAL" shell "$1" </dev/null 2>/dev/null | tr -d '\r'; }
    PROPS=$(remote getprop) || { echo "Could not read the phone's properties." >&2; exit 2; }
    KERNEL=$(remote 'uname -r' || true)
    FREE_KB=$(remote 'df -k /data' | awk 'NR > 1 && $4 ~ /^[0-9]+$/ {v = $4} END {print v}' || true)
    DSU_PACKAGE=$(remote 'pm list packages com.android.dynsystem' || true)
fi

prop() { printf '%s\n' "$PROPS" | awk -v k="[$1]: [" 'index($0, k) == 1 {v = substr($0, length(k) + 1); sub(/\]$/, "", v); print v; exit}'; }
FAILS=0 UNKNOWNS=0
ok()      { printf 'OK       %-20s %s\n' "$1" "$2"; }
fail()    { printf 'NO       %-20s %s\n' "$1" "$2"; FAILS=$((FAILS + 1)); }
unknown() { printf 'UNKNOWN  %-20s %s\n' "$1" "$2"; UNKNOWNS=$((UNKNOWNS + 1)); }
note()    { printf 'NOTE     %-20s %s\n' "$1" "$2"; }
number()  { [[ "$1" =~ ^[0-9]+$ ]]; }

[ -n "$(prop ro.build.version.sdk)" ] || { echo "No Android properties found." >&2; exit 2; }
echo "Device: $(prop ro.product.manufacturer) $(prop ro.product.model) ($(prop ro.product.device)), Android $(prop ro.build.version.release)"
echo

ABIS=$(prop ro.product.cpu.abilist)
case ",$ABIS," in
    *,arm64-v8a,*) ok "Processor" "$ABIS" ;;
    *) fail "Processor" "${ABIS:-not reported}; the phone image needs arm64-v8a" ;;
esac

case "$(prop ro.treble.enabled)" in
    true) ok "Treble" "enabled" ;;
    false) fail "Treble" "disabled; a generic image needs it" ;;
    *) unknown "Treble" "not reported" ;;
esac

VENDOR_API=$(prop ro.vendor.api_level)
[ -n "$VENDOR_API" ] || VENDOR_API=$(prop ro.board.api_level)
[ -n "$VENDOR_API" ] || VENDOR_API=$(prop ro.board.first_api_level)
[ -n "$VENDOR_API" ] || VENDOR_API=$(prop ro.vndk.version)
[ -n "$VENDOR_API" ] || VENDOR_API=$(prop ro.product.first_api_level)
if ! number "$VENDOR_API"; then unknown "Vendor version" "not reported"
elif [ "$VENDOR_API" -ge 31 ]; then ok "Vendor version" "$VENDOR_API"
else fail "Vendor version" "$VENDOR_API; this image carries vendor support for 31 (Android 12) and later"; fi

if [ -n "$KERNEL" ]; then
    MAJOR=${KERNEL%%.*}; REST=${KERNEL#*.}; MINOR=${REST%%[!0-9]*}
    if ! number "$MAJOR" || ! number "$MINOR"; then unknown "Kernel" "$KERNEL"
    elif [ $((MAJOR * 1000 + MINOR)) -ge 5010 ]; then ok "Kernel" "$KERNEL"
    else fail "Kernel" "$KERNEL; this Android 16 image needs 5.10 or later"; fi
else
    unknown "Kernel" "not available"
fi

LOCKED=$(prop ro.boot.flash.locked)
[ -n "$LOCKED" ] || LOCKED=$(prop ro.boot.vbmeta.device_state)
BOOT_STATE=$(prop ro.boot.verifiedbootstate)
case "$LOCKED/$BOOT_STATE" in
    0/*|unlocked/*|/orange) ok "Bootloader" "unlocked" ;;
    1/*|locked/*|/green|/yellow)
        fail "Bootloader" "locked; NexiOS is not signed by the phone's maker, so it will not boot"
        case "$(prop ro.oem_unlock_supported)" in
            1) note "Unlocking" "the phone reports unlock support; the maker or carrier can still refuse. Unlocking erases the phone" ;;
            0) note "Unlocking" "the phone reports that it cannot be unlocked" ;;
            *) note "Unlocking" "not reported; look up this exact model with its maker" ;;
        esac ;;
    *) unknown "Bootloader" "state not reported" ;;
esac

DSU=yes
if [ "$(prop ro.boot.dynamic_partitions)" = true ]; then ok "Dynamic partitions" "yes"
else unknown "Dynamic partitions" "not reported; DSU needs them"; DSU=no; fi

if [ -z "$PROPS_FILE" ]; then
    case "$DSU_PACKAGE" in
        *package:com.android.dynsystem*) ok "DSU installer" "present" ;;
        *) unknown "DSU installer" "not found; the reversible trial is not available"; DSU=no ;;
    esac
    if ! number "$FREE_KB"; then unknown "Free storage" "not readable"
    elif [ "$FREE_KB" -ge $((12 * 1024 * 1024)) ]; then ok "Free storage" "$((FREE_KB / 1024 / 1024)) GB"
    else unknown "Free storage" "$((FREE_KB / 1024 / 1024)) GB; free at least 12 GB for a DSU trial"; DSU=no; fi
else
    DSU=no
fi

PATCH=$(prop ro.build.version.security_patch)
[ -z "$PATCH" ] || note "Security patch" "phone $PATCH, NexiOS image 2025-12-05"

echo
if [ "$FAILS" -gt 0 ]; then
    echo "Result: NOT SUPPORTED as it is now. Do not install the image."
    exit 1
elif [ "$UNKNOWNS" -gt 0 ]; then
    echo "Result: UNKNOWN. Settle each UNKNOWN line for this exact model before trying the image."
    exit 3
fi
echo "Result: CANDIDATE. This does not prove that NexiOS boots or that calls, camera or sensors work."
[ "$DSU" = no ] || echo "Start with the DSU trial in INSTALL.md; it leaves the installed system in place."
