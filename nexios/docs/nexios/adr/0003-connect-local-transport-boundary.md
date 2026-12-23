# ADR 0003: Connect development transport boundary

Date: 2026-12-01

## Decision

Nexiloop Connect currently implements protocol validation, explicit fixture pairing, trust transitions, and consent controls. The native Android artifact additionally implements a deliberately plaintext TCP development transport with a `HELLO`/`PAIRED`/`REJECTED` handshake and Base64-encoded Direct message lines. This fixture exists to prove real socket behavior in emulator development environments.

It does not implement LAN discovery, encrypted transport, production identity keys, replay protection, file transfer, background service operation, or a NexiloopOS desktop counterpart.

## Consequences

- UI, pairing, socket, failure, and security-state flows can be tested honestly.
- Plaintext fixture traffic must be labelled as non-production wherever exposed.
- Production protocol work remains a critical dependency and must use authenticated identities, encrypted sessions, replay resistance, capability negotiation, user verification, and revocation.
- End-to-end encryption or production cross-device delivery must not be claimed until implemented and verified.
