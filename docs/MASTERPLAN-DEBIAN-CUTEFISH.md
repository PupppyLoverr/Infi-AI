# nexiloopOS on Debian 13 + Cutefish: final one-shot master implementation plan

Status: **active implementation** (30 Nov 2026, Melbourne).  
Work branch: `antigravity/nexiloop-debian-cutefish`, cut from `Claude-consolidation-branch` @ `976a2e95` (which builds directly on `antigravity-masterplan-implementation` @ `3c180805`).  
`Claude-consolidation-branch`, `antigravity-masterplan-implementation`, and `main` remain frozen and untouched.

**In one paragraph.** nexiloopOS becomes a Debian 13 (trixie) distribution whose base stack **is the
Cutefish stack, kept whole**: Debian packaging and live-build, C++20 + Skia through `cutefish-toolkit`,
`cutefish-compositor` (compositor, window manager and the whole shell in one process), `cutefish-core`,
`cutefish-dm`, `cutefish-framework`, Cutefish's private Wayland protocols, its APT layout and its apps.
We change that stack only where a nexiloop feature needs it, and add what it lacks. Three things are
deliberately ours and stay in Rust: **nexiloop Terminal (Rust + zgx + Luau)**, **Cupertino Settings
(Rust, CupertinoKit)** and the **agent tools (Rust MCP)**. On top come the Mac layer (Darling, Reef-ready),
the Windows layer (Wine/DXVK/VKD3D-Proton/umu-Proton), and universal cross-device targets (`amd64` ISO,
`arm64` ISO, ready-to-boot `.utm` Apple Silicon / iPad / iPhone bundle, and `nexiloop-remote` touch-first
HTML5/PWA companion for any device with a browser).

---

## 1. Universal Device Support Matrix

| Target Device / Host | Architecture | Delivery & Boot Path | Notes |
|---|---|---|---|
| **x86_64 PCs, Laptops, Intel Macs (Bare Metal)** | `amd64` | `nexiloopOS-1.0-debian13-amd64.iso` (UEFI + BIOS hybrid) | Live desktop + fast `cutefish-installer` (≤ 20 s image-copy mode) |
| **ARM64 Laptops, SBCs, Servers, Bare Metal** | `arm64` | `nexiloopOS-1.0-debian13-arm64.iso` (UEFI) | Native Debian 13 trixie arm64 + Cutefish Skia/GLES2 |
| **macOS (Apple Silicon M1–M4+)** | `arm64` | `nexiloopOS-1.0-debian13-arm64.utm.zip` (UTM / Apple Virtualization.framework) or `arm64.iso` | Hardware-accelerated virtio-gpu (`virgl`), 1-click import into UTM |
| **macOS (Intel)** | `amd64` | `nexiloopOS-1.0-debian13-amd64.iso` / `.qcow2` | UTM / QEMU / VMware Fusion / VirtualBox |
| **Windows (x64 & Windows-on-ARM)** | `amd64` / `arm64` | ISO + `.qcow2` (QEMU/Hyper-V/VirtualBox/VMware) + WSL2 / `nexiloop-remote` browser client | Zero-install web client or full VM |
| **Linux (x86_64 & ARM64)** | `amd64` / `arm64` | Bare metal ISO or KVM/QEMU (`virtio-vga-gl`) | Full virgl GPU acceleration |
| **iPad & iPhone (iPadOS / iOS)** | `arm64` + Browser PWA | (1) `nexiloopOS-1.0-debian13-arm64.utm.zip` imported directly in **UTM / UTM SE** (App Store, zero jailbreak); (2) **`nexiloop-remote`** touch-first HTML5/PWA desktop over LAN/Tailscale (`http://<host>:6080`) with pinch-zoom, trackpad/direct-touch toggle, virtual `⌘/Ctrl/Alt/Esc/Tab` toolbar, and QR pairing | Stock Apple devices lock bare-metal bootloaders; UTM SE + touch PWA deliver genuine full desktop access on every iPhone and iPad |
| **Android, Chromebook, Any Browser** | Universal | **`nexiloop-remote`** responsive touch/keyboard PWA | Works on any modern mobile or desktop browser |

---

## 2. Stack: Cutefish's, kept whole, changed only where needed

### 2.1 Kept Whole from Cutefish

- **OS Base:** Debian 13 (`trixie`), `amd64` + `arm64`; live-build ISO profile trimmed for the `≤ 2 GB` budget.
- **Language & Rendering:** C++20, CMake + Ninja, Skia (GPU backend on EGL/GLES2), HarfBuzz, FreeType.
- **Core Stack (`os/cutefish/`):** `toolkit`, `compositor` (WM + renderer + blur + shell + lock + overview + switcher in one process), `core`, `dm`, `framework`, `filemanager`, `installer`, `computer-use`, `terminal`, `plymouth-theme`, `xdg-desktop-portal-cutefish`, `qt-plugins`, `text-editor`, `preview`, `video-player`, `calendar`, `calculator`, `clock`, `disk-utility`, `system-monitor`, `packaging`.
- **Glass Protocol:** `cutefish_surface_blur_v1` (plain Acrylic blur + physical refractive Liquid Glass lens + custom shape outlines).

### 2.2 Deliberate nexiloopOS Extensions & Rust Components

| # | Component | Stack | Role |
|---|---|---|---|
| X1 | **nexiloop Terminal** (`apps/terminal`) | Rust + zgx (`3218e80e`) + Luau | Default terminal (tabs, split panes, command panel, Agents sidebar, OpenCode ready) + `nexiloop-wl-glass`; Cutefish Terminal ships as **"Terminal (Basic)"** |
| X2 | **Cupertino Settings** (`third-party/cupertino`) + **`nexiloop-settingsd`** (`os/nexiloop/settingsd`) | Rust | 16+ panes (plus Mac Apps, Windows Apps, Default Apps) driving Cutefish's real `shell.conf` + `org.cutefish.Services` + `look.json`; Cutefish Settings kept as fallback |
| X3 | **Agent Tools** (`os/cutefish/computer-use`) | Rust MCP | Live look schema/get/set, approval-gated hide/show + critical-element refusal, Forest/custom skins, declarative Skia decoration scenes, undo, `ask_user`, isolated nested Agent Desktop + OpenCode pre-wired |
| X4 | **Mac Layer** (`os/nexiloop/macapps`) | Darling (GPL-3) + swappable Reef-ready backend | `.dmg` read-only mount + `.app` copy to `~/Applications (Mac)` + `.icns`/`Info.plist` Launchpad entry + `.pkg` installer + 3-outcome classifier (runs / official Linux build / clear reason + report link) |
| X5 | **Windows Layer** (`os/nexiloop/winapps`) | Wine + DXVK + VKD3D-Proton + umu/Proton | Per-app sandboxed prefixes, `.exe`/`.msi` handler, `.ico` extraction via `icoutils`, runtime recipes, Steam/Proton integration, 3-outcome classifier |
| X6 | **Shell & WM Modules** (`os/cutefish/compositor`, `os/cutefish/toolkit`) | C++20 + Skia | Liquid Glass tokens (`Normal`/`Acrylic`/`Glass` + per-surface overrides), Notch / Dynamic Island (lazy views, Priority-5 approvals), Spotlight capsule, Stage Manager, Snap Layouts, Split View, Lock layouts (Depth/Lyrics/Playing Next/Classic/Editorial/Glance), Desktop widgets, Declarative Skia decoration scenes, Screen corners |
| X7 | **Fast Installer Mode** (`os/cutefish/installer`) | C++20 | `≤ 20 s` zstd/parallel squashfs image-copy mode, image-file targets, first-boot Setup marker |
| X8 | **Original Art, Branding & Setup** (`os/nexiloop/branding`, `os/nexiloop/setup`) | C++20/Skia + SVG/PNG | 19 rotating greetings, pixel `nL` Plymouth splash, original icon theme, 4K wallpapers, 16-page Setup Assistant reusing `solyra-setup-apply` |
| X9 | **Universal Device Access** (`os/nexiloop/remote`, `os/nexiloop/utm`) | Wayland remote bridge + Touch HTML5/PWA + UTM bundle builder | Seamless desktop access from iPhone, iPad, macOS, Windows, Android, Chromebook, and Linux |

---

## 3. Repository Layout

```text
os/
  cutefish/            21 pinned Cutefish upstream imports + UPSTREAM.md
  nexiloop/
    apt/               local Debian 13 APT repo builder & pin preferences
    ask-browser/       Ask browser wrapper on cutefish-webkit (WPE WebKit)
    branding/          os-release, 19 greetings, pixel nL Plymouth, wallpapers, original icons
    iso/               Debian 13 amd64 + arm64 live-build overlay, probe, UTM bundle builder
    macapps/           Darling + Reef-ready backend interface, .dmg/.app/.pkg handler, catalogue
    remote/            nexiloop-remote touch-first HTML5/PWA companion for iPhone/iPad/any browser
    settingsd/         Rust Cupertino <-> Cutefish config & D-Bus bridge (16+ panes)
    setup/             C++20 + cutefish-toolkit 16-page Setup Assistant
    winapps/           Wine/DXVK/VKD3D-Proton/umu-Proton handler, prefixes, recipes, catalogue
    wl-glass/          Rust Wayland client crate for cutefish_surface_blur_v1 & window hints
apps/terminal/         nexiloop Terminal (Rust + zgx + Luau), integrated with nexiloop-wl-glass
third-party/cupertino/ Cupertino Settings (Rust), integrated with nexiloop-wl-glass & settingsd
ci/                    Debian 13 build container, package matrix, VM probe & report tooling
```

---

## 4. Implementation Gates & Budgets

| Metric | Budget |
|---|---|
| Idle RAM: compositor + shell + session daemons (PSS, 60 s after login, GPU VM) | `150–200 MB` |
| Whole session with 10 apps open | `< 1 GB` |
| ISO and installed size | `≤ 2 GB` |
| Install time (fast image-copy mode) | `≤ 20 s` |
| Boot to Setup / login (CI VM) | `≤ 45 s` (real NVMe `≤ 5 s` target) |
