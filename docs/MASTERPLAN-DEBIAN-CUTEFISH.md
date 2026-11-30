# nexiloopOS on Debian + Cutefish: one-shot master plan

Status: plan only (nothing below is implemented yet). Researched 30 Nov 2026.
Branch for the work: `Claude-consolidation-branch` (main stays untouched).

---

## 1. What the research found

### 1.1 Cutefish today is a new, from-scratch desktop (relaunched Nov 2026)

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

### 1.2 Running Mac apps: "Reef"

- Reef is Cutefish's macOS-app compatibility layer: a reimplementation of Apple frameworks (AppKit, Foundation, Core Graphics; reported as 300–460k lines, 70–80+ frameworks), "Wine for Mac".
- Intel Mac binaries on x86_64 Linux, Arm binaries on arm64; **no translation between architectures**.
- Reported working: TextMate, Hex Fiend, Itsycal, NetNewsWire, Ghostty, CotEditor, menu-bar widgets. Failing: Audacity, OmniFocus, Raycast. Nothing that needs iCloud or the App Store.
- **Reef is closed source and unreleased, with no date.** It is not in any public repo, so nexiloopOS cannot ship or integrate it today.
- The open alternative is **Darling** (GPL-3): console macOS programs work well; GUI (Cocoa) apps are experimental but improving fast in 2025–26; it has `hdiutil` to mount `.dmg` images and an `installer` for `.pkg`; packages exist for Debian/Ubuntu.

### 1.3 Cupertino (orafaelfragoso/cupertino)

- Rust workspace (CupertinoKit), GPL-3.0-or-later apps (some crates MPL-2.0), Wayland clients.
- We already vendor Cupertino Settings and Files, plus our bridge `nexiloop-settingsd` that serves `org.cupertino.Session1`.
- As Wayland clients they run on any compositor, including Cutefish's.

### 1.4 What this means

1. **Debian 13 + Cutefish as the base is feasible and well-suited**: Cutefish already *is* Debian 13, packaged with an APT repo and a live-build ISO we can fork.
2. Using Cutefish's stack means **adopting their compositor, which is also the whole shell**. Hyprland, Quickshell and all our QML go away. Our distinctive features (notch/Dynamic Island, Liquid Glass tuning, lock layouts, greetings, Forest skins and live restyling, Stage Manager, Setup Assistant) must be **re-implemented in C++/Skia inside a fork of cutefish-compositor** (or in clients using new private protocols). That is the main cost of this plan.
3. "Mac apps on Linux" ships in two steps: **Darling now** (CLI plus experimental GUI, `.dmg` mounting and `.app` launching), and **Reef later**, if Cutefish publishes it under a licence we can ship. The system is built so the backend can be swapped.
4. The efficiency case is strong in principle: one compositor+shell process in C++ replaces Hyprland (~127 MB) + Quickshell (~228 MB with GPU) + the QML engine. But **it is unmeasured**, so Phase 0 measures before we commit.

---

## 2. Decisions

| # | Decision | Why |
|---|---|---|
| D1 | Base: **Debian 13 trixie** (stable) with Cutefish's packages, rebuilt from our forks into a **nexiloop APT repo** (`trixie` + `trixie-nightly` suites). | Matches Cutefish; Debian stable is the most reliable base. |
| D2 | **Fork** every Cutefish repo we use under our org as `nexiloop-*`; keep upstream as a remote; rebase weekly; keep changes in small, upstreamable commits. | Cutefish is a month old and moves fast; we need control and their fixes. |
| D3 | Compositor, shell, toolkit, session, display manager, Files, Terminal, Preview, Video Player, Calendar, Calculator, Clock, Disk Utility, System Monitor: **Cutefish's**. | Your request; one coherent native C++ stack. |
| D4 | **Settings: Cupertino Settings** (your request), backed by a rewritten bridge that reads and writes Cutefish's config (`shell.conf` and `org.cutefish.Services`). Cutefish Settings stays installed as the fallback. | Keeps the Cupertino look; Cutefish's backend stays the source of truth. |
| D5 | **Terminal: Cutefish Terminal is the default.** Our solyra-term (agents sidebar, Luau UI) stays installed as "nexiloop Terminal". | Your request. |
| D6 | **Finder: Cutefish Files** (it also draws desktop icons and file dialogs), with nexiloop additions (tags, Downloads stack). Cupertino Files is dropped. | Your request; tighter integration. |
| D7 | **Glass**: Cutefish's compositor blur for dock, menu bar, Control Center, menus, notch and every panel; our Liquid Glass tokens (tint, rim, vibrancy) become theme values in cutefish-toolkit. | Your request; real backdrop blur at compositor cost. |
| D8 | **Mac apps: Darling** packaged for Debian 13, wrapped in a `nexiloop-macapps` layer (`.dmg`/`.app`/`.pkg` handling, Launchpad entries, icons, sandboxing); an adapter slot for Reef. | Reef cannot ship today. |
| D8b | **Windows apps: Wine** (with DXVK, VKD3D-Proton and Proton for games) in a `nexiloop-winapps` layer: `.exe`/`.msi` open like native installers, one sandboxed prefix per app. | Mature, widely used, LGPL. |
| D9 | **Agents**: merge our `solyra-control` (look tokens, skins, approvals, isolated Agent Desktop) into `cutefish-computer-use` as extra MCP tools. | One agent surface; theirs already does consent, Stop and pausing on user input. |
| D10 | **Retire**: Arch Linux base, archiso, Hyprland, Quickshell and the QML shell, Cupertino Files, `nexiloop-vpointer`. Keep as references until each replacement passes its gate. | Avoid running two stacks. |
| D11 | **No Apple artwork, fonts or code.** SF Pro is used only if the user installs it. Reef only if properly licensed. | Licensing. |

---

## 3. Target architecture

```
┌────────────────────────────── nexiloopOS (Debian 13 trixie) ──────────────────────────────┐
│ Apps: Cutefish Files · Terminal · Preview · Video · Calendar · Calculator · Clock · Disk  │
│       Cupertino Settings · nexiloop Terminal · Firefox (Ask when a Linux build exists)    │
│       Mac apps via nexiloop-macapps (Darling now, Reef adapter later)                     │
│       Windows apps via nexiloop-winapps (Wine, DXVK, VKD3D-Proton, Proton for games)      │
├────────────────────────────────────────────────────────────────────────────────────────────┤
│ nexiloop-compositor (fork of cutefish-compositor): WM, renderer, blur, lock/login         │
│   shell: menu bar · dock · launchpad · Control Center · notifications · OSD · screenshots │
│   + nexiloop: notch/Dynamic Island · Stage Manager · Snap Layouts · lock layouts ·        │
│               greetings · Liquid Glass tokens · decoration scenes (Forest) · Spotlight    │
├────────────────────────────────────────────────────────────────────────────────────────────┤
│ nexiloop-toolkit (fork of cutefish-toolkit, Skia) · cutefish-framework · cutefish-core     │
│ session · appruntime · services · polkit agent · nexiloop-dm (fork of cutefish-dm)         │
│ nexiloop-settingsd (Cupertino ⇄ Cutefish bridge) · computer-use MCP (+ nexiloop tools)     │
├────────────────────────────────────────────────────────────────────────────────────────────┤
│ Debian 13: systemd · PipeWire · NetworkManager · BlueZ · UPower · udisks2 · Mesa · Xwayland │
└────────────────────────────────────────────────────────────────────────────────────────────┘
```

---

## 4. Component map (current → target)

| Area | Today (Arch + Hyprland + Quickshell) | Target | Work |
|---|---|---|---|
| Base / installer | archiso, `nexiloop-install`, Arch packages | Debian live-build ISO (from `cutefishos/packaging/iso`), `cutefish-installer` + our fast image-copy mode | Port the installer's fast path; Debian packaging |
| Compositor | Hyprland 0.57 (Lua) | nexiloop-compositor | Fork, brand, theme |
| Top bar | Bar.qml | Cutefish menu bar (+ status items) | Port our layout: Apple-style menus, status order, clock format |
| Dock | Dock.qml | Cutefish dock | Downloads stack, Trash, minimised section, our icons, capsule radius |
| Control Center | ControlCenter.qml | Cutefish Control Center | Port tile set (Wi-Fi, Bluetooth, Focus, Sound, Display, media, appearance) |
| Notch / Dynamic Island | Island.qml + ~12 views | **new** shell component in the compositor | Largest port: idle pill, live activities, music, queue, lyrics, shelf, clipboard, widgets, HUDs, approvals |
| Spotlight | Spotlight.qml | Cutefish launchpad search + new Spotlight capsule | Port search model and categories |
| Lock screen | Lock.qml (Depth, Lyrics, Playing Next, Classic, Editorial, Glance) | Cutefish lock (in compositor) | Port layouts and album-art fades |
| Stage Manager, Snap Layouts, Mission Control | QML + Hyprland dispatches | Cutefish overview/desks + new Stage Manager and snap UI in WM | New WM features in C++ |
| Greetings, Setup Assistant | QML | `cutefish-dm` greeter / first-run app on the toolkit | Port 19 greetings, 16 Setup pages, AI tools step |
| Live restyling / skins | look.json + QML decorations | toolkit theme tokens + a **declarative scene format** (JSON + SVG/Skia particles) rendered by the compositor | QML scenes cannot run without QML; agents get a safe declarative format instead |
| Agents | solyra-control (Python MCP), Agent Desktop | computer-use MCP + nexiloop tools; isolated desktop as a nested compositor instance | Port tools; nested instance mode |
| Settings | Cupertino Settings + nexiloop-settingsd | same app, bridge retargeted to Cutefish | Rewrite bridge backends |
| Files | Cupertino Files | Cutefish Files | Additions only |
| Terminal | solyra-term | Cutefish Terminal (default) + solyra-term | Packaging |
| Mac apps | none | nexiloop-macapps (Darling) | New |
| Windows apps | none | nexiloop-winapps (Wine, DXVK, VKD3D-Proton, umu/Proton) | New |

---

## 5. Phases

Every phase ends with screenshots of every surface it touches, sent as soon as they exist, and a gate that must pass before the next phase starts.

### Phase 0 — Spike and measurements (go / no-go)

1. In CI, boot the **upstream Cutefish nightly ISO** (amd64) in QEMU, **with virgl GPU** (fix our VM's lost GPU path first, so numbers are realistic) and without.
2. Measure: idle PSS of `cutefish-compositor` + session daemons after 60 s; the same with 10 apps open (Files, Terminal ×2, Settings, Text Editor, Preview, Calendar, Calculator, Firefox, System Monitor); installed size; boot-to-login and login-to-desktop times.
3. Build every repo on Debian 13 from source in a cached container (ccache plus a cached Skia/PDFium/Zig tree) and record build times.
4. Smoke-test Darling on trixie: a CLI tool, one simple Cocoa app (e.g. TextEdit-class sample), mounting a `.dmg`.
5. Licence audit of every forked repo (BSD-3, GPL-3 icons, APSL file, Chromium notices) against ours (GPL-3 Cupertino).

**Gate:** idle ≤ 200 MB for compositor+shell+session on virgl, and ≤ 1 GB with 10 apps; ISO ≤ 2 GB. If the upstream stack misses these, record where the memory goes before Phase 2 (Skia caches, glyph atlases, per-output buffers) and plan fixes in the fork.

### Phase 1 — Debian base, forks, packaging, ISO

1. Fork the repos (D2). Add `nexiloop` branding: OS name, logo, wallpapers, os-release, Plymouth theme (pixel nL), and the greetings rotation.
2. Fork `packaging`: our package names, versions, `debian/build.sh`, and the **live-build ISO** (Debian 13, our package list, no docs/man/locales beyond English).
3. Publish an **APT repo** from CI (signed): `trixie` (stable releases) and `trixie-nightly`.
4. Installer: start from `cutefish-installer`; add our fast **image-copy install** (squashfs to disk, ~18 s today, aiming lower with zstd and parallel copy) and the setup marker.
5. CI: one workflow builds changed packages only (per-repo cache keys), builds the ISO from the APT repo, installs to a virtual disk, boots it, screenshots it. **Target ≤ 10 min for a shell-only change**, by caching Skia/PDFium/Zig, building only changed repos, and running the VM scenario in parallel shards.

**Gate:** our ISO boots to the Cutefish desktop with nexiloop branding, installs, and reboots into the installed system in CI.

### Phase 2 — Shell port (the core of the rewrite)

Working in `nexiloop-compositor/src/shell` and `nexiloop-toolkit`:

1. **Liquid Glass tokens** in the toolkit theme: light, wallpaper-tinted bodies, bright 1.4 px specular rim, vibrancy, used by the dock, menu bar, Control Center, menus, notch and widgets through `cutefish_surface_blur_v1`. Provide the Normal, Acrylic and Glass materials, with per-surface overrides.
2. **Menu bar** to our spec (nL menu, app menus, status order, date format, Spotlight capsule).
3. **Dock**: our original icon set, capsule radius, Downloads stack, Trash, minimised windows, optional magnification.
4. **Control Center**: our tile set and layout; Appearance detail (material, notch material, AI agent switches).
5. **Notch / Dynamic Island** as a new shell component: idle pill; three-activity compact mode; hover peek; expanded drawer with Music (art, scrubber, queue, lyrics), Shelf, Clipboard, Calendar, Widgets, Pomodoro, Storage Cleaner, Mixer, AI usage and Tools; HUDs (volume, brightness, AirPods); approvals at top priority. Lazy creation of each view, so idle cost stays near zero.
6. **Lock screen**: Depth (one-line clock over full art), Lyrics and Playing Next (art fading into a blurred backdrop, blurred following lines, hairline rows), sign-in, plus the Classic, Editorial and Glance layouts.
7. **Spotlight** capsule with categories and results.
8. **Window features**: Snap Layouts (hover green button, keyboard), drag-to-snap, split view, Stage Manager strip, Mission Control (Cutefish overview) and desks.
9. **Decoration scenes**: a declarative, sandboxed format (JSON describing layers, SVG shapes, particles and loops) drawn with Skia, so agents can restyle any surface live (Forest and others) without running code.

**Gate:** every surface from our current screenshot set exists in the new shell and matches or beats it, with screenshots side by side.

### Phase 3 — Settings, Files, Terminal

1. Retarget `nexiloop-settingsd`: Cupertino Settings' `org.cupertino.Session1` calls map onto Cutefish's `shell.conf` and `org.cutefish.Services` (appearance, dock, menu bar, Control Center, wallpaper, displays, Wi-Fi, Bluetooth, sound, battery, accessibility, lock screen, notifications, Focus, keyboard, general). Each pane gets a bridge test.
2. Cutefish Files: add tags, the Downloads stack integration and the four views we screenshot today; set it as the default file manager.
3. Terminal: Cutefish Terminal as default; package solyra-term as "nexiloop Terminal" with its agents sidebar.

**Gate:** all 16 Settings panes change the live system; Files and Terminal pass their app checks.

### Phase 4 — Mac apps (`nexiloop-macapps`)

1. Package **Darling** for Debian 13 (kernel-module-free mode where possible; DKMS module only if required), in the APT repo.
2. **`.dmg` handling**: double-click mounts the image read-only (Darling's `hdiutil`, or `dmg2img` + loop mount as a fallback) and shows a Finder window offering to copy the `.app` into `~/Applications (Mac)`.
3. **`.app` launching**: an appruntime handler runs `.app` bundles through the active backend; it extracts the icon (`.icns` → PNG) and Info.plist name, and creates a Launchpad/Dock entry.
4. `.pkg` installs through Darling's `installer`.
5. A compatibility list page in Settings (works / partly / fails) and a clear message when an app needs iCloud, the App Store, Metal or an architecture the backend cannot run.
6. **Backend interface** (`macapps-backend`: mount, install, run, icon) so **Reef** can replace Darling if Cutefish releases it under a shippable licence.

7. **Every `.dmg` opens and does something useful**: three outcomes, decided automatically when a `.dmg` is opened:
   - **Runs natively through the Mac layer** (Darling, later Reef): installed and launched as above.
   - **Has an official Linux build**: a catalogue maps the app's bundle ID (from `Info.plist`) to its official Linux package (Debian/Flatpak/AppImage from the vendor), e.g. VS Code, Chrome, Firefox, Spotify, Discord, Slack, Zoom, Obsidian, Telegram, Signal, Steam, Blender, OBS, VLC, LibreOffice, GIMP, Audacity, Notion/Figma web wrappers. The user is offered "Install the Linux version (recommended)" or "Try the Mac version". The catalogue is a data file, updated without an OS update.
   - **Neither**: the app is still installed and listed, with a clear reason (missing framework, iCloud/App Store, Metal, architecture) and a link to report it, which feeds the compatibility work below.
8. **Mac compatibility engineering track** (continuous, in parallel with Phases 5–7):
   - Package Darling from our fork, rebased on upstream; contribute fixes upstream.
   - Pick a target list of popular Mac-only and Mac-first apps; each CI run downloads their `.dmg`s (where licences allow), installs and launches them under Darling, screenshots the result and records works / partly / fails.
   - Work the failures by framework: AppKit (windows, controls, menus), Core Graphics and Core Text (drawing, text), Core Animation, Foundation gaps, Metal-to-Vulkan where feasible.
   - The compatibility list in Settings is generated from these CI results.
   - Intel `.app`s run on amd64 and Arm `.app`s on arm64; universal binaries pick the matching slice. Cross-architecture translation is out of scope at first.

**Gate:** in CI, a sample `.dmg` mounts, its `.app` installs, appears in Launchpad and launches; one GUI app is screenshotted running; a `.dmg` of an app with a Linux build offers and installs the Linux version.

### Phase 4b — Windows apps (`nexiloop-winapps`)

Windows compatibility is far more mature than Mac compatibility: Wine (LGPL) runs a large share of Windows software, and Valve's Proton (Wine + DXVK + VKD3D-Proton) runs most Windows games on Linux.

1. **Engines**: current Wine from WineHQ's Debian repo (with Wine's native Wayland driver, falling back to Xwayland), DXVK (Direct3D 9–11 → Vulkan), VKD3D-Proton (Direct3D 12 → Vulkan), and the `umu` launcher, so games can run on Proton builds.
2. **`.exe` / `.msi` handling**: double-click opens an installer sheet. Each app gets its own Wine prefix under `~/Applications (Windows)/<App>`, with the right Windows version and dependencies (e.g. .NET, VC++ runtimes) installed automatically from a per-app recipe. Portable `.exe`s run directly.
3. **Native integration**:
   - Each installed program gets a Launchpad/Dock entry with its real icon, extracted from the `.exe` with `icoutils`.
   - File associations, copy and paste, drag and drop, and HiDPI scaling work as for native apps.
   - Each prefix is sandboxed: no access to the whole home folder by default.
4. **Same three outcomes as `.dmg`**:
   - Runs under Wine or Proton.
   - Has an official Linux build (Steam, Discord, VS Code, Chrome, Spotify, Zoom…): offered instead.
   - Neither: installed with a clear reason, such as kernel-level anti-cheat (some online games), drivers, or a Windows service the app depends on.
5. **Compatibility track in CI**: a target list of common Windows apps and installers (7-Zip, Notepad++, Paint.NET, foobar2000, popular games' launchers…) is installed and launched every run, then screenshotted and recorded. Recipes are fixed where they fail.
6. **Games**: Steam (native Linux) with Proton is installed on request, and Gamemode plus the Vulkan drivers are set up.

**Gate:** in CI, a sample `.exe` installer and a `.msi` install, appear in Launchpad with their icons and launch; a DirectX sample runs through DXVK.

### Phase 5 — Agents, Setup, greetings

1. Add our MCP tools to `computer-use`: look schema/get/set tokens, hide/show elements with approval and critical-element refusal, skins, decorations (the new declarative format), undo, ask_user, and an **isolated Agent Desktop** (a nested compositor instance in a window, so the user's pointer is untouched).
2. Setup Assistant on the toolkit: the 16 pages (language, accessibility, Wi-Fi, migrate, terms, account, AI dev environments, terminal agents, time zone, analytics, Focus, look, browser, done); the AI tools catalogue installs from official sources; the root helper is reused.
3. Greetings: all 19, rotated at install, boot (Plymouth) and login (dm greeter).

**Gate:** the agent can restyle the desktop live and is refused on critical elements; Setup completes on a fresh install.

### Phase 6 — Performance, size, speed

Budgets, checked in CI on every run with a GPU-backed VM:

| Metric | Budget |
|---|---|
| Idle RAM: compositor + shell + session daemons (PSS, 60 s after login) | 150–200 MB |
| Whole session with 10 apps open | < 1 GB |
| ISO / installed size | ≤ 2 GB |
| Boot to login (real hardware, NVMe) | ≤ 5 s target, measured |
| Install time | measured; fast image copy |

Levers:
- Every shell view is created on demand (the notch drawer, Control Center, Spotlight, lock, Setup).
- Skia resource-cache limits and glyph-atlas sizes are tuned.
- Wallpapers are decoded at output size.
- `cutefish-appruntime` scopes are given memory limits.
- Debian is trimmed: no recommends, minimal firmware set chosen per hardware class, no docs or man pages, English locale plus those picked in Setup.
- zstd squashfs.
- Xwayland starts on demand.

### Phase 7 — Report

The full screenshot set (every surface, lock modes, notch screens, Mac-app flow, install, Setup, boot), measured numbers against the budgets, an honest limits list, and the ISO and disk images.

---

## 6. Risks and open questions

| Risk | Mitigation |
|---|---|
| Cutefish is a one-month-old nightly; APIs and protocols will change | Forks plus weekly rebases; small patches; contribute fixes upstream |
| The shell port is large (our ~10k lines of QML into C++ inside a ~237k-line compositor) | Phase order puts the most-used surfaces first; each surface ships when its gate passes |
| Memory targets are unverified for the new stack | Phase 0 measures first, with a GPU-backed VM |
| Reef is closed and unreleased | Darling now; backend interface ready for Reef |
| Darling GUI support is experimental | Set expectations in the UI; maintain a compatibility list |
| Live restyling loses QML's flexibility | The declarative scene format is safer and lighter; extend it as needed |
| Licence mix (BSD-3, GPL-3 Cupertino and icons, APSL file) | The combined OS ships under GPL-compatible terms; notices kept per file; audited in Phase 0 |
| CI VMs lost GPU acceleration, which inflates memory figures | Fix virgl/vgem on the runner or use a GPU-capable runner; never judge budgets on llvmpipe |

---

## 7. Sources

- Cutefish GitHub organisation and repositories: https://github.com/cutefishos (README, `docs/architecture.md`, `docs/building.md`, `docs/design-rules.md`, `packaging/README.md`, `cutefish-compositor/README.md`, `cutefish-computer-use/README.md`)
- Linuxiac, "CutefishOS Is Reborn as Cutefish, Demonstrates Running Mac Apps on Linux": https://linuxiac.com/cutefishos-is-reborn-as-cutefish-demonstrates-running-mac-apps-on-linux/
- DEV Community, "Cutefish is back and brings Mac apps to Linux": https://dev.to/hacksgr/cutefish-is-back-and-brings-mac-apps-to-linux-4c19
- KOCPC on Reef: https://en.kocpc.com.tw/archives/26560
- PBX Science on Reef: https://pbxscience.com/how-to-let-linux-run-macos-apps-cutefishs-reef-compatibility-layer-explained/
- Darling: https://en.wikipedia.org/wiki/Darling_(software) and https://www.phoronix.com/news/Darling-Using-AI-macOS-Linux
- Debug Point News on the earlier CutefishOS Debian 12 beta: https://debugpointnews.com/cutefishos-debian-12/
- Cupertino: https://github.com/orafaelfragoso/cupertino (vendored copy notes in `third-party/cupertino/UPSTREAM.md`)
- cutefish.org, DistroWatch and some news sites could not be reached from the research environment; their claims above are taken from search summaries and marked where uncertain.
