# Testing and verification

## Commands run in this run

| Check | Command | Result |
|---|---|---|
| NexiOS TypeScript | `pnpm typecheck:nexios` | Passed |
| NexiOS production build | `pnpm build:nexios` | Passed |
| Browser/unit suite | `pnpm test:unit` | Passed: 5 test files, 35 tests |
| Repository lint | `pnpm lint` | Completed with 7 CSS specificity warnings, no errors |
| Browser render smoke/evidence | `pnpm shots:nexios` | Passed: 16 screenshots, zero browser console/page errors |
| Browser interaction smoke | `pnpm smoke:nexios` | Passed; output in `artifacts/nexios/interaction-smoke.log` |
| Android build/tests/lint | `cd apps/nexios-android && ./gradlew testDebugUnitTest lintDebug assembleDebug` | Passed: build successful, 5 JVM tests, lint 0 errors / 23 warnings |
| Android phone runtime smoke | `python3 scripts/smoke-nexios-android.py --device emulator-5554 --variant phone` | Passed 11 checks; `artifacts/nexios-android/phone-smoke.log` |
| Android tablet runtime smoke | `python3 scripts/smoke-nexios-android.py --device emulator-5556 --variant tablet` | Passed 12 checks; `artifacts/nexios-android/tablet-smoke.log` |
| Android two-emulator Connect/Direct smoke | `python3 scripts/smoke-nexios-connect-peer.py --server emulator-5556 --client emulator-5554` | Passed 3 checks; `artifacts/nexios-android/connect-peer-smoke.log` |

## Android runtime smoke coverage

Phone and tablet runs each verified:

1. NexiOS home launcher renders.
2. Android HOME intent resolves to `com.nexiloop.nexios/.MainActivity`.
3. Settings opens.
4. Control centre opens.
5. Deterministic AI answer appears.
6. Wrong fixture pairing code is rejected locally.
7. Correct fixture code pairs over a real plaintext TCP fixture.
8. Direct sends a message over the development TCP fixture.
9. A real app-private file is created.
10. Android notification permission/notification path responds.
11. Connect trust persists across process death.

Tablet additionally verified split view rendering two app surfaces.

The two-emulator peer run verified:

1. Phone client paired with tablet server through adb host-forwarded TCP.
2. Client Direct used the live TCP transport.
3. Tablet server received the cross-emulator Direct message.

This is real socket evidence, but only in the emulator development topology. It does not validate production LAN discovery, encryption, identity, replay protection, background operation, or file transfer.

## Android build artifact

Committed evidence copies:

- `artifacts/nexios-android/nexios-shell-debug.apk` — debug APK, 948,007 bytes
- `artifacts/nexios-android/nexios-shell-debug.apk.sha256` — SHA256 `08f0044ae9b968bc615405ab2942b8716cd2b2575c783ceea1042e59b7dfe502`
- `artifacts/nexios-android/android-unit-test-results.xml` — JVM test result
- `artifacts/nexios-android/android-lint-report.txt` — Android lint report

The APK is debug-signed and is a development artifact only.

## Android visual evidence

Genuine emulator screenshots in `artifacts/nexios-android/`:

- `phone-01-setup.png` through `phone-11-notification-path.png`
- `tablet-01-setup.png` through `tablet-12-split-view.png`
- `connect-peer-01-server.png`, `connect-peer-02-client.png`, `connect-peer-03-received.png`

Screenshots were captured with `adb emu screenrecord screenshot`; the initial Android 36.1 emulator image was abandoned after repeated SurfaceFlinger readback crashes, and final evidence uses Android 36 x86_64 Google APIs images.

## Browser prototype unit coverage

`tests/unit/nexios/core.test.ts` covers deterministic AI disclosure/cancellation, Connect validation/trust, and Direct local-only behaviour. Existing Vellum unit tests also passed unchanged.

## Browser visual evidence

The 16 genuine browser screenshots remain in `artifacts/nexios/` and cover boot, setup, lock, phone home, Nexi Dynamic, notifications, control centre, Settings, Personalisation, Privacy, Nexi AI, Connect, Direct, Files, tablet home, and tablet split view. They are browser prototype evidence, not firmware evidence.

## Generic system image

```bash
tests/unit/nexios/check-device.test.sh                 # device check, with fake adb and fastboot
cd apps/nexios-android
scripts/build-gsi.sh x86_64 && ADB=1 scripts/make-gsi-avd.sh   # then: emulator -avd NexiGsi
```

Results with shell 0.2.0 on the Android 16 x86_64 emulator, SELinux enforcing:

| Test | Result |
|---|---|
| Device check tests | 22 of 22 passed |
| First start, new data | lock screen, then home screen; about 40 s |
| Two restarts | both reached the lock screen; display on after about 20 s |
| Open every app in the launcher list | 26 of 26 |
| 2,000 random inputs in the shell | no crash and no "not responding" report |
| Shell memory after those tests | 72 MB PSS |
| ARM64 image | file system clean, full hash tree verified, shell and browser match the built APKs, 64-bit ARM `init` |

DSU could not be tested in the emulator: it installs, but the emulator's data disk has no partition
name, so Android goes back to its own system at the restart. The emulator also refuses ARM64
images on an x86_64 computer.

## Known test limitations

- System images were started in the x86_64 emulator only; the ARM64 image has never been started.
- Android SystemUI, Telephony, Hardware Composer, Keystore, permission-service internals, radios, sensors, recovery, OTA, and verified boot were not tested.
- Emulator tests used one Android version/API/image architecture: Android 36 x86_64 Google APIs.
- No physical device, bootloader, modem, battery, thermal, frame-time, memory-pressure, or long-duration soak testing was performed.
- Connect/Direct network evidence is plaintext development TCP only.
- Accessibility was not verified with TalkBack or external keyboard/screen-reader tooling.
- Tablet split view is an in-app container, not Android multi-window/window-manager integration.
- Browser screenshot automation is evidence capture, not a complete end-to-end test suite.

## Lint warnings

Biome reports 7 CSS descending-specificity warnings in `apps/nexios/src/styles.css`. Android lint reports 0 errors and 23 warnings, mostly custom-view draw allocations, hardcoded prototype text/i18n, deprecated backup attribute, newer SDK availability, and now-unnecessary SDK checks. They do not block the debug build; production hardening should address them.
