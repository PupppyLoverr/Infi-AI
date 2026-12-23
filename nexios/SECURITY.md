# NexiOS security and privacy

## Current threat assumptions

This repository contains a browser prototype plus a native Android application/launcher-candidate prototype. The Android artifact benefits from the normal Android application sandbox for its own app-private files and uses declared Android permissions, but it is not a privileged OS component. It does not implement or verify hardware-backed keystore, verified boot, SELinux policy changes, platform permission-service changes, production IPC isolation, or release signing. Those remain target-platform requirements.

## Implemented in the prototype

- Sensitive notification previews hidden by default.
- Explicit permission preferences per app/capability in Privacy centre.
- Contacts sample content is gated by the Contacts permission preference.
- AI network processing defaults off.
- AI provider disclosure states deterministic-test-double status.
- AI cancellation and history-retention controls.
- Connect discovery defaults off.
- Connect pairing requires an explicit fixture pairing code.
- Connect paired devices can be disconnected or trusted revoked.
- Clipboard sync and notification relay default off and display their transport limitations.
- Diagnostics default off; no analytics pipeline exists.
- No API keys, credentials, pairing secrets, or production endpoints are committed.
- Native Android manifest declares only `INTERNET` and `POST_NOTIFICATIONS`.
- Native Android backup is disabled in the manifest.
- Native Android Connect/Direct transport is explicitly labelled plaintext development TCP wherever exposed.

## Important limitations

- Browser localStorage is not secure credential storage. The prototype does not store real credentials. A production Android implementation must use Android Keystore-backed storage where supported.
- The Connect pairing code is a development fixture (`246810`) for UI/protocol verification only. It is not a production pairing secret.
- Connect transport is real plaintext TCP in the Android development fixture. It is not encrypted, mutually authenticated, replay-protected, or suitable for production use.
- The TCP fixture uses a fixed development pairing code (`246810`) solely so emulator tests can exercise acceptance/rejection paths. It is not a production pairing secret.
- Direct messages are stored locally in plain browser storage or Android `SharedPreferences`; network-delivered Android fixture messages are plaintext and explicitly labelled as development-transport evidence.
- No real camera/microphone/session is active, so privacy indicators do not prove hardware enforcement.
- The updater has no signing, rollback, verified-boot, or OTA implementation.

## Production Android requirements

For a real NexiOS build, security work must include:

1. Preserve Android application sandboxing and runtime permissions.
2. Keep SELinux enforcing; document any policy additions.
3. Use Android Keystore/hardware-backed keys where supported.
4. Protect exported activities/services/providers with explicit permissions and intent validation.
5. Use TLS certificate validation correctly for network services.
6. Avoid sensitive data in logs and crash reports.
7. Keep debug interfaces out of user/production builds.
8. Sign builds with controlled keys; implement rollback protection and verified boot correctly.
9. Audit dependencies, licences, and known vulnerabilities.
10. Test permission revocation, locked-device data exposure, backup/restore behaviour, and factory-reset/recovery flows.
11. Never bypass verified boot or device security as a development shortcut.

## Privacy centre design rule

Only display information the platform actually exposes or records. The prototype therefore states that no sensor history exists rather than fabricating access timelines.

## Secrets handling

No production secrets are present. Future provider credentials must be entered by the user/administrator, stored in platform secure storage, and excluded from git. CI must use scoped secrets and never print them.

## Remaining high-risk gaps

| Risk | Severity | Status |
|---|---|---|
| No real Android sandbox/permission enforcement in prototype | Critical for OS claims | Blocked until AOSP build |
| Connect transport is plaintext and lacks production authentication/replay protection | High | Real development fixture implemented; production transport still designed only |
| No secure credential storage implementation | High | Designed only |
| No production update/signing/recovery pipeline | High | Designed only |
| Browser persistence is not suitable for sensitive production data | Medium | Documented; no sensitive real data used |

## Native Android permission review

The Android artifact requests:

| Permission | Reason | Risk review |
|---|---|---|
| `INTERNET` | plaintext TCP development fixture | necessary for emulator transport verification; production transport must replace this with authenticated encrypted sessions |
| `POST_NOTIFICATIONS` | user-triggered test notification | runtime permission dialog is exercised; no background notification service exists |

The launcher activity is exported because Android HOME/LAUNCHER discovery requires it. There are no exported services, receivers, or content providers in the prototype. This reduces but does not eliminate attack surface. Input validation, secure storage, release signing, and a full permission-model review remain required before any real-device or production use.
