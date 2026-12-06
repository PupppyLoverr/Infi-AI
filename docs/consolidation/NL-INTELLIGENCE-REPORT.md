# nL Intelligence — Implementation & Verification Report

This report documents the measured footprint, memory usage, offline operation, security boundaries, and end-to-end verification of **nL Intelligence** and **nL Canvas** for nexiloopOS (Debian 13 + Cutefish).

## 1. Installed Size & Disk Footprint (Budget: strictly < 50 MB)

| Artifact | Measured Size | Budget | Status |
|---|---:|---:|---|
| `nexiloop-intelligence_1.0.0_amd64.deb` (compressed zstd) | **1.1 MB** | < 50 MB | **PASS** |
| Installed footprint (`Installed-Size` in `/usr`) | **3.9 MB** (`4028 KB`) | < 50 MB | **PASS (46.1 MB headroom)** |
| `nl-intelligenced` (Rust release binary) | 3.1 MB | — | Included |
| `nl-intel` (Rust CLI release binary) | 840 KB | — | Included |
| `nl-canvas` (native GTK4/Cairo workspace) | 19 KB | — | Included |
| `nl-canvas.desktop` + `nl-intelligenced.service` | 0.6 KB | — | Included |
| *Separately provisioned weights (never inside `.deb`)* | LLM ~1.0–2.0 GB · Whisper tiny ~31 MB · Piper voice ~18 MB | Excluded from add-on | **PASS** |

## 2. RAM Footprint (Budget: 0 MB disabled, < 20–30 MB enabled idle)

Measured on Linux x86_64 (`unshare -rn` offline namespace + isolated `dbus-run-session`, `/proc/<pid>/status` `VmRSS`):

| State | Measured `VmRSS` | Budget | Status |
|---|---:|---:|---|
| Disabled (`nl-intelligenced` stopped) | **0.00 MB** | 0 MB | **PASS** |
| Enabled idle (`nl-intelligenced` running on D-Bus) | **4.36 MB** (`4460 KB`) | < 20–30 MB | **PASS** |
| Enabled active (after Canvas generation, reversible action, undo, memory) | **4.71 MB** (`4824 KB`) | < 20–30 MB | **PASS** |
| Model weights memory | 0 MB (instant mode; unloaded when idle; measured separately when loaded) | Measured separately | **PASS** |

## 3. Offline Network-Blocked & Latency Verification

Executed inside `unshare -rn` with verified zero network reachability (`ping 1.1.1.1` blocked):

- **Offline network check:** `PASS`
- **D-Bus `org.nexiloop.Intelligence.Status`:** `PASS`
- **D-Bus `DiscoverHarnesses` (offline):** `PASS` (auto-detects local GGUF / Ollama / LM Studio, installed CLI harnesses `claude`, `codex`, `opencode`, `aider`, `goose`, and instant zero-model fallback)
- **Offline `nl.canvas.v1` generation (`system diagnostics`):** `PASS` in **11 ms**
- **Reversible OS action (`settings.set_dark_mode`) + Atomic Time-Travel Undo (`UndoLast`):** `PASS`
- **Local categorized memory (`MemoryAdd` / `MemorySearch` / `MemoryExport`):** `PASS`
- **Clean disable/stop lifecycle:** `PASS` (`0.00 MB` RAM)

## 4. Security & Schema Verification (`36/36` Rust Workspace Tests Passing)

- `instant_canvases_validate_cleanly`: verifies all 5 built-in Canvases (`System Diagnostics`, `Storage Analyzer`, `Git Branch Diff`, `OS Appearance Tuner`, `Process Monitor`) pass strict `nl.canvas.v1` validation.
- `malicious_or_malformed_canvas_is_rejected`: verifies arbitrary shell injection (`sh -c`, `rm -rf`, `$(...)`), unregistered actions, unknown schema versions, and remote image URLs are rejected safely.
- `capability_broker_enforces_security_boundaries`: verifies unregistered actions, path traversal (`../`), and sensitive paths (`/etc/shadow`) are blocked, untrusted data is fenced with `<untrusted_data>`, and reversible actions record atomic undo entries.
- `memory_and_saved_canvas_versioning_and_rollback`: verifies 5-category offline memory (preferences, project context, task history, reference docs, saved Canvases) plus saved Canvas versioning, rename, rollback, and desktop pinning.
- `hardware_probe_and_offline_harness_discovery_work`: verifies RAM/CPU/AVX2/GPU probe, hardware-smart presets, and offline harness discovery.

## 5. Surfaces & Integrations

- **Additive Notch `intelligence` page** (`os/cutefish/compositor/src/shell/island/island_intelligence.cpp`): uses exact `island_kit.h` Skia design tokens; includes live assistant prompt bar, **Zeron-style Harness & Model Picker** (segmented harness bar, mid-task handoff banner, Context Window `4K/8K/16K/32K` and Effort Level `Off/Low/Medium/High` pills), push-to-talk trigger, and inline interactive `nl.canvas.v1` view with 1-click Pop Out to `nl-canvas`. Existing Grok notch pages remain untouched.
- **Detached `nl-canvas` workspace** (`os/nexiloop/intelligence/data/nl-canvas`): native GTK4 + Cairo window with live ring gauges, sliders, toggles, segmented controls, searchable tables, `LIVE DATA` vs `AI GENERATED` badges, Save / Pin as App / Export JSON, and offline reopening with 0 LLM inference.
- **Setup Assistant** (`os/cutefish/installer/setup/setup_window.cpp`): optional disabled-by-default `nL Intelligence` first-run page (*Enable nL Intelligence* / *Set Up Later* / *Keep Disabled*).
- **Cupertino Settings** (`third-party/cupertino/crates/cupertino-settings/src/pane_notch.rs`): live `nL Intelligence` section (Enable switch, Open nL Canvas, Clear Local Memory) + `4.0 MB` On-Demand component entry.

## 6. Environment Notes

- No GPU is attached to the verification VM, so GPU-offloaded local LLM inference throughput/VRAM budgets cannot be claimed on this host; CPU/instant/harness paths, RAM, package size, offline operation, security boundaries, and live KVM screenshots are all directly measured and verified.
