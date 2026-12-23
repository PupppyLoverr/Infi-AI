# Engineering inventory

## Target repository before the run

`PupppyLoverr/test` was a pnpm + Electron monorepo for Vellum:

- `apps/desktop`: Electron shell and renderer for a local-first design canvas
- `packages/core`, `schema`, `canvas`, `export`, `ui`, `mcp`: document/model/render/export/MCP packages
- `tests/unit`, `tests/e2e`: Vitest and Playwright coverage
- package manager: pnpm 9.15.9
- baseline branch: `main`, clean at session start

## Existing ecosystem repository inspected

`PupppyLoverr/Infi-AI` was inspected locally without modification. It contains the Solyra/NexiloopOS desktop work: Fedora bootc/niri direction, Rust shell panel, zgx apps, agent runtime pieces, web shell, QEMU drive tests, experimental branches, design language, and third-party notices.

Strong reusable inputs were principles and protocols, not Android-transplantable implementation code.

## Toolchain inventory in this VM

| Tool/resource | Observed value |
|---|---|
| OS | Ubuntu Linux x86_64 |
| Node | v20.20.2 |
| pnpm | 9.15.9 |
| CPU | 8 cores |
| RAM | 31 GiB |
| Free disk | 98 GiB |
| Java | present (`/usr/bin/java`) |
| Android SDK/emulator/adb | not installed/found |
| Chrome | `/home/ubuntu/.local/bin/google-chrome` |

## Baseline validation

- Existing dependencies were present in `node_modules`.
- `pnpm install --prefer-offline` completed after adding the NexiOS workspace package.
- No baseline test run was taken before implementation; final test state is recorded in `TESTING.md`.

## Added workspace

- `apps/nexios`: independent Vite/React prototype package.
- `tests/unit/nexios`: unit tests for pure logic.
- `artifacts/nexios`: screenshot evidence.
- Root documentation files and `docs/nexios/adr`.

## Known risks

- Repository identity currently mixes Vellum design-tool packages with NexiOS prototype. Long-term, NexiOS should move to a dedicated repository or clearly separated product workspace.
- Browser localStorage persistence is suitable for prototype settings/messages only.
- No Android SDK/AOSP checkout exists in the VM.
