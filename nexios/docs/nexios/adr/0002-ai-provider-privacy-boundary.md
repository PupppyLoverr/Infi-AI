# ADR 0002: AI provider privacy boundary

Date: 2026-12-01

## Decision

Nexi AI uses a modular provider interface. This run ships only a deterministic local test double. Remote and local-model providers are represented as unconfigured integration points. Network processing defaults off and history retention is user-controlled.

## Consequences

- The UI can be tested without credentials or fabricated inference claims.
- Production implementation must add secure credential storage, streaming, timeouts, model/provider disclosure, permission-aware context access, and offline behaviour.
- Sensitive context must never be uploaded silently.
