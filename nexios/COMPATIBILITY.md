# Compatibility

## Android application compatibility

The repository now includes a native Android debug APK that itself runs on Android 36 x86_64 emulator images. That verifies this application artifact in one emulator configuration only. NexiOS still does not exist as an Android OS distribution and there is no app-compatibility matrix for third-party APKs.

Target-state compatibility goals once an AOSP build exists:

- standard APK installation through Android package management
- ordinary Android activity, permission, lifecycle, notification, background-execution, and accessibility behaviour
- adaptive layouts and large-screen/windowing compatibility
- preservation of Android app sandboxing
- compatibility testing against a representative app matrix

No promise is made that every Android application, DRM-dependent application, banking application, or Google-dependent application will work.

## Google Play / Google Mobile Services

AOSP does not include Google Play or proprietary Google Mobile Services. Distribution and certification require appropriate agreements, compatibility testing, and device certification. NexiOS currently has:

- no GMS integration
- no Play Store
- no certification
- no Play Integrity result
- no claim of Play compatibility

Lawful alternatives to document for early development builds include direct APK installation, F-Droid or another legitimate store/source, and web applications, subject to their own security and licensing constraints.

## iPhone and iPad support

An AOSP system image cannot normally replace iOS or iPadOS on ordinary Apple hardware because Apple controls the boot chain, firmware, drivers, and platform security. NexiOS does not attempt unsupported iPhone OS replacement.

Future Nexiloop Connect/Direct companion apps for iOS/iPadOS should be separate native applications using Apple's supported development and distribution mechanisms. That is a separate workstream.

## NexiloopOS compatibility

NexiloopOS/Solyra remains a separate Linux desktop product. Compatibility means documented cross-device protocols and shared product concepts, not a merged codebase. Current compatibility evidence is limited to plaintext TCP development transport between two Android emulator instances; no desktop transport exists yet.
