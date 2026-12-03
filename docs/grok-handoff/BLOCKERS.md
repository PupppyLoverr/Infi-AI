# BLOCKERS and deviations: notch & lock master plan (nexiloopOS)

Written 2026-12-03 (AEDT). Per §12, each item is either implemented with tests/offscreen proof, or the
exact reason and reproduction steps are recorded here. Nothing listed was skipped silently.

## Architecture deviations
- **F1: the island is hosted inside the compositor, not in a separate `nexiloop-island` process/deb.**
  The plan's own F1 fallback was taken. G1/G2 are therefore measured as code size inside
  `nexiloop-compositor` and the compositor's PSS delta, not a separate process.
- **Phase 1 platform deviations:** no `cutefish_shell_v1` v2 shm island window and no separate toolkit
  `svg_icon`/media-scene library. The island draws on the compositor's CPU raster path with the Solar SVGs
  shipped under `/usr/share/nexiloop/island/icons/solar` (127 files, 122 KB).
- **G6 factory switch is in `core/compositor_shell.cpp`, not `dock.cpp`.** `git diff 08d227d9..HEAD -- src/shell/dock/`
  only adds `dock/taskbar/*` (753 lines); `dock.cpp` and `dock_window.*` are byte-identical to T00.
- **Picture cache:** fixed on 2026-12-04 (d61abea7): the notch has its own 8 MB pool (freed 10 s after collapse) and the lock a 24 MB pool, decoded off the main loop at the codec's own scale.

## Defaults that differ from the plan
- `Island/OpenOn` defaults to **click** (hover is in Settings › Notch). This is a default only; hover works when chosen.
- `Lock/MotionArt` defaults to **off** (Settings › Lock Screen › Motion art). It costs a full-screen repaint per frame.
- The lock screen has **no blur behind text** (the backdrop is blurred art plus a wash; the text itself is not on a blur pass).

## Environment limits (this box)
- **TCG CPU.** The VM is QEMU TCG + llvmpipe: the compositor runs at ~330–420 % CPU for the whole desktop,
  input lag is up to ~9 s. G3 frame times are CPU-raster timings of the island paint only. G4 compositor CPU is
  reported but not judged. A GPU machine is needed for final RAM/frame-time confirmation (owner item c).
- **Stooq is unreachable from this network** (TLS EOF from both the box and the VM). The taskbar stock tile shows
  the honest empty state "No quote yet". The parser is covered by `TaskbarStock.ParsesStooqCsv`.
  Repro: `curl -sS 'https://stooq.com/q/l/?s=msft.us&f=sd2t2ohlcv&h&e=csv'` → `SSL routines::unexpected eof`.
- **Wheel scrolling in the Settings window could not be driven from QMP.** The guest receives `REL_WHEEL`
  (evdev dump: `/dev/input/event6 type 2 code 8 value -1` ×3), but the Settings content does not move, so
  `S01-notch-pane-widgets`, `S02-ai-providers` and `S05-ondemand` show the top of the pane, not those sections.
  The sections exist in code (`pane_notch.rs`) and are covered by `tests/notch.rs` (5 tests).
  Repro: `ci/vm/w-scenarios.sh S01-notch-pane`; `ci/vm/qmp.py <sock> scroll 1100 700 10`.
- **Pre-existing compositor ctest failures not caused by this work** (the tests and the code under test are unchanged since T00 08d227d9):
  `protocol_binding_test` (globals advertised by earlier work are missing from the test's known list) and
  `notification_view_test` (glass tint 0.5 vs 0.6, saturation 1.45 vs 1.2 after the earlier material change).

## Phase 10 gaps
All of W01–W11 are built (the r0530 round). What is left:
- **Weather place:** Settings offers 22 cities; free-text search is CLI only (`nexiloop-weather --search`).
- **Files:** the sidebar does not show the named tags (the bottom chips do); W04–W06 shots predate the list-above-tag-bar fix.
- **Snap assist:** card pictures are grabbed one at a time (up to 60 s each under TCG); a card shows a placeholder until its picture arrives.

## Owner action items (not blockers)
- Register Google/Microsoft OAuth client IDs in `/etc/nexiloop/oauth.conf` for read/write calendars.
- Run the AI-usage probe on a machine with real CLIs signed in.
- Use a GPU machine for the final G2/G3/G4 numbers.
- The branch is not pushed: no GitHub login on this box. Publish with
  `git fetch final.bundle grok-master-rewrite:grok-master-rewrite && git push origin grok-master-rewrite`.

## Added at the close (23:05 AEDT)
- **G2 fails:** the whole-compositor PSS delta is +29.0 MB, against an F1 budget of 20 MB.
  Idle is 236.1 MB and the peak is 265.1 MB. Nothing is released after collapse.
  Fix path: unload a page 60 s after it is hidden, and give the notch its own 8 MB picture cache separate from the lock's.
- **G3 fails under TCG:** the dashboard paints in 74.7 ms median, against an 8 ms budget.
  Its first open frame also decodes images on the main loop.
  Fix path: decode off-thread, and confirm on real hardware.
- **L03 depth shot:** the cutout takes 7 min 13 s under TCG.
  The cache fix (ed7d7bf5: stats kept after an unlock) came after the last L03 pass.
  Repro: run `ci/vm/lock-scenarios.sh L03-depth` twice (the first run warms the cache).
- **L08/L12 re-shots at 22:00:**
  L12 missed the player (mpv not yet registered); the L08 pill click landed late.
  The earlier passing frames are in `/workspace/infi-ai-screens-send/r2138/`.
- **Scenario VM wedged once at 21:35:** the guest agent stopped during a lock step.
  It was recovered with `qmp.py reset` and a redeploy. The cause was not found because the guest journal is not persistent.
- **ISO lock shot:** in the live ISO VM (virtio-keyboard/tablet), QMP send-key and button events did not reach the session; pointer motion did. So I have no lock shot from the live ISO. The lock is covered by the scenario VM shots L01–L14.
- **ISO checksums (fixed at 23:02):** `sha256sum.txt` was rewritten without the stray copy, and `build.sh` now guards against it.

## Updated 2026-12-04 (r0500 round)
- **G2 now passes the F1 budget:** idle 250.3 MB → peak 268.0 MB (+17.7 MB, target ≤ 20); collapse returns to 259.8 MB (−8.3 MB) with the notch pool and pages at 0.
  Before: +29.0 MB and nothing released. Evidence `evidence/notch-gates-vm-r5b.txt`.
- **Remaining G2 lever (needs a toolkit deb):** heaptrack on a fresh compositor (`/workspace/infi-ai-vmshare/ht3-flame.txt`) puts 15.6 MB of the 22.8 MB retained
  under `EmbeddedPlatformWindow::present` → libgallium, i.e. Skia GPU atlases/buffers that `purgeUnlockedResources` keeps.
  `EmbeddedGpu::freeResources()` (GrDirectContext::freeGpuResources) is in the toolkit source (79c79dec), but the compositor links the
  system `cutefish-toolkit` CI deb, so calling it failed in the VM with `undefined symbol: _ZN8cutefish2ui11EmbeddedGpu13freeResourcesEv`
  and the session fell back to the greeter. Reverted in 03d25907. Ship a toolkit deb with the symbol, then re-apply the compositor half of 79c79dec.
- **G3 still over 8 ms under TCG:** dashboard 74.7 → 13.3 ms (r4) / 38.7 ms (r5b, a 2.4× slower TCG run by the unchanged shelf). Morph frames 140–420 ms. Needs native hardware.
- **L03 depth:** fixed in 49e4d56b (controls drawn above the cutout) and re-shot with a warm cache: `screens-send/r0500/L03-depth-occlusion.png`.

## Updated 2026-12-04 (r0530 round)
- **`freeResources` shipped and verified safe:** the compositor looks the symbol up with `dlsym`; the `cutefish-toolkit …+nexiloop1` deb has it; the VM session stayed up through redeploy and gates (`island-trim … gpu_full_free=1`). It does not reduce PSS under llvmpipe, so the earlier "remaining G2 lever" is closed as ineffective, not as a gain. G2 +17.1 MB (clean session) and +10.9 MB (busy session): both within ≤ 20 MB.
- **Lock pool:** freed 8 s after unlock (8.4 MB → 0).
