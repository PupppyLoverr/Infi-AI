# Implementation status

Statuses use the required definitions: **Implemented and verified**, **Implemented, not verified**, **Partially implemented**, **Designed only**, **Blocked**, **Not started**.

## Native Android system (`apps/nexios-android`)

Verified means exercised in the Android 16 emulator. No physical phone has been tested.

| Feature | Status | Evidence / limitation |
|---|---|---|
| x86_64 emulator image | Implemented and verified | `build-image.sh`; starts from a wipe to the NexiOS lock screen |
| ARM64 phone image | Implemented, not verified | `build-gsi.sh`; files checked, never started |
| Home, drawer, folders, widgets, dock | Implemented and verified | Music, Notes and Storage widgets not exercised |
| Lock screen and its editor | Implemented and verified | PIN and fingerprint setup use Android's own screens |
| Status bar and Nexi Dynamic island | Implemented and verified | calls, texts, media, timers, transfers, recording; hotspot and navigation not exercised |
| Control centre and notifications | Implemented and verified | |
| Gestures, recent apps, split view, floating windows | Implemented and verified | |
| Calls | Implemented and verified | place, answer, decline, hang up; the in-call screen is Android's |
| Texts | Implemented and verified | receive, alert, threads; sending was not confirmed by a second device |
| Settings and Personalisation | Implemented and verified | Wi-Fi password join and Bluetooth pairing not exercised |
| Privacy switches and history | Implemented and verified | |
| Nexi AI | Partially verified | needs the user's API key; tested only with a local model |
| Nexi Space, Copy & Go, screen recording | Implemented and verified | recordings have microphone sound only |
| Nexi Link, phone side | Implemented and verified | tested against `linkd`; QR scan and PIN approval not exercised |
| Nexi Link, Solyra side | Not started | |
| Tablet and landscape layouts | Partially verified | main screens checked |
| Camera app | Android's own | |
| Updates over the air | Not started | |
| Smoothness on real hardware | Not measured | the test computer has no GPU |

## Browser system prototype (`apps/nexios`)

| Feature | Status | Evidence / limitation |
|---|---|---|
| NexiOS naming and product separation | Implemented and verified | `apps/nexios`, docs; Infi-AI untouched |
| Boot branding | Implemented and verified | `01-boot.png`; prototype boot animation |
| First-run setup | Implemented and verified | `02-setup.png`; device name/privacy/network/AI disclosure steps |
| Interrupted setup recovery | Partially implemented | setup step/completion persisted in localStorage; not platform recovery |
| Lock screen | Implemented and verified | `03-lock.png`; clock/date, privacy-aware previews, unlock flow |
| Secure authentication | Designed only | no hardware/keystore-backed authentication |
| Weather on lock screen | Blocked | no weather provider; UI honestly says unavailable |
| Home launcher/grid/icons/widgets | Implemented and verified | `04-phone-home.png`; custom grid, widgets, dock, drawer/search |
| Icon packs/themes | Partially implemented | prototype icon treatments, no external icon-pack format |
| Wallpaper-derived dynamic colour | Partially implemented | presets/accents; no extraction algorithm |
| Home gestures | Not started | click/tap model only |
| Nexi Dynamic | Implemented and verified in prototype | `05-nexi-dynamic.png`; expansion/cancellation/state feeding |
| Notification grouping/privacy/actions | Implemented and verified in prototype | `06-notifications.png` |
| Control centre | Implemented and verified in prototype | `07-control-centre.png` |
| Settings | Implemented and verified in prototype | `08-settings.png` |
| Personalisation centre | Implemented and verified in prototype | `09-personalisation.png` |
| Privacy centre | Implemented and verified in prototype | `10-privacy.png` |
| Nexi AI provider architecture | Implemented and verified as test double | `11-nexi-ai.png`; deterministic provider only |
| AI voice/image/local or remote inference | Blocked | no credentials/model runtime/device acceleration |
| Nexiloop Connect pairing/trust UI | Implemented and verified in prototype | `12-connect.png` |
| Nexiloop Direct local messaging | Implemented and verified in prototype | `13-direct.png` |
| Files app | Implemented and verified in prototype | virtual local index/search only |
| Notes/Clock/Calculator | Implemented and verified in prototype | persistent notes, timer/Dynamic integration, arithmetic parser |
| Gallery/Browser/Phone/Contacts/Updater | Partially implemented or designed only | explicit integration boundaries, not platform services |
| Tablet home/adaptive layout | Implemented and verified in prototype | `15-tablet-home.png` |
| Tablet split multitasking | Implemented and verified in prototype | `16-tablet-split.png`; browser layout only |
| Accessibility foundations | Partially implemented | semantic controls/labels/font scaling/reduced motion/transparency; no screen-reader verification |
| Browser persistence | Implemented and verified in prototype | localStorage-backed state; not secure production storage |

## Platform-level mission

| Feature | Status | Evidence / limitation |
|---|---|---|
| AOSP source/build/product config | Blocked | VM fails official disk/RAM requirements |
| Bootable NexiOS artifact | Emulator only | remastered from a prebuilt Android 16 image, not built from source; no phone tested |
| Physical-device boot verification | Blocked | no authorised device/device tree/vendor signing/recovery plan |
| Real radio/hardware control | Blocked | requires platform services/device hardware |
| Android permission/privacy dashboard enforcement | Blocked | app prototype cannot alter platform permission service |
| APK compatibility matrix | Partially implemented | one debug APK on Android 36 x86_64 emulator only |
| Google Play/GMS/certification/DRM/banking compatibility | Blocked | external licensing/certification and production signing required |
| Update/signing/recovery pipeline | Designed only / blocked | no release signing, OTA server, recovery, or verified-boot implementation |
| Production security | Blocked | plaintext development transport, debug signing, no Keystore-backed identity, no encrypted IPC |
