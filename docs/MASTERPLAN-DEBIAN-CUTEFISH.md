# nexiloopOS on Debian 13 + Cutefish: final one-shot master implementation plan

Status: **final plan, ready to implement** (30 Nov 2026, Melbourne).
Work branch: `nexiloop-debian-cutefish`, cut from `Claude-consolidation-branch` @ `976a2e95`.
`Claude-consolidation-branch` stays frozen as the reference build (every current feature and screenshot);
`main` is not touched.

**In one paragraph.** nexiloopOS becomes a Debian 13 (trixie) distribution whose base stack **is the
Cutefish stack, kept whole**: Debian packaging and live-build, C++20 + Skia through cutefish-toolkit,
cutefish-compositor (compositor, window manager and the whole shell in one process), cutefish-core,
cutefish-dm, cutefish-framework, Cutefish's private Wayland protocols, its APT layout and its apps.
We change that stack only where a nexiloop feature needs it, and add what it lacks. Three things are
deliberately ours and stay in Rust: **nexiloop Terminal (Rust + zgx + Luau)**, **Cupertino Settings
(Rust, CupertinoKit)** and the **agent tools (Rust MCP)**. On top come the Mac layer (Darling, Reef-ready)
and the Windows layer (Wine/Proton). Because Quickshell and Hyprland cannot run on Cutefish's
compositor, **every surface we have today is rewritten**: the inventory in §6 lists each one, its
features and its parity gate.

---

## 1. Scope

Everything on `Claude-consolidation-branch` @ `976a2e95`, every feature and every surface, rebuilt on the Cutefish stack, plus Mac and Windows apps.

---

## 2. Stack: Cutefish's, kept whole, changed only where needed

### 2.1 What we keep exactly as Cutefish has it

| Layer | Cutefish component | We keep | Notes |
|---|---|---|---|
| OS base | Debian 13 trixie, amd64 + arm64 | yes | Debian stable security updates; no Arch left |
| Packaging | `packaging`: `debian/` per repo, `build.sh`, APT suites | yes | Our suites: `nexiloop trixie` and `trixie-nightly` |
| ISO | live-build profile from `packaging/iso` | yes | Package list trimmed for the 2 GB budget |
| Language | C++20, CMake + Ninja | yes | Same compiler flags; ccache in CI |
| Graphics | Skia (GPU backend on EGL/GLES), HarfBuzz, FreeType | yes | Skia pinned to Cutefish's revision |
| UI toolkit | `cutefish-toolkit` | yes (fork) | Liquid Glass tokens and new widgets added |
| Compositor + WM + renderer | `cutefish-compositor` (GBM/KMS, damage, planes, Xwayland) | yes (fork) | New WM features: Stage Manager, Snap, split view |
| Shell | menubar, dock, launchpad, controlcenter, notification, osd, screenshot, wallpaper, lock, overview/desks, switcher (all inside the compositor) | yes (fork) | Each restyled and extended to our feature set (§6) |
| Glass | `cutefish_surface_blur_v1` backdrop blur | yes | Our tint, rim and vibrancy on top |
| Protocols | private `cutefish_*` (shell, blur, hints, placement, status items, app menus, computer control) | yes | New ones added under `nexiloop_*` only when needed |
| Session | `cutefish-core`: session, appruntime (systemd scopes), services, polkit agent | yes (fork) | Memory limits per scope |
| Login | `cutefish-dm` | yes (fork) | Greetings, our sign-in layouts |
| Framework | `cutefish-framework` | yes | |
| Apps | Files, Terminal (libghostty-vt), Text Editor, Preview, Video Player, Calendar, Calculator, Clock, Disk Utility, System Monitor, WebKit (WPE), installer | yes | Files and installer extended; the rest restyled only through the toolkit |
| Agents | `cutefish-computer-use` (Rust MCP, consent, Stop) | yes (fork) | Our tools added (§6.15) |
| System services | systemd, PipeWire, NetworkManager, BlueZ, UPower, udisks2, Mesa | yes | |

### 2.2 Where we deviate (and why)

| # | Deviation | Stack | Why | How it fits Cutefish |
|---|---|---|---|---|
| X1 | **nexiloop Terminal** stays ours | **Rust + zgx** (wgpu, alacritty_terminal) + Luau UI scripts, pinned `zgx@3218e80e` | Agents sidebar, split panes, command panel, modes; your request | Standard xdg-shell client. A small Rust crate `nexiloop-wl-glass` asks for `cutefish_surface_blur_v1` and window hints on its surface so it gets the same glass. Cutefish Terminal ships beside it as **"Terminal (Basic)"** |
| X2 | **Cupertino Settings** replaces Cutefish Settings as the front end | Rust (CupertinoKit, GPL-3) | Your request | Same `nexiloop-wl-glass` crate; the `nexiloop-settingsd` bridge writes Cutefish's real config, so Cutefish stays the source of truth. Cutefish Settings is kept installed as a fallback |
| X3 | **Agent tools** | Rust, added to the `cutefish-computer-use` fork | Live restyling, approvals, Agent Desktop | Reuses its consent model and Stop button |
| X4 | **Mac layer** | **Cutefish's own**: Files opens `.dmg` images, `cutefish-services`' BundleRunner runs `.app` bundles and offers to install `cutefish-reef` from Cutefish's APT repository (`download.cutefish.org/reef`, added by `cutefish-desktop`) | Run `.dmg`/`.app` | Found while implementing (30 Nov): the Reef path is already in the stack. Darling stays only as a fallback where Reef is unavailable; CI probes the Reef repository every run |
| X5 | **Windows layer** `nexiloop-winapps` | Wine, DXVK, VKD3D-Proton, umu/Proton | Run `.exe`/`.msi` | Same appruntime handler pattern |
| X6 | **Notch / Dynamic Island, Stage Manager, Snap Layouts, split view, Spotlight capsule, greetings, Setup Assistant, decoration scenes** | C++20 + Skia, inside the compositor/toolkit forks | Cutefish has no equivalent | New shell modules written in Cutefish's own style and rules (`docs/design-rules.md`) |
| X7 | **Fast installer mode** | C++ in the installer fork | Our 18 s image copy | Added as a mode of `cutefish-installer` |
| X8 | **Our icon set and wallpapers** | SVG to PNG (original art) | No Apple or pearOS assets | Icon theme package |

Nothing else changes: if a feature can be built with Cutefish's existing pieces, it is.

### 2.3 Repository layout (monorepo on this branch)

GitHub access here is limited to `PupppyLoverr/Infi-AI`, so the forks live **inside this repo** as
`git subtree` imports. Each keeps its upstream history and an `UPSTREAM.md` with the pinned commit;
upstream fixes come in with `git subtree pull`, merged rather than rebased.

```
os/
  cutefish/            subtrees: toolkit, compositor, core, dm, framework, filemanager, terminal,
                       text-editor, preview, video-player, calendar, calculator, clock,
                       disk-utility, system-monitor, webkit, installer, computer-use, icons, packaging
  nexiloop/
    wl-glass/          Rust crate: blur + window hints for Rust clients (X1, X2)
    settingsd/         Rust bridge, retargeted to Cutefish config (X2)
    macapps/           Darling packaging + appruntime handler (X4)
    winapps/           Wine/Proton packaging + recipes (X5)
    branding/          os-release, Plymouth, wallpapers, icon theme, greetings
apps/terminal/         nexiloop Terminal (Rust + zgx), unchanged stack
third-party/cupertino/ Cupertino Settings (Rust)
ci/                    Debian build container, package matrix, VM scenario, report
```

The Arch/Hyprland/Quickshell tree (`shell/`, `iso/`) stays on this branch only until the new
surfaces pass their gates (§7, step 9), then it is deleted here. It lives on in `Claude-consolidation-branch`.

---

## 3. Decisions

| # | Decision |
|---|---|
| D1 | Base: Debian 13 trixie with the Cutefish stack, built from our in-repo forks into the nexiloop APT suites. |
| D2 | Forks as `git subtree` imports with pinned upstreams; changes as small, upstreamable commits; upstream merged weekly. |
| D3 | Compositor, shell, toolkit, session, dm, Files, Preview, Video Player, Calendar, Calculator, Clock, Disk Utility, System Monitor, WebKit, installer: **Cutefish's**, extended. |
| D4 | Settings: **Cupertino Settings** (Rust), via `nexiloop-settingsd` onto Cutefish config. |
| D5 | Terminals: **nexiloop Terminal (Rust + zgx) is the default** (Dock, ⌘T / Super+T, agents); **Cutefish Terminal ships as "Terminal (Basic)"** for quick use and recovery. Default Apps can swap them. |
| D6 | Finder: **Cutefish Files** with our additions (tags, Downloads stack, four views, sidebar, shelf drag-and-drop). Cupertino Files is dropped. |
| D7 | Glass: Cutefish's compositor blur everywhere; our Liquid Glass values (light bodies, 1.4 px bright rim, vibrancy) become toolkit theme tokens. Materials: Normal, Acrylic, Glass. |
| D8 | Mac apps: Cutefish's built-in path (Files for `.dmg`, BundleRunner + `cutefish-reef` for `.app`); Darling only as a fallback; every `.dmg` has one of three outcomes (§6.17). |
| D8b | Windows apps: Wine + DXVK + VKD3D-Proton + umu/Proton; same three outcomes. |
| D9 | Agents: our tools added to `cutefish-computer-use`. |
| D10 | Retire Arch, archiso, Hyprland, Quickshell/QML, Cupertino Files, `nexiloop-vpointer` once replacements pass their gates. |
| D11 | No Apple or pearOS artwork, fonts or code; SF Pro only if the user installs it (Inter is the default). |

---

## 4. Target architecture

```
┌────────────────────────────── nexiloopOS (Debian 13 trixie) ──────────────────────────────┐
│ Apps  C++/Skia (Cutefish): Files · Terminal (Basic) · Text Editor · Preview · Video ·      │
│                            Calendar · Calculator · Clock · Disk Utility · System Monitor   │
│       Rust (ours): nexiloop Terminal (zgx) · Cupertino Settings · Setup helper             │
│       Ask browser (WPE WebKit) · Mac apps (nexiloop-macapps) · Windows apps (winapps)     │
├────────────────────────────────────────────────────────────────────────────────────────────┤
│ nexiloop-compositor = cutefish-compositor fork (one process)                              │
│   WM · renderer · blur · Xwayland · lock · login hand-off · overview/desks · switcher     │
│   shell: menu bar · dock · launchpad · Control Center · notifications · OSD · screenshot  │
│   + nexiloop modules: notch/Dynamic Island · Spotlight capsule · Stage Manager · Snap/    │
│     split view · desktop widgets · lock layouts · decoration scenes · screen corners      │
├────────────────────────────────────────────────────────────────────────────────────────────┤
│ toolkit fork (Skia, Liquid Glass tokens) · cutefish-framework · cutefish-core (session,    │
│ appruntime, services, polkit) · dm fork (greetings) · settingsd · computer-use + tools    │
├────────────────────────────────────────────────────────────────────────────────────────────┤
│ Debian 13: systemd · PipeWire · NetworkManager · BlueZ · UPower · udisks2 · Mesa          │
└────────────────────────────────────────────────────────────────────────────────────────────┘
```

---

## 5. Component map (current → target)

| Area | Today (consolidation branch) | Target | Stack |
|---|---|---|---|
| Base / ISO | Arch, archiso, 1.76 GB ISO | Debian 13 live-build ISO ≤ 2 GB | Debian |
| Installer | `nexiloop-install` (17.7 s image copy) | `cutefish-installer` fork + fast mode | C++ |
| Compositor | Hyprland 0.57 | compositor fork | C++/Skia |
| Shell | Quickshell 0.3.2, 59 QML files | compositor shell modules | C++/Skia |
| Settings | Cupertino Settings + settingsd | same app, bridge retargeted | Rust |
| Files | Cupertino Files | Cutefish Files + additions | C++/Skia |
| Terminals | solyra-term (zgx) | nexiloop Terminal (zgx) + Cutefish Terminal (Basic) | Rust / C++ |
| Browser | Ask browser | Ask on WPE WebKit (`cutefish-webkit`); Firefox optional | C++ |
| Agents | solyra-control (Python MCP) | computer-use fork + our tools | Rust |
| Setup | SetupAssistant.qml + root helper | toolkit app + same helper | C++ + Rust helper |
| Mac / Windows apps | none | macapps / winapps | Darling / Wine |

---

## 6. Every surface, rewritten: inventory and parity gates

Rule for every row: **same features as the consolidation branch, better UI/UX, Cutefish glass**, and a
**side-by-side screenshot** (old shot ID → new shot) in the report. A surface is done only when its gate
passes in CI. Shot IDs are the ones in today's report (`tools/report/build_report.py`).

### 6.1 Boot, install, first run
| Surface | Features to keep | Target | Gate |
|---|---|---|---|
| Firmware → bootloader | systemd-boot entries, quiet boot | Debian systemd-boot | `installed-boot-f020` |
| Boot splash | pixel nL logo, greetings rotation | Plymouth theme | boot frames |
| Installer | disk picker, image-copy install ≤ 20 s, image-file targets, setup marker | installer fork, fast mode | install-to-image in CI, time logged |
| Setup Assistant | 16 pages: hello, language, accessibility, Wi-Fi, migrate, terms, account, AI dev environments, terminal agents, time zone, analytics, Focus, look, browser, finish, done; AI tools from official sources | toolkit app + root helper | `34a`–`34c` all pages |
| Greetings | all 19, rotating at install, boot, login; greeting 0 final | dm + Plymouth + session | `33g00`–`33g18` |
| Login (dm) | user picker, password, our sign-in layouts | dm fork | new shot `dm-login` |

### 6.2 Menu bar
nL menu (About, Settings, Sleep, Restart, Shut down, Lock, Log out), app menu, File, Edit, View, Go,
Window (with Stage Manager), Help; status items (Wi-Fi, Battery, Focus, Control Center, Spotlight),
date "Wed Nov 25 19:55"; compact mode; 30 px height; keyboard navigation between menus.
Target: Cutefish menubar module + app-menu protocol. Gate: `01`, `35m-*`, `18`, `18b`, `27f`.

### 6.3 Dock
Rounder capsule (`radius ≈ 0.46 × cell`), our original icons, pinned apps, running dots, minimised
section, Downloads stack, Trash, optional magnify, side layout and taskbar layout, launch bounce, hide.
Target: Cutefish dock module. Gate: `15c`, `15d`, `15e`, `26a`, `26b`.

### 6.4 Control Center
Tiles (Wi-Fi, Bluetooth, AirDrop-style share, Focus, Stage Manager, screen mirroring, brightness,
sound, media), Wi-Fi detail, edit mode, Appearance detail (material, notch material, agent switches),
Normal/Acrylic/Glass materials, glass within ±0.05 of the audited 0.5 target.
Target: Cutefish controlcenter module. Gate: `09`, `21b`, `21c`, `27e`, `27b`, `27d`, `19a`–`19g`, glass probe.

### 6.5 Notch / Dynamic Island (new module)
Idle pill; three-activity compact mode; hover peek; expanded drawer (tall mode) with: Music (art,
scrubber, transport, queue, lyrics), Clipboard history, Shelf (drag in/out, compressed toast), Tools,
Calendar glance, Notch face, Widgets (3 columns + customiser), Pomodoro, Storage cleaner, Audio mixer,
AI usage; HUDs (volume, brightness, AirPods ring); recording activity; reply from island; agent
approvals at top priority; Spotlight inside the island. Every view is created lazily.
Target: new `shell/island/` module in the compositor fork. Gate: `02`–`07g`, `17e`, `27g`.

### 6.6 Spotlight / "Search or Ask"
Capsule, filters All/Apps/Files/Actions/Clipboard/Ask (⌘1–4 and cycle), ranked results, Ask hands off to
the Ask browser/agent. Target: launchpad search model + new capsule. Gate: `08`, `08b`.

### 6.7 Notifications
Banners with actions and expiry, Notification Center (panel-less), Focus filtering, reply.
Target: Cutefish notification module. Gate: `10`, `10b`.

### 6.8 Lock screen
Depth (one-line clock over full art), Lyrics (art fade, following lines blurred), Playing Next
(hairline rows), sign-in; Classic, Editorial and Glance layouts with the layout switcher; IPC
`lockLayout`. Target: compositor lock. Gate: `16a`–`16f`.

### 6.9 Windows and window management
Traffic-light title bars for every toolkit app and server-side for others; Snap Layouts on the green
button and keys; drag-to-snap; split view; resize; Stage Manager strip (tilted live thumbnails, swap
on click); Mission Control (overview/desks); app switcher; hot corners; rounded screen corners.
Target: WM in compositor fork + overview/switcher modules. Gate: `11`, `35s*`, `35r*`, `35g1`, `12b`, `24b`, `31`.

### 6.10 Desktop
Wallpaper (decoded at output size), desktop widgets (calendar, weather; dimmed while a window is open),
desktop icons (Files). Gate: `35w`, wallpaper set `19*`.

### 6.11 System tools
Screenshot tool (area/window/screen, timer), OSD, shut-down panel, Wi-Fi/Battery/Focus menus.
Gate: `24c`, `24a`, `07`.

### 6.12 Settings (Cupertino, Rust)
16 panes, each driving the live system through settingsd: Appearance, Desktop & Dock, Control Center,
Menu Bar, Wallpaper, Displays, Wi-Fi, Bluetooth, Sound, Battery, Accessibility, Lock Screen,
Notifications, Focus, Keyboard, General; plus new Mac Apps and Windows Apps panes (compatibility lists)
and Default Apps. Gate: `27s01`–`27s16` + a bridge test per pane.

### 6.13 Files (Cutefish, extended)
Icons, list, columns, gallery views; sidebar (Recents, Home, Downloads, Applications, Mac Apps,
Windows Apps, Trash, Locations, Tags); tags; Downloads stack source; shelf drag-and-drop; file dialogs.
Gate: `15b`, `22b`–`22d`.

### 6.14 Terminals
- **nexiloop Terminal (Rust + zgx, unchanged stack)**: tabs, split panes, command panel, Agent mode and
  agents sidebar, `clear` fix, Luau UI; now with Cutefish glass via `nexiloop-wl-glass`.
- **Terminal (Basic)**: Cutefish Terminal, themed by the toolkit.
Gate: `12`, `23b`, `35t1`–`35t3` + a Basic Terminal shot.

### 6.15 Agents
MCP tools: look schema/get/set, hide/show with approval and critical-element refusal, skins (Forest…),
declarative decoration scenes (JSON + SVG + particles, drawn with Skia, no code execution), undo,
ask_user, isolated Agent Desktop (nested compositor instance in a window). Gate: `29a`–`29e`, `30b`.

### 6.16 Ask browser and the other apps
Ask on WPE WebKit; Cutefish Text Editor, Preview, Video Player, Calendar, Calculator, Clock, Disk Utility,
System Monitor restyled through the toolkit only. Gate: one shot each + the ten-apps test.

### 6.17 Mac and Windows apps
- `.dmg`: mount read-only, copy the `.app` to `~/Applications (Mac)`, Launchpad/Dock entry with its icon;
  `.pkg` through Darling's `installer`.
- Three outcomes for every `.dmg`/`.exe`: runs (Darling / Wine-Proton); official Linux build offered
  from a catalogue keyed by bundle ID or product; or installed with a clear reason and a report link.
- `.exe`/`.msi`: one sandboxed prefix per app, recipes for runtimes, icons via icoutils, DXVK/VKD3D,
  Steam + Proton on request.
- Compatibility CI tracks for both, feeding the Settings lists.
Gate: sample `.dmg` and `.exe`/`.msi` install, appear in Launchpad and launch; a GUI Mac app and a
DirectX sample are screenshotted running.

---

## 7. One-shot implementation order

One continuous run on `nexiloop-debian-cutefish`, committed and pushed after each step, screenshots
sent as soon as each surface exists. A step starts when the previous gate is green.

| Step | Work | Gate |
|---|---|---|
| 0 | **Spike**: boot the upstream Cutefish nightly in CI with virgl and without; measure idle PSS, 10-app PSS, disk, boot times; build all repos on trixie in the cached container; smoke-test Darling and Wine; licence audit | numbers recorded; go/no-go against §9 |
| 1 | **Import**: subtree every Cutefish repo into `os/cutefish/`, pin upstreams, add `os/nexiloop/` skeleton | all packages build from the monorepo |
| 2 | **Base**: branding, Plymouth, live-build ISO, APT suites from CI, installer fast mode | ISO boots, installs to an image, reboots into it |
| 3 | **Toolkit**: Liquid Glass tokens, materials, our fonts rule (Inter / SF Pro if installed), icon theme | token screenshots on 4 wallpapers |
| 4 | **Shell, most-used first**: menu bar → dock → Control Center → notifications → Spotlight → lock → desktop/widgets → OSD/screenshot/shut-down | §6.2–6.4, 6.6–6.8, 6.10–6.11 |
| 5 | **Notch / Dynamic Island** module, all views lazy | §6.5 |
| 6 | **WM features**: title bars, Snap Layouts, drag-to-snap, split view, Stage Manager, overview, switcher, corners | §6.9 |
| 7 | **Rust clients on Cutefish**: `nexiloop-wl-glass`; nexiloop Terminal; Cupertino Settings + settingsd retargeted; Terminal (Basic) packaged | §6.12, 6.14 |
| 8 | **Files, Ask, other apps** | §6.13, 6.16 |
| 9 | **First run**: dm greetings, Setup Assistant, greetings everywhere; then **delete the old Arch/Hyprland/Quickshell tree from this branch** | §6.1 |
| 10 | **Agents**: computer-use tools, scenes, Agent Desktop | §6.15 |
| 11 | **Mac + Windows layers** and their CI compatibility tracks | §6.17 |
| 12 | **Performance pass** against §9, then the **full report**: every surface side by side, numbers, limits, ISO + disk | all budgets met or each miss explained |

---

## 8. CI: about 10 minutes, warm

- **Build container**: Debian 13 image with every build dependency, cached by hash of the dependency list.
- **Warm caches**: ccache for C++ (keyed per package), Skia/PDFium/Zig trees keyed by pinned revision,
  cargo `target/` for the Rust clients, built `.deb`s keyed by each package's source hash.
- **Build only what changed**: a package matrix rebuilds only packages whose source hash moved; the
  rest come from cache.
- **ISO from cached debs**: live-build with a local APT mirror cache; zstd squashfs.
- **VM test**: install to an image file, boot, run the scenario in **two to three parallel shards**,
  with virgl where the runner allows (never judge RAM on llvmpipe; label such runs).
- **Targets**: shell-only change ≤ 10 min end to end; cold full build tolerated once per Skia bump.
- Publishes screenshots per shard and the report; no phone notifications.

---

## 9. Budgets (checked every run)

| Metric | Budget |
|---|---|
| Idle RAM: compositor + shell + session daemons (PSS, 60 s after login, GPU VM) | 150–200 MB |
| Whole session with 10 apps open | < 1 GB |
| ISO and installed size | ≤ 2 GB |
| Install time | ≤ 20 s (image copy) |
| Boot to Setup / login (CI VM) | ≤ 45 s; real NVMe ≤ 5 s target |

Levers: lazy shell views; Skia cache and glyph-atlas limits; wallpapers decoded at output size;
appruntime scope limits; Xwayland on demand; no recommends, no docs/man, chosen locales only; zstd.

---

## 9b. Devices

| Device | How nexiloopOS runs | When |
|---|---|---|
| PCs and laptops (x86-64) | Live/installer ISO (UEFI + BIOS), installed to disk | from step 2 (CI builds it) |
| Arm64 computers (servers, Snapdragon/Ampere boards, UEFI) | arm64 ISO (UEFI) | from step 2 (CI builds it) |
| Windows PC | VMware / VirtualBox / Hyper-V VM from the ISO, or install alongside Windows | step 2 |
| Intel Mac | VMware Fusion / UTM VM; bare metal where Debian supports the hardware | step 2 |
| Apple Silicon Mac (M-series) | UTM or VMware Fusion VM with the arm64 ISO; bare metal later through Asahi Linux's kernel and boot chain | VM: step 2; bare metal: after step 12 |
| Raspberry Pi 4/5 and similar boards | arm64 disk image with the board's firmware | after step 12 |
| iPhone / iPad | **Cannot be installed**: Apple locks the bootloader. On iPad it can run, slowly, in UTM SE (emulation, no JIT) as a demo | demo only |
| Android phones | Not a target (locked bootloaders, no mainline drivers) | — |

Images per release: amd64 ISO, arm64 ISO, and VM disks (`.vmdk`, `.qcow2`, `.vhdx`) made from the installed image.

---

## 9c. Progress (updated as each step lands)

C++ changes are syntax-checked against Cutefish's headers here; the full compile happens in the package
workflow (first cold build running). Nothing is called done until it is built, booted and screenshotted.

| Step | Landed |
|---|---|
| 0 Spike | ISO boots to the Cutefish desktop in CI (software GL): session 376 MB idle (472 with the live installer), 1216 MB with 10 apps, root 3.1 GB uncompressed. GPU (virgl) run fixed to use Xvfb + SDL GL |
| 1 Import | 23 Cutefish repositories in `os/cutefish`; package workflow (queued, ccache saved even on failure) |
| 2 Base | nexiloopOS ISO amd64 + arm64; os-release; installer says nexiloopOS with our wordmark; nL boot splash; ISO pins our packages over Cutefish's |
| 3 Look | `look.conf`: Glass / Acrylic / Normal per surface, rim, vibrancy, specular; watched and applied live |
| 4 Shell | nL menu (macOS wording, nL mark); Downloads stack; capsule dock; Control Center Cupertino modules (26 px panel, 18 px modules, accent-filled toggles); lock layouts classic / editorial / glance / depth |
| 5 Island | Notch / Dynamic Island: idle pill, compact media card, hover peek, a five-tab drawer (media with scrubber/queue/lyrics, calendar, clipboard, Pomodoro + storage cleaner, AI usage), hardware HUDs, D-Bus `Post`/`Clear`/`Open`/`Close`/`Hud`/`SetTab` |
| 6 WM | Snap Layouts (Move & Resize): halves, thirds, two-thirds, quarters, centre, fill |
| 7 Rust clients | Compositor speaks `ext-background-effect-v1`; `nexiloop-wl-glass`; nexiloop Terminal and Cupertino Settings packaged; settings bridge writes Cutefish's config |
| 7b Notes | `apps/nexiloop-notes`: Markdown notepad on GPUI (preview, source, images), packaged as its own .deb behind a build guard |
| 9 First run | 19 greetings on the boot splash |
| 10 Agents | `look_get` / `look_set` / `island_post` / `island_clear` in Cutefish's MCP server |
| 11 Mac / Windows | Mac: Cutefish's own path (Files + BundleRunner + `cutefish-reef`), CI probes the Reef repository. Windows: `nexiloop-winapps` |

Still to land: Stage Manager, Spotlight capsule filters, notification reply, desktop widgets, Setup Assistant
pages, Files additions (tags, gallery), Ask on WPE, Agent Desktop, Darling fallback, performance pass
against §9, the full side-by-side report.

## 10. Risks

| Risk | Mitigation |
|---|---|
| Cutefish is a month-old nightly; protocols will move | Subtree forks pinned, weekly merges, small patches, upstream fixes |
| Rewriting every surface in C++ inside a 237k-line compositor is large | Most-used surfaces first; each ships at its gate; old branch stays as the reference |
| zgx (winit/wgpu) on Cutefish's compositor | xdg-shell is standard; `nexiloop-wl-glass` adds blur; tested in step 7, Basic Terminal is the fallback |
| Cupertino's GPL-3 with Cutefish's BSD-3 | OS ships GPL-compatible; notices per file; audited in step 0 |
| Memory budgets unverified on the new stack | Measured in step 0 with a GPU VM before step 1 |
| Reef closed; Darling GUI experimental | Darling now, Reef adapter ready; clear outcomes for every `.dmg` |
| Anti-cheat and driver-bound Windows apps | Shown as a clear reason, Linux build offered where one exists |
| CI runners without GPU | virgl or a GPU runner; llvmpipe runs labelled |

---

## 11. Research findings (kept for reference)


### 11.1 Cutefish today is a new, from-scratch desktop (relaunched Nov 2026)

Sources: the `cutefishos` GitHub organisation (28 repos, all updated Oct–Nov 2026),
the `cutefish` README and `docs/architecture.md` / `docs/building.md` / `docs/design-rules.md`
(read from shallow clones), and coverage by Linuxiac, DEV Community and others.

| Fact | Detail |
|---|---|
| Base | Debian 13 (trixie), `amd64` and `arm64`; live ISO built with live-build; nightly APT suite `trixie-nightly` at `download.cutefish.org/debian` |
| Maturity | 1.0 nightly builds only; the project was dormant 2023–2025 and relaunched in Nov 2026. Expect churn. |
| Language / UI | Everything is C++20 drawing with **Skia** through **cutefish-toolkit** (≈95k lines). No Qt/QML, KDE, KWin or GNOME underneath. |
| Compositor + shell | **cutefish-compositor** (≈237k lines, BSD-3): one process holds the Wayland server, window manager, renderer (EGL/GLES on GBM, damage tracking, KMS planes, vblank scheduler), input, Xwayland, lock and login screens, overview/desks, switcher, **menu bar, dock, launchpad, Control Center, notifications, OSD, screenshots, wallpaper**. Modelled on Chromium's Exo/Ash/Viz. |
| Glass | Real backdrop-filter blur in the compositor (`cutefish_surface_blur_v1`): the scene behind a surface is blurred and clipped to a rounded shape; the client owns the tint. Dock and menus use the same path. |
| Apps | Files (`filemanager`, ≈40k lines, also draws desktop icons and file dialogs), Settings (≈35k), Terminal (≈11k, on libghostty-vt, MIT), Text Editor, Preview, Video Player (libmpv), Calendar, Calculator, Clock, Disk Utility, System Monitor, a WPE-WebKit engine, installer, display manager. |
| Session | `cutefish-session` starts the compositor, then `cutefish-appruntime` (every app in its own systemd scope), `cutefish-services`, the file manager daemon and polkit agent. |
| Protocols | Private `cutefish_*` protocols (shell, blur, window hints, placement, status items, app menus, computer control). **No wlr-layer-shell and no ext-session-lock**: third-party shells such as our Quickshell shell **cannot run on it**. |
| Agents | `cutefish-computer-use` (Rust MCP server): agents see the screen and use pointer/keyboard through the compositor, with consent and a Stop button in the menu bar. |
| Licences | BSD-3-Clause almost everywhere; icons GPL-3.0; one compositor file under APSL 2.0; Chromium and sommelier notices kept. |
| Old stack | The 2021–2023 Qt/QML Cutefish (fishui, kwin plugins, statusbar…) is **gone** from the organisation. |
| Memory / disk | **No published numbers.** An older Debian 12 beta of CutefishOS was reported at ~1.4 GB RAM total in use, but that is the previous stack. The new stack must be measured (Phase 0). |

### 11.2 Running Mac apps: "Reef"

- Reef is Cutefish's macOS-app compatibility layer: a reimplementation of Apple frameworks (AppKit, Foundation, Core Graphics; reported as 300–460k lines, 70–80+ frameworks), "Wine for Mac".
- Intel Mac binaries on x86_64 Linux, Arm binaries on arm64; **no translation between architectures**.
- Reported working: TextMate, Hex Fiend, Itsycal, NetNewsWire, Ghostty, CotEditor, menu-bar widgets. Failing: Audacity, OmniFocus, Raycast. Nothing that needs iCloud or the App Store.
- **Reef is closed source and unreleased, with no date.** It is not in any public repo, so nexiloopOS cannot ship or integrate it today.
- The open alternative is **Darling** (GPL-3): console macOS programs work well; GUI (Cocoa) apps are experimental but improving fast in 2025–26; it has `hdiutil` to mount `.dmg` images and an `installer` for `.pkg`; packages exist for Debian/Ubuntu.

### 11.3 Cupertino (orafaelfragoso/cupertino)

- Rust workspace (CupertinoKit), GPL-3.0-or-later apps (some crates MPL-2.0), Wayland clients.
- We already vendor Cupertino Settings and Files, plus our bridge `nexiloop-settingsd` that serves `org.cupertino.Session1`.
- As Wayland clients they run on any compositor, including Cutefish's.

### 11.4 What this means

1. **Debian 13 + Cutefish as the base is feasible and well-suited**: Cutefish already *is* Debian 13, packaged with an APT repo and a live-build ISO we can fork.
2. Using Cutefish's stack means **adopting their compositor, which is also the whole shell**. Hyprland, Quickshell and all our QML go away. Our distinctive features (notch/Dynamic Island, Liquid Glass tuning, lock layouts, greetings, Forest skins and live restyling, Stage Manager, Setup Assistant) must be **re-implemented in C++/Skia inside a fork of cutefish-compositor** (or in clients using new private protocols). That is the main cost of this plan.
3. "Mac apps on Linux" ships in two steps: **Darling now** (CLI plus experimental GUI, `.dmg` mounting and `.app` launching), and **Reef later**, if Cutefish publishes it under a licence we can ship. The system is built so the backend can be swapped.
4. The efficiency case is strong in principle: one compositor+shell process in C++ replaces Hyprland (~127 MB) + Quickshell (~228 MB with GPU) + the QML engine. But **it is unmeasured**, so Phase 0 measures before we commit.

---

## 12. Sources

- Cutefish GitHub organisation and repositories: https://github.com/cutefishos (README, `docs/architecture.md`, `docs/building.md`, `docs/design-rules.md`, `packaging/README.md`, `cutefish-compositor/README.md`, `cutefish-computer-use/README.md`)
- Linuxiac, "CutefishOS Is Reborn as Cutefish, Demonstrates Running Mac Apps on Linux": https://linuxiac.com/cutefishos-is-reborn-as-cutefish-demonstrates-running-mac-apps-on-linux/
- DEV Community, "Cutefish is back and brings Mac apps to Linux": https://dev.to/hacksgr/cutefish-is-back-and-brings-mac-apps-to-linux-4c19
- KOCPC on Reef: https://en.kocpc.com.tw/archives/26560
- PBX Science on Reef: https://pbxscience.com/how-to-let-linux-run-macos-apps-cutefishs-reef-compatibility-layer-explained/
- Darling: https://en.wikipedia.org/wiki/Darling_(software) and https://www.phoronix.com/news/Darling-Using-AI-macOS-Linux
- Debug Point News on the earlier CutefishOS Debian 12 beta: https://debugpointnews.com/cutefishos-debian-12/
- Cupertino: https://github.com/orafaelfragoso/cupertino (vendored copy notes in `third-party/cupertino/UPSTREAM.md`)
- cutefish.org, DistroWatch and some news sites could not be reached from the research environment; their claims above are taken from search summaries and marked where uncertain.
