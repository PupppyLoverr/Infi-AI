# Changelog

## 2026-12-24 — NexiOS interface redesign

- One glass material for home, panels, the island and the lock screen, with an off switch, three styles and a tint slider.
- New home card, App Library, Search or ask, recent apps, app icons, and the Drift and Summit wallpapers.
- Lock clock can be moved, resized, set behind scenery and animated.
- Round call buttons in the island, and a music player on the lock screen.
- One switch removes Nexi AI from the phone, and stays off after a restart.
- Fixed a crash after a restart when the home screen read calendar data before the first unlock.

## 2026-12-01 — NexiOS one-shot autonomous implementation

### Added

- New `apps/nexios` React/TypeScript system prototype.
- Boot, first-run setup, lock screen, adaptive launcher, app drawer, widgets, dock, and tablet taskbar/split-view shell.
- Nexi Dynamic expandable activity surface for media, timer, AI, Connect, and transfer states.
- Grouped notification shade with sensitive-content hiding and quick actions.
- Control centre with persistent connectivity/brightness/volume state.
- Settings, Personalisation, Privacy, Files, Direct, Connect, Nexi AI, Notes, Clock, Calculator, Gallery, Browser, Updater, Phone, and Contacts surfaces.
- Deterministic local AI test double with provider disclosure, cancellation, timeout handling, and history-retention control.
- Connect protocol validators, pairing-code flow, pair/disconnect/revoke trust state, clipboard/relay consent toggles.
- Direct local-only messaging model with search and explicit no-backend disclosure.
- Light/dark themes, accents, wallpaper choices, material modes, icon styles, font scaling, reduced motion, reduced transparency.
- Unit tests for AI, Connect, and Direct logic.
- Automated screenshot capture script and evidence artifacts.
- Complete handoff documentation and ADRs.
- Root scripts: `dev:nexios`, `build:nexios`, `typecheck:nexios`, `shots:nexios`.
- Native `apps/nexios-android` Java shell/APK with HOME launcher candidacy, setup/lock/home, Nexi Dynamic, control centre, core app surfaces, tablet split container, persistence, notification permission flow, app-private files, deterministic AI, and plaintext TCP Connect/Direct development transport.
- Android emulator automation for phone, tablet, and two-emulator socket verification.
- Rebuilt native Android visual layer with original locally rendered line icons, redesigned launcher cards/dock, compact lock screen, styled inputs, and framed settings/app surfaces.
- Copied debug APK, hash, Android unit-test XML, lint report, emulator screenshots, and smoke logs.

### Preserved

- Existing Vellum application and packages. Original Vellum README copied to `docs/vellum-README.md`.
- NexiloopOS/Solyra desktop repository (`PupppyLoverr/Infi-AI`) untouched.

### Not built / not claimed

- Bootable Android/AOSP system image.
- Bootable/modified AOSP runtime or broad Android compatibility matrix.
- Google Play/GMS/certification.
- Production AI inference.
- Production LAN/discovery or encrypted Connect transport; the implemented socket path is plaintext development TCP.
- Production backend messaging/end-to-end encryption.
- Telephony, real sensors, secure hardware authentication, OTA/verified boot.
