#!/bin/bash
# Installs the NexiOS image next to this script into the local Android SDK and starts it.
# Needs an Intel or AMD computer with Android Studio (or the SDK's "emulator" package).
#
#   ./run-nexios.sh           start NexiOS, keeping your data
#   ./run-nexios.sh --wipe    start from a factory reset
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
if [ -z "${ANDROID_HOME:-}" ]; then
    for d in "$HOME/Android/Sdk" "$HOME/Library/Android/sdk" "$HOME/android-sdk"; do
        [ -d "$d" ] && ANDROID_HOME=$d && break
    done
fi
EMU=${ANDROID_HOME:-}/emulator/emulator
[ -x "$EMU" ] || { echo "Android emulator not found. Install Android Studio, or set ANDROID_HOME." >&2; exit 1; }
case "$(uname -m)" in
    x86_64|amd64) ;;
    *) echo "This image needs an Intel or AMD computer; this one is $(uname -m)." >&2; exit 1 ;;
esac

IMAGE=$ANDROID_HOME/system-images/nexios/default/x86_64
if ! cmp -s "$HERE/image/SHA256SUMS" "$IMAGE/SHA256SUMS" 2>/dev/null; then
    echo "Checking and installing the NexiOS image..."
    if command -v sha256sum >/dev/null; then SUM="sha256sum"; else SUM="shasum -a 256"; fi
    (cd "$HERE/image" && $SUM -c SHA256SUMS >/dev/null) || { echo "The image is damaged. Unzip it again." >&2; exit 1; }
    mkdir -p "$IMAGE"
    cp -R "$HERE/image/." "$IMAGE/"
fi

AVD=${ANDROID_AVD_HOME:-$HOME/.android/avd}
if [ ! -d "$AVD/NexiOS.avd" ]; then
    mkdir -p "$AVD/NexiOS.avd"
    cp "$HERE/config.ini" "$AVD/NexiOS.avd/config.ini"
    printf 'avd.ini.encoding=UTF-8\npath=%s\ntarget=android-36\n' "$AVD/NexiOS.avd" > "$AVD/NexiOS.ini"
fi
ARGS=(-avd NexiOS -no-snapshot -no-boot-anim -gpu auto)
[ "${1:-}" = --wipe ] && { ARGS+=(-wipe-data); shift; }
exec "$EMU" "${ARGS[@]}" "$@"
