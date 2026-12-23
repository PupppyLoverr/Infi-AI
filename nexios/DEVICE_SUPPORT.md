# Device support and target strategy

## Target decision

Initial development target: **Android emulator/Cuttlefish-class x86_64 virtual device**, then a physical device only after a maintained device tree and recovery path are selected.

Reasoning:

- No physical Android device is attached or authorised in this environment.
- AOSP documents Cuttlefish-style targets and virtual-device workflows.
- Cuttlefish reduces risk of bricking hardware and allows SystemUI/windowing iteration.
- Physical-device work requires vendor blobs, kernel source, partition layout, bootloader state, recovery images, and explicit flashing authorisation.

## Current machine suitability for full AOSP

| Requirement | Official AOSP guidance | This VM | Result |
|---|---:|---:|---|
| Architecture | 64-bit x86 | x86_64 | Pass |
| Disk | 400 GB free | 98 GiB free | Fail |
| RAM | 64 GB minimum | 31 GiB | Fail |
| OS | 64-bit Linux/glibc, Ubuntu 18.04+ | Ubuntu Linux | Pass |
| Physical device | Required for device image | None attached/authorised | Not available |

Conclusion: an AOSP checkout/build is blocked. A stock emulator image was still useful for verifying the native Android shell/APK, but because that image is unmodified Android it does not prove the OS mission.

## Hardware feature status in prototype

| Capability | Status |
|---|---|
| Phone/tablet layouts | Implemented in browser prototype and native Android app shell; emulator screenshot-verified |
| Display cutout adaptation | Designed only; harness uses centered/offset presentation concepts |
| Always-on display | Not implemented; hardware/OLED dependency |
| Telephony/modem | Boundary UI only; no modem or carrier service |
| Camera/microphone | No hardware access or permission enforcement |
| Bluetooth/Wi‑Fi radios | Prototype state toggles only; no hardware/radio control |
| GPS/location | Not implemented |
| Stylus/handwriting | Not implemented |
| External display | Not implemented |
| Biometrics/secure authentication | Not implemented |
| Hardware-backed keystore | Not implemented |

## Physical device requirements for continuation

Before selecting a physical target, document:

- exact model and SKU
- unlockable bootloader policy
- existing AOSP/LineageOS/device-tree support
- kernel source and vendor binary availability
- partition layout and A/B update support
- recovery/fastboot rescue path
- display cutout and panel capabilities
- modem/camera/HAL support status
- battery/thermal characteristics
- owner consent, backups, and explicit flashing approval

## Recovery guidance

Do not flash this repository state to any device. It contains no bootable Android image. Any future flashing instructions must include backup, rollback, factory image recovery, battery/charge requirements, exact images, hashes, and a supported device-specific rescue path.
