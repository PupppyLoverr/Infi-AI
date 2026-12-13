# nexiloopOS 1.0 — public beta

This beta is based on Debian 13 and a Cutefish-backed Wayland desktop. These notes describe
what is on the release branch, not a completed release: final ISO artifacts and install
verification are still pending. See the [release plan](RELEASE-PLAN.md) for the checklist.

## What’s included

- **Notch and desktop materials:** The original Grok notch adds Frosted Glass alongside Black,
  Liquid Glass and Acrylic. Adjust Liquid Glass and Frosted Glass separately in Settings, with
  a live notch preview. Appearance also has material controls for the Dock, menu bar, panels
  and desktop widgets.
- **Control Centre:** Floating Liquid Glass tiles put connectivity, microphone, media, Focus,
  screenshot and lock actions in one place, with dedicated Display and Sound sliders.
- **Lock and login:** The overlapping boot logo and greeting are gone. Choose Big Clock,
  Banner, Corner or Glass Card, among other styles, and customise the clock, wallpaper blur
  and widget line. The login screen follows the selected style.
- **Desktop and Dock:** Choose a Dock, Taskbar or Minimal layout. Resize and reorder widgets
  for notes, reminders, music, battery, system and disk usage, world clocks, photos and Hi-Fi,
  alongside the existing clock, calendar and weather.
- **Terminal and Notes:** The native nexiloop Terminal includes a nexiloop colour scheme.
  nexiloop Notes is based on Quiet 0.2.11 and includes rebranded English and Simplified Chinese
  guides. Fresh installs use a `nexiloop Notes` library; existing libraries stay in place.
- **Browser and agent tools:** Hi-Fi includes sleeping tabs. nL Intelligence and nL Canvas add
  assistant and interactive Canvas surfaces, alongside a separate Agent Desktop.
- **Mac and Windows apps:** The Store has Mac Apps and Windows Apps sections. Hex Fiend and
  Notepad++ were installed and opened in the VM; this does not establish broad compatibility.
- **Idle work:** Xwayland exits after an idle grace period and restarts when needed. Desktop
  widgets repaint when their content changes and update less often when covered.

## Performance

<!-- PERF TABLE -->

## Known limits

- **Branding and settings:** The source-built app help and description sweep is incomplete,
  including installer and compositor tools. Stock Cutefish apps still need a check of window
  titles, About dialogs and launchers; stock packages do not receive the source-tree renames.
  Some help text, audio stream names and the icon theme name still say Cutefish. “Settings” and
  “System Settings” are separate apps. The updated live-user display name still needs a fresh ISO check.
- **Lock and login:** The Settings lock-screen preview and logind-triggered unlock are
  implemented but not verified live. The VM did not verify battery or song on the lock-screen
  widget line.
- **Control Centre:** The final glass, icons and slider refinements passed the compositor tests
  but have not been visually verified in the VM.
- **RAM and CPU:** On-demand startup for Store catalog, Agent Desktop, nL Intelligence broker,
  weather, phone pairing and printers remains open. Shared blur buffers and releasing buffers
  for hidden surfaces, the idle timer audit, post-startup daemon trimming, and zram/swappiness
  review are still open. An earlier VM comparison is recorded in the
  [test report](consolidation/TEST-REPORT.md); the final release still needs a like-for-like
  before/after comparison over three boots per image.
- **Hi-Fi:** Five tabs with four asleep used about 300 MB in the recorded run, above the 100 MB
  goal. Re-measurement of blank and sleeping tabs is pending. Dark theme, compact sidebar,
  Memory Saver switch, import and real-model use still need live verification.
- **Terminal:** Tabs, splits, glass readability, selection and scrollback still need polish.
  Startup time, RAM and scroll throughput still need measurement; the Agents sidebar's empty
  and running states still need live checks.
- **Notes:** Two bundled guide screenshots still say Quiet. The stripped binary is about
  115 MB from Cargo's release profile, not the size-optimised `dist` profile. First-open RSS was
  about 260 MB in a software-rendered VM. The global Quick Note shortcut is unsupported on Linux.
- **Desktop customisation:** Widgets stay in a column, and new widgets are added from Settings
  rather than a desktop gallery. Dock style previews are not available. Setup Assistant does
  not yet offer notch material, lock style, dock style or light/dark choices.
- **App compatibility and Store:** Separate Windows C: drives use 0.8–1.4 GB each; sharing
  unchanged system files is not implemented. The first use of a 32-bit Windows app can require
  a roughly 300 MB download. `.msi`, `.pkg` and `.app` associations have not been exercised in
  the VM. Real Flathub transactions remain unverified.
- **Agent features:** nL Intelligence voice and nL Canvas Save, Pin and Export still need
  live verification.
- **Hardware and release checks:** arm64 live boot spends minutes in `live-config` under emulation;
  it is not known whether this occurs on hardware. Physical hardware, real Wi-Fi and Apple
  Silicon remain untested. The final image still needs passing unit suites and amd64/arm64 OS
  CI (Vercel excluded), blank-disk installs and reboots on both architectures, screenshots of
  every surface, and publication of the ISOs, checksums, manifest and measured performance.
  Record any further issues found during verification in the release plan.
