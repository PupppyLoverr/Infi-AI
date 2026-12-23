# NexiOS roadmap

## Now verified

- Interactive phone/tablet system prototype
- Boot/setup/lock/launcher/shade/control centre surfaces
- Nexi Dynamic state surface
- Settings, Personalisation, Privacy, Files, Notes, Clock, Calculator, Gallery, Browser boundary, Updater boundary, Phone/Contacts boundaries
- Deterministic local AI provider architecture and cancellation
- Connect pairing/trust state and protocol validators
- Direct local-message transport boundary
- Native Android debug APK/launcher candidate verified on Android 36 emulators
- Android HOME resolution, notification permission path, app-private files, persistence, and tablet in-app split evidence
- Plaintext TCP Connect/Direct development transport verified between two emulator instances
- Required handoff documentation and visual evidence

## Critical path to a real OS

1. Provision an AOSP-capable build machine or CI runner meeting current official disk/RAM requirements.
2. Sync `android-latest-release` or a deliberately selected stable tag.
3. Build an unmodified baseline Cuttlefish target and prove emulator boot.
4. Add a minimal NexiOS product configuration.
5. Implement/integrate SystemUI surfaces in Android source.
6. Integrate launcher, settings, privacy, updater, and core apps.
7. Establish signing/verified-boot/update/recovery strategy.
8. Select and validate a physical device with maintainer-supported device tree and recovery path.

## High priority

- Android SystemUI implementation of Nexi Dynamic using real live notification/progress APIs.
- Real Android permission enforcement and privacy indicators.
- Production AI provider credential storage and explicit consent flows.
- Replace plaintext development TCP with Connect encrypted transport, authenticated pairing, replay resistance, and NexiloopOS counterpart.
- Direct backend/transport selection and security review.
- TalkBack, keyboard, pointer, contrast, touch-target, reduced-motion verification.
- App compatibility test matrix.
- Performance baseline: boot time, memory, frame stability, battery, thermal, storage.

## Medium priority

- Expanded system apps with real platform data.
- Tablet freeform/desktop windowing where Android target supports it.
- External display and stylus support on capable hardware.
- Icon pack/wallpaper/theming engine.
- Notification history using real platform records.
- iOS/iPadOS companion app architecture.

## Known dependencies

- AOSP build infrastructure
- Android device/emulator availability
- physical device vendor artifacts
- signing credentials and release process
- AI model/provider licensing and credentials
- messaging/connect backend decisions
- Google licensing/certification if GMS is pursued
