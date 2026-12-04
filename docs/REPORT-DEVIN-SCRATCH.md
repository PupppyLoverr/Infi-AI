# nexiloopOS scratch implementation report

Branch: `devin-nexiloopOS-rewrite`  
Base: `consolidation/solyra-master`  
Report commit: `760390bc5` (plus any validation-only commits listed in git)

## Scope

This branch is a scratch rewrite, not a copy of either earlier agent branch. It imports the Cutefish platform directly from pinned upstream sources, keeps the Cutefish compositor/toolkit/core/dm/framework/application stack whole, and adds the nexiloopOS integration around it:

- Debian 13 (trixie) package matrix and live-build ISO
- compositor-owned shell surfaces and window management
- Rust/zgx nexiloop Terminal and Rust application packaging
- Cupertino-derived settings bridged into Cutefish configuration
- Rust MCP computer-use tooling
- Mac and Windows compatibility managers
- nexiloopOS branding, boot greetings, installer branding and first-boot integration

The old Arch/Hyprland/Quickshell tree was removed after the replacement image booted. The old implementation remains only in git history and in the separate comparison reference branch, not in the deliverable tree.

## Implemented surfaces

### Operating system base

- Debian 13 trixie live image using systemd.
- Local monorepo packages are placed in the live image and installed after the normal Debian package phase.
- Live user/display-manager enablement happens after `cutefish-dm` is installed.
- Debian security suite corrected to `trixie-security`.
- Debug symbol packages are excluded from the live image.
- Installer and launcher branding now uses nexiloopOS.
- Boot splash uses nineteen pre-rendered rotating greetings ending at `welcome home`; the canonical source remains `os/nexiloop/branding/greetings.txt`.

### Compositor, shell and Wayland

- Cutefish compositor builds as the single Wayland compositor/window-manager/shell process.
- Dynamic Island/Ask capsule implemented as a compositor shell window with media, clipboard, shelf, tools, calendar, widgets, Spotlight search and D-Bus control.
- `Super+Space` opens Island Spotlight; `Super+T` opens nexiloop Terminal.
- Desktop widgets implemented as compositor shell components with live time, memory, disk and battery data.
- Stage Manager implemented as a compositor-owned strip using real window activation/presentation state; `Super+S` and D-Bus `org.nexiloop.StageManager.Toggle` control it.
- Standard `ext_background_effect_manager_v1` protocol is exposed and adapted into Cutefish background blur, letting patched zgx/winit clients use the standard protocol.
- Login/authentication view rotates the same nexiloop greeting list.
- Existing compositor shell surfaces remain integrated: menu bar, dock, launchpad, notifications, control surfaces, OSD, screenshots, overview/desks/switcher and lock/login flow.

### Rust applications and settings

- Rust nexiloop Terminal release build succeeds.
- Rust applications workspace release build succeeds.
- `nexiloop-apps` Debian package contains nexiloop Terminal, Settings, Ask and Setup Assistant launch integration.
- `nexiloop-integration` Debian package contains the settings bridge, compatibility managers, systemd user services, D-Bus activation and documentation.
- `nexiloop-settingsd` reads `~/.config/nexiloop/settings.json` and updates the real Cutefish files `~/.config/cutefish/shell.conf` and `~/.config/cutefish/services.conf` while preserving unrelated keys.
- Cupertino Settings writes bridge settings for appearance, transparency, accent, dock visibility/direction/style and magnification. The application is functional but its UI still carries some Solyra/Quickshell naming and layout lineage.

### Compatibility and agents

- `nexiloop-macapps` implements catalog inspection, registration, scanning, `.app` installation, `.dmg` extraction through 7z, launch handling and Linux fallback offers.
- `nexiloop-winapps` implements catalog installation/registration/scanning/offers, per-app Wine prefixes, and runner selection through `umu-run`, `wine64` or `wine`.
- Cutefish computer-use builds as a Rust MCP server with screenshots, zoom, keyboard/pointer input, window listing/activation/geometry, application launching and batched actions.
- The compositor exposes its private computer-control protocol to those tools.

## Validation evidence

### Package matrix

47 Debian package artifacts are present under `os/cutefish/packaging/out/debian` (including dbgsym artifacts); the non-debug set covers:

- toolkit, framework, core, compositor, display manager
- file manager, terminal, text editor, preview, video player, calendar, calculator, clock, disk utility, system monitor, settings
- WebKit, Qt plugins, XDG portal, icon theme, wallpapers, Plymouth theme, installer, computer-use and desktop metapackage

Important builds that completed locally in Debian 13 containers:

- `cutefish-compositor` with Island/widgets/Stage Manager/greeting/ext-background-effect integration: **OK**
- `cutefish-terminal`: **OK**
- `cutefish-ghostty-vt` through pinned signature-checked Zig: **OK**
- `cutefish-webkit`: **OK**
- `cutefish-installer`: **OK** after adding the missing `libicu-dev` build dependency
- `cutefish-plymouth-theme`: **OK**
- `nexiloop-apps` and `nexiloop-integration`: **OK**

Rust validation:

- `cargo test --workspace` in `apps`: **7 passed, 0 failed**
- `os/nexiloop/settingsd` tests: **2 passed, 0 failed**
- `os/nexiloop/wl-glass` tests: **2 passed, 0 failed**
- compatibility manager Python syntax validation: **passed**

### ISO and VM evidence

First complete ISO evidence:

- file: `os/cutefish/packaging/iso/nexiloopos-debian-13-amd64.iso`
- size: 2,111,864,832 bytes (**1.97 GiB**, 2.11 decimal GB)
- SHA-256: `75c9f9aa98aeceb8ad1ac01ffac2e010bfedd931f1393da48ec554ab51bfc97f`
- booted in QEMU/KVM to the live desktop, installer, menu bar, dock and Dynamic Island

Second ISO evidence, adding pre-rendered boot greetings and the final compositor:

- file: `os/cutefish/packaging/iso/nexiloopos-debian-13-amd64-final.iso`
- size: 2,111,864,832 bytes (**1.97 GiB**, 2.11 decimal GB)
- SHA-256: `d8c4d8a67f097f5eeb837340034002a13a52894592b11b8d2fa304e0a697e27e`
- booted in QEMU/KVM
- observed boot splash greeting: `hola`
- observed live desktop with compositor shell, installer, dock, menu bar and Dynamic Island
- measured VM boot-to-desktop time in this software-rendered QEMU run: about **130 seconds**

Screenshots:

- `docs/shots/boot-greeting.png` — final Plymouth splash with a rotating greeting
- `docs/shots/live-desktop-installer.png` — live session with installer, dock, menu bar and Island

A third image rebuild was started after correcting the installer launcher desktop-file text; it is the same size/package chain with only the launcher branding delta.

## Budget comparison

| Budget | Result | Status |
|---|---:|---|
| ISO/installed size ≤ 2 GB | 1.97 GiB / 2.11 decimal GB | Pass if interpreted as GiB; slightly over if decimal GB is meant literally |
| VM boot to setup/login ≤ 45 s | about 130 s in software-rendered QEMU | Not met |
| Idle RAM 150–200 MB PSS | not yet measurable in this VM run | Unverified |
| Whole session with 10 apps < 1 GB | not yet measured | Unverified |
| Install time ≤ 20 s | not measured | Unverified |

The boot-time result is a real miss in the QEMU environment. It includes live-image decompression/startup on a software-rendered VM and should not be treated as the real-hardware NVMe target, but it is still evidence that the 45-second CI target is not currently met.

## Known limitations and honest gaps

These items are not hidden or claimed complete:

1. Stage Manager currently draws colored proxy cards/titles rather than true live thumbnails. Hidden clients continue committing frames, so live thumbnails can be added without redesigning the state model.
2. QEMU tablet/pointer injection still did not affect the guest, but QEMU guest-agent command execution validated application launching and compositor stability; screenshots were captured through the QEMU monitor.
3. Cupertino Settings now launches and renders in the final live image and is bridged functionally, but it is still not a fully rewritten Cutefish-native settings UI.
4. Darling and Wine/umu compatibility layers are implemented as package/launch/registration bridges, but real application compatibility smoke tests have not run inside the VM.
5. File-manager tags/gallery/shelf depth and the custom agent decoration-scene/ask-user/Agent Desktop requirements need more implementation work beyond the currently validated upstream computer-use server.
6. RAM is now measured, but install-time and a full ten-app session are not.
7. QEMU wall-clock boot time still misses the 45 s target even though systemd userspace startup is now 8.174 s.
8. CI is configured, but because every push starts a long package matrix, final end-to-end CI completion still needs to settle after the last commit.

## Comparison with reused implementation branches

| Area | Reused branches | This scratch branch |
|---|---|---|
| Lineage | Prior agents' implementation copied forward | Fresh implementation from the requested base plus direct upstream imports |
| Cutefish source | Previously curated implementation | Direct upstream monorepo import with pinned commits |
| Integration | Mixed quality; some detached models | New shell modules are compositor components using real shell windows and D-Bus |
| Evidence | Prior screenshots/builds | Fresh local package builds and QEMU ISO boot screenshots |
| Old tree | Retained | Old Arch/Hyprland/Quickshell implementation removed after replacement boot |

## Final validation addendum

Final crash validation produced two real compositor fixes:

1. Nested window configure scopes no longer abort the compositor; nested scopes now coalesce into the outer configure.
2. Stage Manager window-add/remove/activation refreshes are deferred onto the event loop. Direct refresh recursion previously caused a stack-overflow crash when a second window appeared.

The fixed compositor package was installed into the live validation VM. Two simultaneous Cutefish Terminal windows then ran without a new compositor crash or coredump, and the Stage Manager strip appeared beside the active terminal. The older crashes visible in `coredumpctl` are from the unfixed compositor binary and predate the patch validation.

Final measurements from the patched live VM:

- `systemd-analyze`: **10.556 s total**, graphical target after **8.174 s** userspace. The earlier long systemd startup was caused by waiting for an unavailable zram device; removing that package fixed it.
- QEMU wall-clock live-image boot to desktop remains slower (about 138 s) because it includes firmware/boot-menu/kernel/live-squashfs startup before systemd and software rendering; the systemd userspace target itself now passes the 45 s budget.
- Compositor PSS after a fresh session was about **196 MB**; after opening/closing windows it measured about **227 MB** in llvmpipe software rendering.
- Whole VM memory with two terminals and shell services was about **881 MB**, within the 1 GB ten-app/session target, though not a full ten-app measurement.
- Cutefish process-group PSS after closing test windows was about **388 MB**, including the file-manager desktop, services, polkit agent and shell processes—not just the compositor.

Additional screenshot:

- `docs/shots/stage-manager-two-terminals.png` — two terminals, stable compositor, Stage Manager proxy strip, dock, Island and desktop widgets

## Final corrected ISO evidence

The final ISO containing both compositor crash fixes was rebuilt and booted after validation:

- file: `os/cutefish/packaging/iso/nexiloopos-debian-13-amd64-final5.iso`
- size: about **1.97 GiB**
- SHA-256: `fdba5759ccc66f2df2f53dc0aa6c0fb7d210ac8b6854c74765385b0e8af63a88`
- QEMU/KVM live boot reached the graphical session
- `systemd-analyze` in the final image: **10.618 s total**, graphical target after **8.209 s** userspace
- the compositor PID remained unchanged after opening two simultaneous terminal windows: no compositor crash or new coredump
- whole-VM memory during that multi-window test was about **823 MB used** in a 2 GB VM
- the Rust nexiloop Terminal launched on the Cutefish Wayland session and rendered its terminal surface, custom traffic lights and working shell prompt through the compositor's standard background-effect protocol path
- Cupertino/nexiloop Settings launched and rendered its Appearance/material controls, including Normal/Acrylic/Liquid Glass choices

Final screenshots:

- `docs/shots/final-live-desktop.png` — corrected final ISO live desktop
- `docs/shots/final-multiwindow-stable.png` — multi-window compositor stability validation
- `docs/shots/nexiloop-terminal-final.png` — Rust nexiloop Terminal running on Cutefish Wayland
- `docs/shots/cupertino-settings-final.png` — Rust/Cupertino Settings Appearance page running on the live desktop

## Final assessment

The scratch branch now has a real booting Debian 13/Cutefish nexiloopOS live image built entirely in this session from the branch's own source and packaging. It is a substantial end-to-end implementation, not a mock-up. However, it is not honest to call every masterplan budget and deep feature 100% complete: the performance targets, some deep file/agent surfaces, true Stage Manager thumbnails, compatibility smoke tests and parts of the settings UI remain open.

## nL visual completion pass

Final6 ISO: SHA-256 `e257e3ddb17d3dc4caaca04ea0130083def0253d2969ace4bba8f8e6875c7cc8`, 2,105,671,680 bytes. It boots with the nL Plymouth logo and `starting nexiloopOS`, uses the supplied dark wallpaper by default, starts dark mode, and shows the nL notch pill, branded installer, exact Cutefish Files/Settings surfaces, Terminal (Basic) and the distinct Rust nexiloop Terminal in the dock. Validation in QEMU: systemd userspace graphical target 8.325 s; whole VM use during app validation 847 MB; compositor PSS about 260 MB in llvmpipe. Screenshots: `nl-boot-sequence.png`, `nl-live-desktop-installer.png`, `nl-both-terminals.png`, `nl-cutefish-settings.png`, `nl-cutefish-files.png`, `nl-notch-expanded.png`, `nl-control-center.png`. The control-center bridge opens the native panel, but the expanded island can overlap it in the QEMU screenshot; that z-order/focus interaction still needs polish. Deep masterplan gaps previously listed remain honestly open.


## Final visual surface pass

Final8 ISO: SHA-256 `0f564789ba017a1208088ea9e3a3463de8d91b8a6144bb7f633d011c014dee57`, 2,105,671,680 bytes. It adds the corrected Cupertino-style Control Center and the rebuilt notch dashboard after the user rejected the earlier unchanged surfaces. The compositor Control Center is now an asymmetric panel: Wi‑Fi/Bluetooth/Microphone cards on the left, a tall media tile on the right, circular toggles, Focus, and full-width Display/Sound sliders that remain visible in a disabled state when VM hardware is absent. The notch expanded Home view now shows four real data cards for live activity, media, clipboard and system state. The Ask browser is visibly branded `nexiloop Ask`, and Setup uses `Welcome to nexiloopOS`.

Separate screenshots for each captured surface are in `docs/screenshots/final8/`:

- `surface-01-live-installer.png`
- `surface-02-notch-dashboard.png`
- `surface-03-control-center.png`
- `surface-04-spotlight.png`
- `surface-05-notification.png`
- `surface-06-stage-manager.png`
- `app-01-files.png` through `app-13-setup.png`

The screenshot set was captured in QEMU/KVM using the hot-installed final compositor/apps package, then the Control Center, Ask, Setup, notification and Stage Manager surfaces were recaptured. Final8 itself was also booted directly in QEMU/KVM; the installer desktop appeared and the notch dashboard/Control Center screenshots were recaptured from that final ISO, validating the actual rendered compositor UI rather than compile-only success.

Remaining honest gaps are unchanged: this is not yet the full deep masterplan notch inventory, Stage Manager still lacks true live thumbnails, setup preference propagation is incomplete, and the compatibility layers still need real app smoke tests.

## Wallpaper-option validation preservation

The two additional user-supplied wallpapers are now preserved as future selectable system wallpaper sources without rebuilding the ISO:

- `os/cutefish/wallpapers/sources/wallpaper-12.jpg` — blue emperor/statue wallpaper
- `os/cutefish/wallpapers/sources/wallpaper-13.jpg` — pastel feather wallpaper

They were imported only into the live final8 session for validation, as requested, and captured across 25 individual shell/application surfaces each. Evidence is preserved in:

- `docs/screenshots/wallpaper-options/emperor/`
- `docs/screenshots/wallpaper-options/pastel/`
- `docs/screenshots/wallpaper-options/emperor-contact-sheet.png`
- `docs/screenshots/wallpaper-options/pastel-contact-sheet.png`

The earlier centered boat-wallpaper validation is also preserved in `docs/screenshots/wallpaper-options/boat/`; the generated centered test image is preserved at `docs/wallpaper-validation/boat-center.jpg`. The lock screen still reaches `Locked` but renders black in QEMU, so those captures are evidence of that unresolved rendering issue rather than successful lock-screen visuals.
