# Consolidation Artifacts & Provenance

- **Canonical branch:** `consolidation/nexiloop-debian-cutefish`
- **Base commit:** `f8e74b32208e6d05ee4cb60bfc990e3427cc8209` (`origin/grok-master-rewrite`)
- **Frozen source SHAs:** recorded in `docs/consolidation/SOURCES.md` (all 12 verified unchanged).

## Required Local `.deb` Packages Built by `debs.yml`

1. `nexiloop-branding` (`os/nexiloop/branding`)
2. `nexiloop-compositor` (`os/cutefish/compositor`)
3. `nexiloop-filemanager` (`os/cutefish/filemanager`)
4. `nexiloop-settingsd` (`os/nexiloop/settingsd`)
5. `cupertino-settings` (`third-party/cupertino`)
6. `nexiloop-terminal` (`apps/terminal`)
7. `nexiloop-notes` (`apps/nexiloop-notes` — **required**, build failure fails CI)
8. `nexiloop-ask` (`os/nexiloop/ask`)
9. `nexiloop-setup-assistant` (`ci/pack-setup-assistant.sh`)
10. `nexiloop-macapps` (`os/nexiloop/macapps`)
11. `nexiloop-winapps` (`os/nexiloop/winapps`)
12. `cutefish-computer-use` (`os/cutefish/computer-use`)

## Single-SHA Provenance Manifests

- `debs.yml` emits `manifest-{arch}.json` containing `source_sha`, `arch`, and every `.deb`'s `file`, `package`, `version`, `arch`, `bytes`, and `sha256`, uploaded under `nexiloopOS-debs-{arch}-{github.sha}`.
- `debian.yml` downloads ONLY `nexiloopOS-debs-{arch}-{TARGET_SHA}`, asserts `manifest.source_sha == TARGET_SHA` and `"nexiloop-notes" in packages`, builds the ISO, enforces `iso_bytes <= 2,000,000,000`, and emits `nexiloopOS-1.0-debian13-{arch}.manifest.json` + `.iso.sha256`.
- Local ISO/package hashes are not populated here because `live-build` is executed in Debian Trixie CI (`.github/workflows/debs.yml` → `.github/workflows/debian.yml`).
