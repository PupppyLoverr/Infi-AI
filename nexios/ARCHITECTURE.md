# NexiOS architecture

## Current verified implementation

`apps/nexios` is a modular React + TypeScript system prototype. It verifies interaction architecture, state machines, adaptive layout, security UX, and integration boundaries in a browser harness.

`apps/nexios-android` is a native Java Android runtime prototype. It implements the shell as a real Android application/launcher candidate with programmatic views, `SharedPreferences` persistence, Android notification-permission flow, app-private file storage, phone/browser intent handoff, and a plaintext TCP development transport for Connect/Direct verification. It does not masquerade as modified AOSP SystemUI or a bootable NexiOS image.

### Browser prototype runtime layers

```text
Prototype harness (apps/nexios/src/App.tsx)
  ├─ device-class control: phone/tablet presentation only
  └─ NexiOS shell (components/Shell.tsx)
       ├─ boot/setup/lock flows
       ├─ status bar, notification shade, control centre
       ├─ Nexi Dynamic live-activity surface
       ├─ adaptive launcher and app drawer
       ├─ tablet taskbar and split-view container
       └─ core app surfaces
             ├─ Settings / Personalisation / Privacy
             ├─ Files / Notes / Clock / Calculator / Gallery / Browser
             ├─ Nexi AI / Nexiloop Connect / Nexiloop Direct
             └─ Phone / Contacts / Updater integration boundaries
```


### Native Android runtime layers

```text
Android platform (unmodified emulator image)
  └─ com.nexiloop.nexios MainActivity (HOME + LAUNCHER candidate)
       ├─ boot/setup/lock/home shell state
       ├─ Nexi Dynamic and control-centre overlay
       ├─ core app panels and tablet split container
       ├─ NexiState SharedPreferences persistence
       ├─ Android integration edges
       │    ├─ POST_NOTIFICATIONS permission/test notification
       │    ├─ app-private file storage
       │    ├─ ACTION_DIAL / ACTION_VIEW handoff
       │    └─ battery percentage broadcast read
       └─ ConnectTransport plaintext TCP development fixture
            ├─ explicit fixture-code HELLO/PAIRED/REJECTED handshake
            ├─ Base64 MSG lines for Direct development messages
            └─ no encryption, production identity, LAN discovery, or replay protection
```

The Android runtime is intentionally an application shell, not platform integration. Android's own window manager, SystemUI, permission service, radio layer, launcher infrastructure, and sandbox remain underneath it.

### System state

`src/system/store.ts` owns the serialisable system model with Zustand. Persisted state includes personalisation, connectivity, permissions, Connect devices, Direct messages, notes, AI history preference, setup completion, and form factor. Transient state such as active overlays and running app windows is intentionally not restored as if it were hardware state.

Important rule: controls mutate this model and visible UI immediately. Where no real hardware/backend exists, the UI says so in place.

### AI architecture

`src/system/ai.ts` defines provider metadata and a deterministic local test double.

- Active provider: `deterministic-local`
- Remote provider: interface only, not configured
- Local model runtime: interface only, not configured
- Cancellation: `AbortController` boundary with timeout fallback
- Privacy: network processing defaults off; history retention can be disabled
- Disclosure: the app states that deterministic transformations are not machine-learning inference

Target Android integration should implement the same provider interface behind a privileged but permission-scoped system service. Credentials belong in Android Keystore-backed storage or the platform's approved credential APIs, never in source.

### Nexiloop Connect architecture

`src/system/connect.ts` defines protocol message validation and trust transitions.

Current verified scope:

- browser-prototype development fixture devices, explicit discovery, capability display, and consent toggles
- explicit pairing-code entry requirement
- pair / disconnect / revoke trust transitions
- native Android plaintext TCP HELLO/PAIRED/REJECTED development handshake
- native Android Base64-encoded Direct development messages over that TCP fixture

Not implemented and not claimed:

- LAN discovery
- encrypted transport (the implemented TCP fixture is plaintext)
- replay-resistant session establishment
- production key storage
- actual file transfer
- desktop NexiloopOS transport

Target protocol direction:

1. Device identity keys generated and stored in platform secure storage.
2. User-verified pairing ceremony (short authentication string or QR).
3. mutually authenticated encrypted session with nonces and replay protection.
4. capability negotiation before data transfer.
5. per-capability consent and visible active state.
6. revocation destroys keys/session state on both sides where possible.

### Nexiloop Direct architecture

`src/system/direct.ts` implements a local-message model, search, thread preview, and explicit `local-only` delivery state. The native Android runtime can additionally pass development messages through the plaintext TCP fixture when a fixture peer is connected; the UI discloses that path in place. There is no production backend. A production implementation should use a documented transport service with authentication, retry semantics, abuse controls, and a separately reviewed encryption design. End-to-end encryption is not claimed.

### Target Android OS architecture

When workstation requirements are met, NexiOS should be implemented as an AOSP-derived product rather than a launcher-only approximation:

```text
AOSP platform source (android-latest-release or selected stable tag)
  ├─ device target: initially Cuttlefish x86_64, then a documented physical device
  ├─ kernel/device tree/vendor integration for physical hardware
  ├─ Android framework and permission/notification/windowing services
  ├─ NexiOS product overlays and privileged system extensions
  │    ├─ SystemUI extensions: Nexi Dynamic, shade, control centre, lock surfaces
  │    ├─ Launcher implementation based on evaluated Launcher3 or clean-room alternative
  │    ├─ Settings/Privacy/Personalisation applications
  │    ├─ Nexi AI provider service
  │    ├─ Nexiloop Connect service
  │    └─ Nexiloop Direct application/service boundary
  ├─ update/signing/verified boot pipeline
  └─ compatibility test / certification workstream where legally available
```

The prototype informs UX and service boundaries; it is not source-compatible with AOSP SystemUI.

## Data flow examples

### Timer to Nexi Dynamic

Clock app → `startTimer` action → system store updates `timerSeconds` and `dynamic` → Nexi Dynamic renders progress/state → notification/lock surfaces can consume the same state without a second copy.

### AI prompt

User prompt → AI app → store action creates AbortController → deterministic provider transforms text → dynamic activity changes to working/finished/cancelled → message list respects retention preference.

### Connect pairing

Discovery toggle → fixture device visible → user enters fixture code → `canPairDevice` validates explicit code → trust state transitions → Privacy centre exposes revocation.

## Repository separation

- NexiOS mobile implementation: `PupppyLoverr/test`, `apps/nexios` plus root documentation.
- NexiloopOS/Solyra desktop: `PupppyLoverr/Infi-AI`, unmodified.
- Vellum design-tool workspace: preserved in this repository; not part of NexiOS runtime.

## Architectural decision records

- `docs/nexios/adr/0001-aosp-target-and-prototype-boundary.md`
- `docs/nexios/adr/0002-ai-provider-privacy-boundary.md`
- `docs/nexios/adr/0003-connect-local-transport-boundary.md`
