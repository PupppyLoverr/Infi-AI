# nexiloopOS public release (next): status

Branch `consolidation/nexiloop-public-release-next`, cut from `consolidation/nexiloop-public-release`
at `98d04993f`. No branch was deleted, merged or rewritten; donors were ported from piece by piece.
Debian 13 (trixie) + Cutefish. Size, RAM and CPU figures are goals, reported as measured.

## What changed

| Area | Change | Evidence |
|---|---|---|
| Settings | Cutefish Settings is the one Settings app; Dock page offers macOS Dock (default), Windows Taskbar, Windows 12; legacy `taskbar` migrates; notch show/hide per layout, shown by default | 167/167 Settings tests |
| Windows taskbar | A real taskbar (Start, pins, task switching, tray, clock, auto-hide), not a Dock alias | compositor build + tests |
| Notch | Grok's look unchanged; `[Island] Enabled` and `Show{Macos,Windows,Unified}` applied live; no hit target when hidden | notch-freeze passes with `notch-freeze-exception:` commit |
| nL Intelligence | Absent: no package, service, setting, download or autostart | tree search |
| Control Centre | Dock glass, neutral and slightly darker: no blue cast on any wallpaper | `panel_style.cpp` |
| Browser | Hi-Fi is the default browser (http/https/html/xhtml); Ask stays as fallback; tab sleep, live-tab cap, memory saver, CPU rendering without a render node | Hi-Fi tests in CI |
| Notes | Latest Notes from the base | package build |
| Terminal | Settings (theme, font size, scrollback, shell, provider), themes, terminal/chat switch keeps the PTY, side panel (browser, changed files with read-only diffs, file tree), vouy as one provider | 25 tests; release binary 29 MB (about 10 MB compressed) |
| Encryption | LUKS2 root by default (account password, PBKDF2 for GRUB), random-key encrypted swap; advanced unencrypted opt-out with warning | 40/40 installer tests; CI install test opens the LUKS root |
| Firewall | nftables `inet nexiloop_firewall`, on at boot, inbound drop with replies/loopback/DHCP/mDNS/guest bridges allowed; other tables untouched; Settings → Privacy toggle via Polkit | enable/disable/status run locally |
| Omarchy-style | Web apps (`nexiloop-webapp`), Timeshift restore point before every apt run (`nexiloop-snapshot`) | run locally |
| Agent sandboxes | `nexiloop-agent-vm`: Linux, Omarchy (its ISO), Windows 11 (user's ISO, TPM + Secure Boot), macOS (Apple hosts only); screen, input, guest shell, exchange folder, build cache, snapshots, network on/off, human takeover/handback; agents drive it through the computer-use MCP, which refuses view/takeover/handback | Linux guest booted and driven locally |
| vouy | Setup Assistant opt-in per capability; Settings → Privacy → vouy (revocable, Stop, offline); audit log; Terminal provider, Spotlight, shortcut, Files "Ask vouy", Hi-Fi page agent, Agent Desktop MCP. No service, no autostart, no host shell or admin rights | wrapper run locally |

## Not verified yet

- Final amd64 and arm64 ISOs from this branch, their checksums, encrypted install + reboot in CI.
- arm64 runs only under QEMU; no physical ARM hardware was tested.
- Windows 11 and Omarchy guests need the user's own ISO; macOS guests need an Apple host. Neither was booted here.
- vouy: the nexiloopOS contract (`vouy ask`, `VOUY_OFFLINE`, libsecret keys, Debian packages) is not yet in vouy's `codex-fixes`; vouy is installed on demand from vo.uy and its commit at build time is recorded in the ISO manifest.
- RAM, CPU and size against goals on this branch: measured after the ISO builds.
