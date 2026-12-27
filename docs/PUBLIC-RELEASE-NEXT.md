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

## Release

Built from `341546e48` in [CI run 52011646086](https://github.com/PupppyLoverr/Infi-AI/actions/runs/52011646086) (packages: run 52011613615); both ISOs re-checked against their `.sha256` after download.

| ISO | Size | SHA-256 |
|---|---|---|
| amd64 | 1,028,653,056 B (981 MiB) | `65adec5209b4e5b75f8725fa5abf2877e6eb9e5112623f5f612e2929852eb2c5` |
| arm64 | 1,047,601,152 B (999 MiB) | `b67bfc457e937f2cbe6f0d5d31a391a4d94e06e6cf98c9757b54b6f0ab8085f7` |

- amd64 UEFI install (KVM, real installer service): PASS in 40.2 s; root LUKS2; firewall enabled at boot on the
  installed disk; installed boot asks for the passphrase at GRUB and reaches the login screen; installed root 2,263 MB.
- Desktop scenarios (amd64, KVM, software rendering): every set passed.
- arm64 (QEMU `virt`, AAVMF, TCG, `-cpu cortex-a72 -smp 2 -icount shift=1,sleep=off`): live desktop reached.
  With `-cpu max -smp 4` it stayed on the boot splash. Emulation only.
- vouy 0.1.42 and libsecret-tools in both package manifests; no nL Intelligence or Canvas package.

## Measurements against the goals (amd64, llvmpipe, from the scenario run)

| Goal | Measured | Status |
|---|---|---|
| Idle RAM 50–200 MB | 407 MB session PSS | missed |
| About 1 GB with ten apps | 1,304 MB session PSS | missed |
| System 600 MB–1 GB | ISO 981 MiB; installed 2,263 MB (du) | ISO met, install missed |

CPU idle / ten-app figures were not captured by this run.

## Not verified yet

- No physical ARM hardware was tested.
- Windows 11 and Omarchy guests need the user's own ISO; macOS guests need an Apple host. Neither was booted here.
- vouy ships preinstalled from [PupppyLoverr/vouy `codex-fixes` 28c9ca4](https://github.com/PupppyLoverr/vouy/commit/28c9ca44020812faa883e52439aade4e83c4c46f) (engine package 0.1.42, `/usr/bin/vouy` only, hash-pinned). Checked on Debian 13 amd64 in a container: installs, `vouy ask` runs, `VOUY_OFFLINE=1` refuses non-local models. It reports its version as 0.0.20. arm64 package not run outside the ISO. Upstream mohameodo/vouy is still at a99824596.
- CPU use against the goals was not measured.

## Known issue in the release ISOs (fixed after)

nexiloop Terminal in the `341546e48` ISOs opens as a blank glass window: its side panel script stopped at start-up (`ui.each` needs a `ui.state` list). The desktop scenario test passed it because it only checked that a window appeared. Fixed in `209d76afd`, checked by running the fixed binary in the release amd64 live session (prompt, side panel, palette, vouy agent mode all render). The fix ships in the `c1944649c` ISOs below.

## Release with the Terminal fix

Built from `c1944649c` in [CI run 52058321818](https://github.com/PupppyLoverr/Infi-AI/actions/runs/52058321818) (packages: run 52058287546); both ISOs re-checked against their `.sha256` after download.

| ISO | Size | SHA-256 |
|---|---|---|
| amd64 | 982 MiB | `71c5ddc3c7c9cdff274eda294a2aa4c1554cd8b7a7b4347f09342abf289590cd` |
| arm64 | 1,000 MiB | `f340915f23908de4645cb6977cc26c9af988797831e2343a695088ddb1647303` |

- Encrypted install (default): PASS in 52.3 s; root LUKS2; installed boot reaches the login screen.
- Unencrypted install (advanced option, `nexiloop.encrypt=0`): PASS in 38.1 s; root not encrypted.
- Firewall after reboot, both installs: the installed system's first boot wrote the loaded `inet nexiloop_firewall`
  table (with `policy drop` inbound) to `/var/lib/nexiloop/firewall-loaded.nft`; the test read it back from the disk.
- arm64 (QEMU `virt`, AAVMF, TCG, `-cpu cortex-a72 -smp 4`): live desktop and installer reached. Emulation only.
- The Terminal desktop scenario now fails on a Terminal script error instead of passing on an empty window.
- Desktop scenarios (amd64, KVM, software rendering): every set passed, including the stricter Terminal check.
- RAM (same run): idle session 404 MB PSS, ten apps 1,265 MB PSS; both above the 200 MB / 1 GB goals.
