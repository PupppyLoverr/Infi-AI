# Consolidation Artifacts & Provenance

- **Canonical branch:** `consolidation/nexiloop-debian-cutefish`
- **Base commit:** `f8e74b32208e6d05ee4cb60bfc990e3427cc8209` (`origin/grok-master-rewrite`)
- **Verified CI build SHA:** `bdccd2971534fe2a2e143a80c9e55ba5f56ee95b` ([run 47261237251](https://github.com/PupppyLoverr/Infi-AI/actions/runs/47261237251))
- **Frozen source SHAs:** recorded in `docs/consolidation/SOURCES.md`; newer donor tips are tracked in `LEDGER.md`.

## Follow-up packaging

The manifest now requires 16 packages and checks the complete archive set,
target architecture, sizes and hashes. On amd64 the compositor package went
from 9,221,856 to 5,478,136 bytes, including Agent Desktop. Count the forked
toolkit separately: it replaces the distribution toolkit, not an additional
private copy in the compositor. The Store was 198,246 bytes and Hi-Fi
406,332 bytes before shared libraries. Recompressing the old filesystem
with zstd and 256 KiB blocks reduced 821,653,504 bytes to 797,245,440.
That comparison isolates compression; it is **not** the size of a new ISO.

On a copy of the guest firmware tree, Zstd saved 96 MiB of installed storage
and the decompressed files matched the originals. The image hook requires
transparent Zstd firmware support in every installed kernel and skips aliases,
small files and blobs that do not shrink. This is not a net image-size claim:
the image now includes Mesa Vulkan for Notes and Flatpak for the Store.

The first local amd64 rebuild (256 KiB blocks) installed in 1,994 MiB and
reached a serial login on OVMF. The follow-up uses 512 KiB SquashFS blocks
and shares duplicate copyright and Intel microcode files without dropping
paths. The latter saved 12.7 MiB in the build tree; expanding the firmware
allowlist to wireless, accelerator and sensor blobs saved a further 8 MiB.
All 2,069 regular files in the test firmware and documentation trees matched
their original SHA-256 after transparent or manual decompression.

For repeat Debian builds, set `NEXILOOP_CARGO_CACHE` to an absolute path
outside the build directory, e.g. `/var/cache/nexiloop/cargo-targets`.
`os/nexiloop/build-debs.sh` still refreshes the source and package staging
area but reuses compiled crates per architecture and package. Use a separate
cache per trusted toolchain. For Skia, configure the toolkit with
`-DCMAKE_CXX_COMPILER_LAUNCHER=ccache`. Neither cache is required.

## Verified Single-SHA Artifacts (`bdccd2971`)

| Artifact | Size | SHA-256 / Artifact ID |
|---|---|---|
| `nexiloopOS-1.0-debian13-amd64.iso` | `929,038,336` bytes (`929 MB`) | `eb11475d912d47fbf4f3512012816ea528c597b6936a9f4f87d7d7ef509b2956` (ID `15808642447`) |
| `nexiloopOS-1.0-debian13-arm64.iso` | `875,991,897` bytes (`876 MB`) | Artifact ID `15809745624` |
| `nexiloopOS-debs-amd64-bdccd297...` | `52,810,229` bytes (`52.8 MB`) | Artifact ID `15808177360` |
| `nexiloopOS-debs-arm64-bdccd297...` | `48,979,289` bytes (`49.0 MB`) | Artifact ID `15808024872` |
| `nexiloopOS-verify-bdccd297...` | `2,356` bytes | `fast_install_copy_s=1.54`, `installed_rootfs_mb=1973` (ID `15809401384`) |

## Required Local `.deb` Packages Built & Verified (`11/11` per arch)

1. `nexiloop-branding` (`os/nexiloop/branding`) — `10,384,160` bytes
2. `nexiloop-compositor` (`os/cutefish/compositor`) — `9,004,270` bytes
3. `nexiloop-filemanager` (`os/cutefish/filemanager`) — `1,282,368` bytes
4. `nexiloop-settingsd` (`os/nexiloop/settingsd`) — `843,948` bytes
5. `cupertino-settings` (`third-party/cupertino`) — `12,411,764` bytes
6. `nexiloop-terminal` (`apps/terminal`) — `14,275,156` bytes
7. `nexiloop-notes` (`apps/nexiloop-notes` — **required**, build failure fails CI) — `3,470,788` bytes
8. `nexiloop-hifi` (`os/nexiloop/hifi`) — 384 KB packed, 1,028 KB installed (replaces `nexiloop-ask`)
9. `nexiloop-setup-assistant` (`ci/pack-setup-assistant.sh`) — `269,992` bytes
10. `nexiloop-macapps` (`os/nexiloop/macapps`) — `339,432` bytes
11. `nexiloop-winapps` (`os/nexiloop/winapps`) — `416,432` bytes

(`cutefish-computer-use` is installed from the pinned Cutefish Trixie apt repository in `os/nexiloop/iso/package-lists/nexiloop.list.chroot`.)
