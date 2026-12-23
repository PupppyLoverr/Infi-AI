# NexiOS Android

This is the native Kotlin and Jetpack Compose NexiOS shell for Android 16. It
can run as a launcher during development or be placed in a remastered Android
system image as a privileged, platform-signed system application.

## What it contains

- launcher, lock screen, status area, Nexi Dynamic, panels, and multitasking
- responsive phone and tablet layouts
- Settings, Nexi Link, and first-party applications
- remastered x86_64 and ARM64 Android image tooling

## Build

The build machine needs Android SDK platform 36, Android Build Tools 36, and JDK 17+.

```bash
export ANDROID_HOME=$HOME/android-sdk
cd apps/nexios-android
./gradlew :shell:assembleDebug :shell:testDebugUnitTest :link:test :shell:lintDebug
```

Output:

```text
shell/build/outputs/apk/debug/shell-debug.apk
```

The debug APK is intended only for emulator and development verification.

## System image

`scripts/build-image.sh x86_64` remasters the locally installed Android 16
emulator image. `arm64-v8a` is also accepted, but that output cannot be
boot-tested on an x86_64 host.

`scripts/build-gsi.sh arm64` builds the generic image for unlocked ARM64 phones, and
`scripts/make-gsi-avd.sh` starts its x86_64 twin in the emulator. See
[INSTALL.md](../../INSTALL.md).

## Emulator verification

Build the APK, install it on an Android 16 emulator, and start the home screen:

```bash
adb install -r -g shell/build/outputs/apk/debug/shell-debug.apk
adb shell am start -n com.nexiloop.nexios/.home.HomeActivity
```

The custom Link protocol has automated authentication and tamper tests, but has
not undergone a formal security review.
