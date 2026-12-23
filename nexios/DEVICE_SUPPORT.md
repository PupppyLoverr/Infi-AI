# Device support

Install steps are in [INSTALL.md](INSTALL.md). No phone model is on a tested list yet: this
project has never started NexiOS on a physical phone.

| Device | State | Evidence |
|---|---|---|
| Android Emulator, x86_64, Android 16 | Works | the generic image starts to the NexiOS lock screen and home screen |
| ARM64 Treble phone with an unlocked bootloader | Experimental | ARM64 image built and its contents checked; never started |
| ARM64 phone with a locked bootloader | Not supported | the phone rejects a system its maker did not sign |
| 32-bit phone, or one without Treble | Not supported | the image is 64-bit ARM and needs Treble |
| iPhone 11 | Not supported | no Android system was found for the iPhone 11 that NexiOS could build on |

## ARM64 Android phones

`scripts/check-device.sh` checks these requirements without changing the phone:

- `arm64-v8a` processor and Treble
- vendor software for Android 12 (API 31) or later; the image carries vendor support libraries
  (VNDK) for versions 31 to 34
- Linux kernel 5.10 or later, which this Android 16 release's network loader asks for
- unlocked bootloader
- dynamic partitions, the DSU installer and 12 GB of free storage, for a trial beside the
  installed system

Meeting them all does not guarantee a start. A generic image uses the phone's own drivers, so
calls, camera, fingerprint, sensors and battery life have to be tested on each model.
Before a model is listed as supported, record the exact model and software version, start and
restart results, the state of each hardware feature, and a tested way back to the factory system.

Sources: [generic system images](https://source.android.com/docs/core/tests/vts/gsi),
[GSI releases](https://developer.android.com/topic/generic-system-image/releases),
[DSU](https://developer.android.com/topic/dsu),
[bootloader locking](https://source.android.com/docs/core/architecture/bootloader/locking_unlocking).

## iPhone 11

NexiOS cannot be installed on an iPhone 11 (A13, `iPhone12,1`).

- **Project Sandcastle**, which ran Android on some iPhones, lists only the iPhone 7, iPhone 7
  Plus and iPod touch 7: <https://projectsandcastle.org/status>.
- **checkra1n** covers the iPhone 5s to the iPhone X: <https://checkra.in/>.
- **usbliter8** is a newer boot ROM exploit that covers the A13 and needs a separate RP2350 board.
  Its original repository no longer opens; this public copy has the README:
  <https://github.com/burnegg/usbliter8>. The copy has not been reviewed here, so do not run it on trust.
- **Orchard Linux** recorded a Linux start from memory on an iPhone 11 on 2026-12-15 through
  usbliter8. Display and touch work; graphics acceleration, sound, cameras and mobile calls do
  not: <https://github.com/OrchardLinux/orchard/blob/main/docs/bring-up/a13.md>.

- **Project Cascadia** reports native Linux on the iPhone 11 with touch, Wi-Fi, Bluetooth, an XFCE
  desktop and internal storage: <https://github.com/rzxvx/Project-Cascadia>.

These projects report that the phone can run Linux. That is not Android, and NexiOS would still need an
Android kernel setup, a vendor partition and graphics drivers for the A13. That is a separate
porting project with no known finish date.

## Building Android from source

| Requirement | Official AOSP guidance | This VM | Result |
|---|---:|---:|---|
| Architecture | 64-bit x86 | x86_64 | Pass |
| Disk | 400 GB free | 98 GiB free | Fail |
| RAM | 64 GB minimum | 31 GiB | Fail |
| OS | 64-bit Linux/glibc, Ubuntu 18.04+ | Ubuntu Linux | Pass |
| Physical device | Required for device image | None attached/authorised | Not available |

A full Android source build does not fit on that machine, so both images start from a prebuilt Android 16 system.
