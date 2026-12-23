#!/usr/bin/env bash
set -euo pipefail

ANDROID_HOME="${ANDROID_HOME:-$HOME/android-sdk}"
export ANDROID_HOME ANDROID_SDK_ROOT="$ANDROID_HOME"
export PATH="$ANDROID_HOME/platform-tools:$ANDROID_HOME/emulator:$ANDROID_HOME/cmdline-tools/latest/bin:$PATH"
AVD="${1:-NexiPhone}"
SERIAL="${2:-}"
APK="$(cd "$(dirname "$0")/.." && pwd)/apps/nexios-android/app/build/outputs/apk/debug/app-debug.apk"

if ! adb devices | grep -q '^emulator-'; then
  echo "Starting $AVD; close with: adb emu kill" >&2
  emulator -avd "$AVD" -no-window -no-audio -gpu swiftshader_indirect -memory 3072 -no-snapshot-save >/tmp/nexios-emulator.log 2>&1 &
fi

if [ -z "$SERIAL" ]; then
  for _ in $(seq 1 30); do
    SERIAL="$(adb devices | awk '/^emulator-/{print $1; exit}')"
    [ -n "$SERIAL" ] && break
    sleep 1
  done
fi
[ -n "$SERIAL" ] || { echo "No emulator serial found" >&2; exit 1; }

adb -s "$SERIAL" wait-for-device
boot=""
for _ in $(seq 1 90); do
  boot="$(adb -s "$SERIAL" shell getprop sys.boot_completed 2>/dev/null | tr -d '\r' || true)"
  [ "$boot" = 1 ] && break
  sleep 2
done
[ "$boot" = 1 ] || { echo "Emulator did not boot" >&2; exit 1; }

adb -s "$SERIAL" shell input keyevent 82 >/dev/null 2>&1 || true
adb -s "$SERIAL" shell input swipe 540 1800 540 500 300 >/dev/null 2>&1 || true
adb -s "$SERIAL" install -r "$APK"
adb -s "$SERIAL" shell am start -n com.nexiloop.nexios/.MainActivity
