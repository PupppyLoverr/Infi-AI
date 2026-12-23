# ADR 0001: AOSP target and prototype boundary

Date: 2026-12-01

## Decision

NexiOS targets AOSP or a suitable maintained Android-derived open-source base. The first practical verification target is a Cuttlefish/x86_64-class virtual device, not a physical phone. The current repository contains an interactive TypeScript prototype because the VM does not meet AOSP's documented disk/RAM requirements.

## Consequences

- Prototype screenshots are valid evidence for UX/state architecture only.
- No boot, APK, telephony, Android permission, or hardware claim may be made from the prototype.
- The next engineering phase must build an unmodified AOSP baseline before adding NexiOS product changes.
