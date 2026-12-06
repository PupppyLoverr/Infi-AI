# nL Intelligence — Master Implementation Plan (nexiloopOS)

Single source of truth for implementing **nL Intelligence** and **nL Canvas** as an optional, local-first, native AI intelligence layer for nexiloopOS (Debian 13 + Cutefish).

## Hard Non-Negotiable Constraints

1. **Core Add-on Package Size:** `nexiloop-intelligence` `.deb` installed footprint **strictly < 50 MB** (target: ~10–25 MB). Never bundle LLM/STT/TTS model weights inside the `.deb`; store weights separately under `~/.local/share/nexiloop/intelligence/models/` and report all 5 footprint components independently.
2. **RAM Budget:**
   - Disabled: **0 MB** (systemd user unit stopped; zero background processes).
   - Enabled idle (no model loaded): **< 20–30 MB RSS** (target: ~6–12 MB).
   - Compositor notch collapsed: **~0 MB extra** (reuses `releaseText()`/`releasePictures()`).
   - Active model inference RAM measured separately; auto-unloads after idle timeout.
3. **Zero-Regression Notch Invariant:** Add nL Intelligence as an optional additive `intelligence` page + D-Bus bridge alongside Grok's existing `org.nexiloop.Island` methods. When disabled or uninstalled, Grok's notch runs 100% identically with zero dependency on `nl-intelligenced`.
4. **Offline-First & Local-First:** Core assistant, instant Canvases, saved Canvases, memory, capability broker, and local GGUF/Ollama/STT/TTS work **100% offline** (verified by network-blocked test). No telemetry, no mandatory cloud API.
5. **Universal Harness Bridge (Modified Option A):**
   - Auto-uses **Local models** (`llama.cpp` / `llama-server` / `ollama` / `lmstudio` / local `.gguf`) when installed.
   - Otherwise auto-uses **any installed harness** (`claude`, `codex`, `opencode`, `aider`, `goose`, custom MCP) with an opt-in Settings toggle and clear online/local badge.
   - **Zeron-inspired Model & Harness Picker UI:** segmented harness pill bar showing only installed harnesses, mid-task handoff banner (`Your next message continues this task with <Harness>`), model list with capability subtitles, and per-model inline **Context Window** pills (RAM-bounded locally), **Reasoning Effort** pills (`Off`/`Low`/`Medium`/`High`/`Max`), and live RAM/quant readout.
6. **Adaptive Morph `nL Canvas` (`nl.canvas.v1`):**
   - Strictly validated declarative JSON schema — zero arbitrary code or shell execution.
   - Shared notch visual system (`island_kit.h`: `tok::*`, `squircle()`, `ringArc()`, Inter tabular figures, Solar icons, Black/Liquid Glass/Acrylic materials).
   - Compact Canvases render inside the notch; wide/deep Canvases expand cleanly and detach/pin into a native `nl-canvas` floating window (zero browser engine) with Save, Rename, Version History, Rollback, Export JSON, and Pin as `.desktop` App (reopens offline with 0 LLM calls).
   - Full interactive component catalog: `stack`, `grid`, `split`, `card`, `tabs`, `accordion`, `divider`, `heading`, `text`, `metric`, `ring_gauge`, `progress_bar`, `chart`, `table`, `list`, `badge`, `code_block`, `diff_view`, `image_preview`, `button`, `toggle`, `slider`, `stepper`, `segmented_control`, `text_input`, `search_bar`, `select`, `checkbox`, `confirm_panel`.
   - Explicit `LIVE` vs `AI` provenance badges; loading, empty, error, cancelled, and success states.
7. **Security & Capability Broker:**
   - Rust policy engine (`ReadOnly`, `ReversibleWrite`, `PrivilegedConfirm`) enforced independently of model output.
   - Untrusted file/terminal output tagged as data (prompt-injection guard).
   - Destructive/privileged actions gated by Grok's click-only notch approval.
   - Atomic **Time-Travel Undo** log for reversible settings/file changes.
   - Heavy/risky multi-step tasks delegate cleanly to `nexiloop-agent-desktop` (`bwrap` + nested Weston).
8. **Hardware-Smart Setup & Cupertino Settings:**
   - First-run Setup Assistant page (disabled by default): *Enable nL Intelligence* / *Set up later* / *Keep disabled*, auto-detected harnesses, optional 1-click hardware-matched packs (Lite 1.5B, Balanced 3B, Offline Voice: Whisper tiny + Piper) with exact sizes, progress/cancel/retry, and Skip.
   - Cupertino Settings `nL Intelligence` pane: master switch (stops daemon -> 0 MB), runtime/model/RAM status, harness & model picker, provisioning, categorized memory controls, permissions & audit log, voice settings, saved Canvases, diagnostics, clear data, uninstall.

## Execution Stages

- **Stage 1 — Foundation, Workspace & Packaging:** Create `os/nexiloop/intelligence` Rust crate (`nl-intelligenced` + `nl-intel` CLI + `nl-canvas` native workspace), D-Bus `org.nexiloop.Intelligence`, systemd user unit, Debian packaging (`nexiloop-intelligence`), `<50 MB` size gate.
- **Stage 2 — Universal Harness Bridge & Hardware Probe:** Auto-discovery (`llama.cpp`, `ollama`, `lmstudio`, local `.gguf`, `claude`, `codex`, `opencode`, `aider`, `goose`), streaming, cancellation, effort & context-window config, mid-task handoff, hardware RAM/CPU/GPU advisor.
- **Stage 3 — nL Canvas Schema, Validator, Instant Canvases & Detached App:** `nl.canvas.v1` JSON schema + strict validator (rejects malformed/malicious specs), deterministic <15 ms zero-model Canvases (System Cockpit, Storage Analyzer, Git Diff, Appearance/Audio Tuner, Process Monitor), native GTK4/wl-glass `nl-canvas` workspace with full interactive widgets + Save/Rename/Version/Rollback/Export/Pin as App.
- **Stage 4 — Capability Broker, Live OS Tools, Agent Desktop Handoff & Atomic Undo:** Read-only diagnostics, Git status/diff, approved file search, reversible `settingsd`/PipeWire bindings, Agent Desktop delegation, click-only approval flow, atomic Undo Task.
- **Stage 5 — Categorized SQLite WAL Memory & Optional Local Voice:** 5-category SQLite WAL store (preferences, project context, task history, reference docs, saved Canvases) with search/edit/delete/export/retention; optional push-to-talk PipeWire `pw-record` + `whisper.cpp` STT + `piper`/`espeak-ng` TTS + model/voice downloader (progress/cancel/retry).
- **Stage 6 — Notch Integration (Zeron Picker + 9 States + Inline Canvas):** Additive `intelligence` page in `os/cutefish/compositor/src/shell/island/` using `island_kit.h`, 9 visual states, Zeron-style Harness+Model picker (context/effort pills), inline interactive `nl.canvas.v1` Skia renderer, drag-and-drop Shelf hook, zero-regression when disabled.
- **Stage 7 — Setup Assistant & Cupertino Settings Integration:** Native disabled-by-default Setup page with Hardware-Smart Presets + Cupertino Settings `nL Intelligence` pane wired to `org.nexiloop.Intelligence` and systemd user unit.
- **Stage 8 — Automated Verification, Warm CI Build & Live KVM Screenshots:** Unit + integration + offline network-blocked + security/malformed-Canvas + size/RAM tests, warm CI `.deb` + ISO build, live 1920×1080 KVM screenshots of every new surface, and full implementation & footprint report (`docs/consolidation/NL-INTELLIGENCE-REPORT.md`).
