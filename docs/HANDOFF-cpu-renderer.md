# Handoff: compositor CPU renderer (task #73), as of this commit

Repo: PupppyLoverr/Infi-AI, branch `claude-consolidation-rewrite-branches`. Work is in `os/cutefish/compositor`.

## Standing rules (keep)
- Fully implement, no stubs. No model names or emails in commits/code. No Apple/Microsoft/pearOS assets.
- Never force-push. Don't touch `main` or `Claude-consolidation-branch`. Melbourne time. No phone notifications.
- Before each push: `bash tools/ci/notch-freeze.sh`; `git fetch origin claude-consolidation-rewrite-branches && git merge --no-edit FETCH_HEAD`; `git push -u origin claude-consolidation-rewrite-branches` (retry with backoff).
- Do NOT disable WebKit's bubblewrap sandbox or run containers with seccomp/apparmor unconfined (classifier denied both). Live-page memory measurement needs a sandbox-capable environment (the VM probe, or the user's permission); tell the user at the end.
- nxb apt proxy is stale: download on host, then `docker cp`.

## Build / test (container `nxb`, debian trixie, repo at /work)
- If docker is down: start `dockerd` in background, then `docker start nxb`.
- Build: `docker exec nxb bash -c 'cd /build/compositor && ninja'`
- Tests run directly (ctest needs user namespaces, unavailable): `LIBGL_ALWAYS_SOFTWARE=1 EGL_PLATFORM=surfaceless XDG_RUNTIME_DIR=/tmp/xdg ./tests/<name>` in /build/compositor.
- Passing: cpu_renderer_test (16), drm_cpu_target_test (6), drm_output_cpu_test (5), drm_selection_test (23), drm_output_test (60).
- ~29 other test binaries fail only because the container lacks D-Bus/icons/fonts/X11 (not from these changes; a full-sweep comparison was started but not finished).

## Done
- `CpuRenderer` (src/render/cpu_*.{h,cpp}): matches the GL renderer pixel for pixel within 2-4 levels (fills, textures, mipmaps, cross-fade, nested passes, shadows, blur, glass), incl. llvmpipe's fill rule on exact edges. Pushed earlier (commit "CPU renderer that matches the GL renderer").
- Since that push (UNCOMMITTED before this handoff commit, now included):
  - `DrmCpuTarget` (src/backend/drm/drm_cpu_target.*): one system-memory shadow + ring of <=3 dumb buffers, copies only damaged rows (never reads dumb memory).
  - `DrmOutput` takes `OutputRenderer`/`RenderTarget`; `init(OutputRenderer*)` dispatches to GBM (GL) or dumb (CPU) path; new `AcquireFrom` hook.
  - `DrmBackend`: renderer chosen by hardware (`chooseRenderer` in drm_selection: no render node, virtio-gpu without 3D => CPU); `CUTEFISH_RENDERER=gl|cpu|auto`; no GBM on the CPU path; auto falls back to CPU if GL is a software rasterizer or unavailable.
  - `compositor_shell`: linux-dmabuf only when the renderer has a DMA-BUF device; memoryStats prints cpu textures / render buffers / scanout buffers.
  - Toolkit panels already fall back to CPU upload when the renderer's textures aren't GL.

## Next steps
1. Finish the full test sweep and confirm the failing set is only environmental.
2. Run an ISO/VM measurement in CI (idle system RAM, compositor RSS with the CPU renderer; earlier: compositor 255 MB of 433 MB total under llvmpipe; goal idle <200 MB, 10 apps <1 GB).
3. Update `docs/CONSOLIDATION.md` (CPU renderer, CUTEFISH_RENDERER, Hi-Fi hardware-acceleration note).
4. Continue #71: Hi-Fi budgets (package <50 MB; 5 tabs/1 active <100 MB PSS - infeasible so far with WebKit's 3 processes: 162 MB WebProc, 240 MB total; 5 light tabs all live <250 MB, measured 276 MB).
5. Remaining H2-H5 Hi-Fi items per the task list (rename to hi-fi with nexiloop-ask alias, safeguards, agent spaces).
6. Tell the user about sandbox denials and that the one-active-tab gate may be infeasible.

## Note
`ci/vm/notch-gates-vm.sh` is notch-frozen (tools/ci/notch-freeze.sh); its memory-probe regex must NOT be edited. The new `cpu ...` memoryStats lines need a separate, non-frozen probe if they are to appear in CI reports.
