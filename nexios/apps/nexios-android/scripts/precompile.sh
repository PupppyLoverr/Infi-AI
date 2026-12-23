#!/bin/bash
# Compiles the shell to native code on a booted NexiOS emulator and saves the result,
# so the next scripts/build-image.sh run ships it precompiled instead of interpreting on first boot.
#
#   scripts/precompile.sh [adb serial]
set -euo pipefail
cd "$(dirname "$0")/.."
SERIAL=${1:-emulator-5556}
WORK=${WORK:-$HOME/nexios-image}
APK=shell/build/outputs/apk/release/shell-release.apk
ADB="adb -s $SERIAL"

[ "$($ADB shell sha256sum /system_ext/priv-app/NexiShell/NexiShell.apk | cut -d' ' -f1)" = "$(sha256sum "$APK" | cut -d' ' -f1)" ] \
    || { echo "The image on $SERIAL was not built from $APK"; exit 1; }
$ADB root >/dev/null; $ADB wait-for-device
$ADB shell cmd package compile -m speed -f com.nexiloop.nexios
mkdir -p "$WORK/odex"; rm -f "$WORK"/odex/*
C='/data/dalvik-cache/x86_64/system_ext@priv-app@NexiShell@NexiShell.apk@classes'
$ADB pull "$C.dex" "$WORK/odex/NexiShell.odex"
$ADB pull "$C.vdex" "$WORK/odex/NexiShell.vdex"
$ADB pull "$C.art" "$WORK/odex/NexiShell.art" 2>/dev/null || true
sha256sum "$APK" | cut -d' ' -f1 > "$WORK/odex/apk.sha256"
