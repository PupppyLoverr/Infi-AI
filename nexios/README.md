# NexiOS

NexiOS is an original Android 16 phone and tablet system in the Nexiloop
ecosystem. This folder is deliberately isolated from the Solyra desktop code.

## Important status

`apps/nexios-android` is the current native Kotlin and Jetpack Compose shell.
It includes the launcher, lock screen, status area, Nexi Dynamic, panels,
multitasking, first-party applications, Nexi Link, responsive layouts, and
Android image tooling. Its debug build, unit tests, Link tests, and Android lint
pass. The x86_64 system image takes about 1.95 GB installed.

`apps/nexios` preserves the earlier interactive browser design prototype.

The ARM64 image has not been boot-tested on the x86_64 development host. A
physical phone still needs a compatible, unlockable model and device-specific
installation work. Google Play, device certification, arbitrary-phone
compatibility, and a formal security review of the custom Link protocol are not
claimed.

## Quick start

```bash
pnpm install
pnpm dev:nexios
```

Open the printed local URL (default `http://127.0.0.1:4174`). Use the Phone/Tablet controls at the top of the prototype harness.

Production-style static build:

```bash
pnpm build:nexios
pnpm --filter @nexios/system-prototype preview
```

Verification:

```bash
pnpm typecheck:nexios
pnpm test:unit
pnpm lint
pnpm shots:nexios   # requires the preview server on port 4174
pnpm smoke:nexios   # requires the preview server on port 4174

export ANDROID_HOME=$HOME/android-sdk
pnpm build:nexios-android
# with Android 36 emulator AVDs running:
pnpm smoke:nexios-android -- --device emulator-5554 --variant phone
pnpm smoke:nexios-android -- --device emulator-5556 --variant tablet
pnpm smoke:nexios-connect-peer -- --server emulator-5556 --client emulator-5554
```

## Documentation map

- `RESEARCH.md` — platform research, source URLs, Infi-AI audit, and feature matrix.
- `ARCHITECTURE.md` — prototype and target Android architecture.
- `DESIGN_SYSTEM.md` — Nexi design language and tokens.
- `BUILD.md` — exact build commands and artifact locations.
- `TESTING.md` — commands, results, limitations, and evidence.
- `SECURITY.md` — threat assumptions, permissions, secrets, and risks.
- `USER_GUIDE.md` — everyday use, gestures, and connecting to a computer.
- `INSTALL.md` — build the images, check a phone, and try NexiOS.
- `DEVICE_SUPPORT.md` — supported devices, phone requirements, and the iPhone 11.
- `COMPATIBILITY.md` — Android app, GMS, and companion-device compatibility.
- `ROADMAP.md` — remaining work ranked by importance.
- `IMPLEMENTATION_STATUS.md` — feature-by-feature status matrix.
- `RUN_REPORT.md` — factual report for this autonomous run.
- `ENGINEERING_INVENTORY.md` — repository/toolchain inventory before implementation.
- `docs/nexios/adr/` — architectural decision records.

## Repository boundary

NexiOS is mobile. NexiloopOS/Solyra desktop work in `PupppyLoverr/Infi-AI` remains separate. Shared Nexiloop concepts are limited to documented interfaces and reusable design/engineering principles.
