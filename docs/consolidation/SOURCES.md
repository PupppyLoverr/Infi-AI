# Consolidation Frozen Source Revisions

Branch: `consolidation/nexiloop-debian-cutefish`
Canonical base: `grok-master-rewrite` @ `f8e74b32208e6d05ee4cb60bfc990e3427cc8209`

All source refs below are frozen and must not be modified, rebased, force-pushed, or deleted.

| ID | Ref | Full SHA | Role |
|---|---|---|---|
| Base / A | `origin/grok-master-rewrite` | `f8e74b32208e6d05ee4cb60bfc990e3427cc8209` | Canonical base (exact notch/island, compositor, shell, apps, compat) |
| B | `origin/devin-nexiloopOS-rewrite` | `55ab037c0dd911dd2cb131e6ea6d55b4a4034863` | Targeted donor (Wayland background-effect blur, stability, branding, wallpapers) |
| C | `origin/reference/reused-debian-cutefish` | `3bca47f3b7bb2809b124068a7f15d4dcaf846c0b` | Narrow donor (Stage Manager WM semantics, Spotlight dispatch tests) |
| D | `origin/cursor-debian-cutefish-rewrite` | `344a371739d5fb1bbe0db4cd13b8040310b1c91b` | Security test reference (CUA isolation denied-case tests, dock tooltip regression) |
| E | `origin/cursor/nexiloop-cua-isolated-e70f` | `344a371739d5fb1bbe0db4cd13b8040310b1c91b` | Exact alias of D (excluded) |
| F | `origin/cursor/nexiloop-debian-cutefish-f1bb` | `36ec3e439fdecd9dce3fdcb521518bb21a684001` | Test technique reference (surfaceless capture, dock tooltip regression) |
| G | `origin/antigravity/nexiloop-debian-cutefish-rewrite` | `ab1e6b6a410620af658c74d1b77cb56a64cc10f2` | Identical production source to J (covered via J) |
| H | `origin/antigravity/nexiloop-debian-cutefish` | `46d7e3b60c83ccaf66ea00ae1071d4da00be2133` | CI & UEFI donor (amd64 OVMF install/reboot harness, Wine Xvfb CI, UTM/PWA doc) |
| I | `origin/capy-rewrite` | `e685b44124c0b34a03b43dc606f85ff6a80f90e1` | Docs reference (`docs/DROPPY-NOTCH.md` only) |
| J | `origin/nexiloop-debian-cutefish` | `4fe9ef1b4d1b1f5159f54ae34c7f06db20c2aa25` | Primary donor (GPUI Notes, Masterplan, single-SHA CI, visual refs, UPSTREAM.md) |
| Ref 1 | `origin/Claude-consolidation-branch` | `976a2e95b35d730d48105f66d00082a493c368f9` | Frozen historical reference |
| Ref 2 | `origin/antigravity-masterplan-implementation` | `3c18080584167a0a5580e89bdb014e56f72b84c5` | Frozen historical reference |
| Main | `origin/main` | `1055cb42cdac74d34c179ac4866e7bf0c39446a0` | Target PR base (preserved untouched) |
