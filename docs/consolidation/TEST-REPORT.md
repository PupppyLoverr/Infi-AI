# Consolidation Test Report

Branch: `consolidation/nexiloop-debian-cutefish`
Base: `grok-master-rewrite@f8e74b32`

## Verified Locally (Passed)

| Check | Command | Result |
|---|---|---|
| Grok notch untouched invariant | `git diff f8e74b32 -- os/cutefish/compositor/src/shell/island os/nexiloop/island \| wc -l` | **PASS** (`0` lines changed) |
| GPUI Notes build & unit tests | `cd apps/nexiloop-notes && cargo test --locked` | **PASS** (`2 passed, 0 failed`) |
| `os/nexiloop` Rust workspace (`compat-core`, `macapps`, `settingsd`, `winapps`, `wl-glass`) | `cd os/nexiloop && cargo test --locked --workspace` | **PASS** (`31 passed, 0 failed`, `0 warnings`) |
| Shell script static analysis | `shellcheck -S warning os/nexiloop/build-debs.sh os/nexiloop/iso/build.sh os/nexiloop/iso/install-to-disk.sh os/nexiloop/iso/hooks/*.hook.chroot os/nexiloop/branding/bin/nexiloop-open-terminal os/nexiloop/agent-desktop/test-isolation.sh` | **PASS** (`0 warnings`) |
| Agent Desktop isolation & safe `Exec=` launcher | `os/nexiloop/agent-desktop/test-isolation.sh` | **PASS** (verified no `eval`, shell metacharacters preserved literally, `bwrap`+`weston`, opt-in only) |
| Duplicate `.deb` / `.desktop` check | `find ... -name control` & `find ... -name '*.desktop'` | **PASS** (`0` duplicates) |

## Not Yet Verified Locally (Requires CI / Debian Trixie / GPU VM)

These checks are wired into `.github/workflows/debs.yml` and `.github/workflows/debian.yml` and must pass in CI before merging or retiring legacy Arch directories:

- Full C++20/Skia compositor & Cutefish CTest suite (`os/cutefish/compositor`, `os/cutefish/filemanager`) inside Debian Trixie container.
- Single-SHA `amd64` and `arm64` `.deb` + live ISO build (`live-build` not installed on this Ubuntu host).
- `amd64` BIOS + OVMF UEFI disposable-disk install/reboot verification (`os/nexiloop/iso/install-to-disk.sh`).
- Installed disk size measurement ≤2.00 GB decimal after `apt update`.
- GPU-backed VM measurements for Masterplan §9 budgets (150–200 MB idle PSS at 60 s, <1 GB 10-app PSS, ≤20 s image copy, ≤45 s CI visible Setup/login) and fresh live §6 screenshots with client app pixels.
