# Install NexiOS

| Where | What you get | Tested |
|---|---|---|
| Android Emulator on an x86_64 computer | the full NexiOS system | yes |
| Android 16 phone, as an app | the NexiOS home screen, without system permissions | no phone was available |
| Unlocked ARM64 Android phone, as a generic image | the full NexiOS system | image built and checked, never started on a phone |
| iPhone | nothing; there is no NexiOS image for any iPhone | see [DEVICE_SUPPORT.md](DEVICE_SUPPORT.md#iphone-11) |

NexiOS has no one-click phone installer. Partition layouts, unlocking and recovery differ
between phones, and a command that is right for one phone can stop another from starting.

## Build the ARM64 image

On Ubuntu, with the Android SDK (platform 36, build-tools 36, platform-tools) and JDK 17 or later:

```bash
sudo apt install curl unzip e2fsprogs attr openssl python3
export ANDROID_HOME=$HOME/android-sdk
cd nexios/apps/nexios-android
AVBTOOL=/path/to/avbtool scripts/build-gsi.sh arm64
```

`avbtool` is part of the Android source: <https://android.googlesource.com/platform/external/avb/>.
Allow about 8 GB of free disk space. `sudo` is used only to mount the image file.

The script downloads Google's Android 16 image, checks its SHA-256, adds NexiOS and writes
these files to `~/nexios-gsi/out/arm64/`:

- `nexios-<version>-gsi-arm64.img`: the raw system image
- `nexios-<version>-gsi-arm64.img.gz`: the same image for DSU
- `nexios-<version>-gsi-arm64.json`: size, base image and hashes
- `SHA256SUMS`

The base is an experimental Android 16 release with the 2025-12-05 security patch. The image
does not update itself. The shell is signed with Android's public test key, so anyone can sign
an app that gets system access. **Use it on a spare phone without personal data, never as your
main phone.** Google asks that GSIs are not redistributed, so build the image yourself and do
not publish it: <https://developer.android.com/topic/generic-system-image/releases>.

## Check a phone

Turn on USB debugging, connect the phone and run:

```bash
nexios/scripts/check-device.sh
```

With several devices connected, add `-s SERIAL` (from `adb devices`). The script only reads:
it never restarts, unlocks, erases or installs.

| Result | Exit code | Meaning |
|---|---:|---|
| `CANDIDATE` | 0 | the known requirements are met; it is still not proof that NexiOS starts |
| `NOT SUPPORTED` | 1 | do not install the image |
| no result | 2 | no usable connection to a phone, or a wrong option |
| `UNKNOWN` | 3 | settle each `UNKNOWN` line for this exact model first |

## Before you try the image on a phone

1. Back up everything. Unlocking the bootloader erases the phone.
2. Download the maker's official factory image for the exact model, and read its restore steps.
3. Read the maker's unlock instructions. Some makers and carriers do not allow unlocking.
4. Charge the phone and use a reliable USB cable.
5. Never relock the bootloader while NexiOS or any other unofficial system is installed. The
   phone may then refuse to start.

## Phone trial with DSU

Dynamic System Updates (DSU) puts a second system beside the installed one, with its own data.
A restart returns to the original system. The bootloader must be unlocked, because phones only
trust systems signed by Google or their maker. These steps follow Google's documentation; nobody
has tried them with NexiOS on a phone yet.

```bash
cd ~/nexios-gsi/out/arm64
sha256sum -c SHA256SUMS
NAME=$(basename nexios-*-gsi-arm64.json .json)
RAW=$(stat -c %s "$NAME.img")

adb push "$NAME.img.gz" /storage/emulated/0/Download/
adb shell am start-activity \
  -n com.android.dynsystem/com.android.dynsystem.VerificationActivity \
  -a android.os.image.action.START_INSTALL \
  -d "file:///storage/emulated/0/Download/$NAME.img.gz" \
  --el KEY_SYSTEM_SIZE "$RAW" \
  --el KEY_USERDATA_SIZE 8589934592
```

Accept the prompt on the phone, wait for the notification, then choose **Restart** in it.

- To leave NexiOS, restart the phone.
- To remove it, choose **Discard** in the notification of the original system.
- If it does not start, hold the power button to restart. The phone returns to its own system.

Source: <https://developer.android.com/topic/dsu>.

## Replacing the installed system

Do this only after a DSU trial worked on the same phone, and only with instructions written for
that exact model. It replaces the installed system and erases your data. Google's general
steps, and its warning that they do not fit every phone, are at
<https://source.android.com/docs/core/tests/vts/gsi>. This project gives no flashing commands,
because it has not tested any phone.

## Run it in the emulator

This starts the same build for x86_64, on top of the emulator's own vendor partition and kernel:

```bash
sdkmanager "system-images;android-36;default;x86_64" emulator
cd nexios/apps/nexios-android
AVBTOOL=/path/to/avbtool scripts/build-gsi.sh x86_64
LP=/path/to/lptools scripts/make-gsi-avd.sh
$ANDROID_HOME/emulator/emulator -avd NexiGsi
```

`LP` is the folder with `lpdump`, `lpunpack` and `lpmake`; Fedora's `android-tools` package has them.
For automated tests, `ADB=1 scripts/make-gsi-avd.sh` turns on `adb` in the emulator's copy.

## Run the ready-made emulator package

`scripts/build-image.sh x86_64` makes a different emulator image, based on the SDK's own system
image. Use this one to try NexiOS. `scripts/run/` holds the launchers for it.

You need an Intel or AMD computer with [Android Studio](https://developer.android.com/studio), 8 GB of
free disk space and hardware virtualisation turned on.

1. Unzip `NexiOS-emulator-x86_64.zip`.
2. Start it from the unzipped folder:
   - Linux or Intel Mac: `./run-nexios.sh`
   - Windows: `powershell -ExecutionPolicy Bypass -File run-nexios.ps1`
3. Swipe up on the lock screen.

Your data is kept between starts. Add `--wipe` (Windows: `-Wipe`) for a factory reset. Apple
silicon Macs cannot run this image. The image contains Google's emulator system, so do not publish it.

## Install only the home screen

On an Android 16 phone:

```bash
cd nexios/apps/nexios-android
./gradlew :shell:assembleDebug
adb install -r shell/build/outputs/apk/debug/shell-debug.apk
```

Without the system image the shell does not get its system permissions, so features that need
them do not work. Remove it with `adb uninstall com.nexiloop.nexios`.
