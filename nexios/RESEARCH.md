# NexiOS research report

Research date: 2026-12-01. Sources were checked through web search and official pages where available. This report distinguishes documented shipping features from unavailable or unverified material. No proprietary source, artwork, trademarks, or exact protected implementations were copied.

## Executive findings

1. **Android 16 is the practical base line.** Android 16 adds notification auto-grouping, progress-centric/live-update notifications, predictive back, adaptive app requirements, desktop windowing work, custom keyboard shortcuts, and taskbar overflow. These features directly map to NexiOS notification grouping, Nexi Dynamic, tablet windowing, and keyboard/pointer requirements.
2. **Apple's current direction validates materials and continuity, not copying.** iOS/iPadOS 26 documentation describes Liquid Glass, adaptive lock-screen time, spatial scenes, fluid window resizing, improved iPad windowing, and continuity-oriented workflows. NexiOS should adopt the underlying principles — legible adaptive translucency, spatial consistency, continuity — while keeping an original graphite/accent language.
3. **One UI is the strongest reference for practical tablet/feature density.** Samsung documents Now Brief/Now Bar, multimodal AI, DeX improvements, WQHD external display options, split-screen refinements, Quick Share integration, and form-factor-specific UX. NexiOS should prioritise useful controls and tablet multitasking over visual novelty.
4. **OxygenOS and ColorOS emphasise responsiveness.** OnePlus and OPPO market parallel/unified rendering, animation continuity, AI assistance, lock-screen personalisation, quick-settings customisation, and performance tuning. The useful engineering lesson is interruption-safe motion and measured performance, not vendor claims.
5. **Nothing OS shows the value of restraint.** Nothing OS 4.0 emphasises cleaner icons, coherent components, smoother interaction, Extra Dark Mode, pop-up view, 2×2 quick settings, widget limits, lock-screen live updates, and Glyph integration. NexiOS uses restraint, monochrome structure, and one accent as state.
6. **A full OS build is materially large.** AOSP currently documents 400 GB free disk and 64 GB RAM for checking out and building the Android latest release branch. This is a hard environmental blocker for the VM used in this run.

## Source index

| Topic | URL | Access date | Evidence used |
|---|---|---:|---|
| Android 16 consumer features | https://www.android.com/articles/android-16-features/ | 2026-12-01 | Auto-grouped notifications, live updates, predictive back, haptic sliders, desktop windowing, keyboard shortcuts, taskbar overflow |
| Android 16 developer summary | https://developer.android.com/about/versions/16/summary | 2026-12-01 | Predictive back changes, progress-centric notifications, edge-to-edge/adaptive behaviour |
| Android 16 developer blog | https://android-developers.googleblog.com/2025/06/android-16-is-here.html | 2026-12-01 | Major/minor SDK release model, Material Expressive timing, adaptive apps |
| AOSP requirements | https://source.android.com/docs/setup/start/requirements | 2026-12-01 | 64-bit x86, 400 GB disk, 64 GB RAM, Ubuntu/glibc requirements |
| AOSP source download | https://source.android.com/docs/setup/download | 2026-12-01 | `repo init --partial-clone --no-use-superproject -b android-latest-release` workflow |
| AOSP build targets | https://source.android.com/docs/setup/build/building | 2026-12-01 | Cuttlefish-style target naming such as `aosp_cf_x86_64_only_phone` |
| iPadOS 26 features PDF | https://www.apple.com/os/pdf/All_New_Features_iPadOS_26_Sept_2025.pdf | 2026-12-01 | Liquid Glass, adaptive time, spatial scenes, fluid app resizing/windowing |
| iOS 26 features PDF | https://www.apple.com/os/pdf/All_New_Features_iOS_26_Sept_2025.pdf | 2026-12-01 | Liquid Glass controls/tab bars, adaptive lock screen, in-place alerts, bottom search |
| iPadOS 26 announcement | https://www.apple.com/newsroom/2025/06/ipados-26-introduces-powerful-new-features-that-push-ipad-even-further/ | 2026-12-01 | iPad windowing and design direction |
| OxygenOS 16 | https://www.oneplus.com/global/oxygenos16 | 2026-12-01 | OnePlus AI, Mind Space/Gemini direction, Private Computing Cloud claims, Plus Key |
| OxygenOS 16 launch FAQ/video | https://www.oneplus.com/uk/launch/oxygenos16 and https://www.youtube.com/watch?v=aPBGL92Tixc | 2026-12-01 | Flow Motion, lock-screen personalisation, motion photos/video lock screens |
| Samsung One UI 8 rollout | https://news.samsung.com/global/samsung-begins-official-rollout-of-one-ui-8-to-galaxy-devices | 2026-12-01 | Multimodal AI, form-factor UX, proactive suggestions |
| Samsung One UI 8 support | https://www.samsung.com/latin_en/support/mobile-devices/one-ui-8-upgrade-with-android-16/ | 2026-12-01 | Now Brief/Now Bar, Quick Share in quick settings, DeX resolution/rotation/widgets, split-screen refinements |
| Nothing OS 4.0 release | https://nothing.community/d/47265-nothing-os-40-general-release | 2026-12-01 | Coherent icons/components, Extra Dark, pop-up view/dual windows, 2×2 quick settings, lock-screen live updates |
| Nothing support | https://support.nothing.tech/hc/en-us/sections/40129800990865-Product-Feature | 2026-12-01 | Glyph interface, Essential Space/key behaviour and caveats |
| ColorOS 16 product page | https://www.oppo.com/en/coloros16/ | 2026-12-01 | Luminous Rendering Engine, Trinity Engine, seamless animation/performance claims |
| ColorOS 16 AI article | https://www.oppo.com/en/newsroom/stories/oppo-find-x9-series-coloros-16-ai/ | 2026-12-01 | AI Recorder transcription/summary, AI Writer, imaging tools |

## Platform comparison matrix

| Category | Apple iOS/iPadOS 26 | One UI 8 | OxygenOS 16 | Nothing OS 4.0 | ColorOS 16 | NexiOS decision |
|---|---|---|---|---|---|---|
| Visual tokens | Liquid Glass, adaptive translucency, spacious type | Feature-dense but increasingly form-factor aware | Smooth motion, bold personalisation | Restrained monochrome identity, coherent icons | Polished translucent materials | Graphite structural surfaces, one accent as state, restrained glass with legibility guard |
| Lock screen | Adaptive time, spatial scenes, Live Activities | Now Bar, widgets, AI glanceability | Motion photos/video, fonts/colour/size customisation | Live updates, cleaner password UI | Personalised always-on/control surfaces | Adaptive clock, privacy-hiding notifications, contextual activity, honest hardware capability labels |
| Contextual activity | Dynamic Island/Live Activities | Now Bar | Fluid animations and live alerts | Glyph/live updates on supported hardware | System-level live activity surfaces | **Nexi Dynamic**: expandable activity object for media, timers, AI, Connect, transfers |
| Notifications | Grouping, summaries, privacy-aware previews | Now Brief, actionable AI surfaces | Larger icons, customised shade | Cleaner, glanceable, less noise | Rich control/notification polish | Grouped notifications, sensitive-content hiding, per-app controls, no fabricated history |
| Quick settings | Control Center liquid controls | Quick Share and deep device controls | Customisable panel and performance modes | 2×2 tiles, minimal clarity | Glass-like control centre | Unified control centre with real prototype state and custom tile ordering |
| Launcher/home | Refined grid/widgets, bottom search in apps | Deep personalisation, Good Lock ecosystem | Strong lock/home personalisation | Minimal icons, hidden apps, widget discipline | Flexible personalisation | Custom grid, widget shelf, drawer search, icon treatments, wallpaper-derived accent plan |
| Multitasking/tablet | iPadOS fluid windowing, Stage Manager heritage | DeX, split-screen improvements, external displays | Parallel processing, large-screen adaptations | Pop-up View/Dual Windows | Smooth split/floating experiences | Tablet dock/taskbar, split-view prototype, adaptive density; no unverified external-display claim |
| AI | Apple Intelligence ecosystem integration | Gemini Live, multimodal Galaxy AI | Mind Space + Gemini, Plus Key | Essential Apps/Space, AI-generated widgets | AI Writer/Recorder/imaging | Provider abstraction, deterministic local test double, explicit network consent, cancellation/history controls |
| Privacy | Permission transparency, on-device positioning | Galaxy AI/privacy controls and Knox ecosystem | Private Computing Cloud claims | Minimal data posture | AI/privacy utilities | Permission centre, sensitive notifications, no analytics default, explicit incomplete-boundary labels |
| Cross-device | Continuity, clipboard, Handoff, AirDrop | Quick Share, DeX, Galaxy ecosystem | Device integration direction | Limited ecosystem but strong accessory identity | Cross-device capabilities | Nexiloop Connect protocol boundary, pairing/revocation/capabilities, no fake LAN transport |
| Performance | Tight vertical integration | Feature richness balanced by Samsung tuning | Flow Motion/parallel processing marketing | Speed and coherence focus | Luminous/Trinity rendering claims | Measure bundle/runtime evidence only; never claim unmeasured OS memory/thermal results |

## iOS 27 note

No reliable official iOS 27 feature documentation was available through the sources checked in this session. This report therefore uses shipping/documented iOS/iPadOS 26 material and does not present rumour as fact.

## Infi-AI / Nexiloop ecosystem audit

Repository inspected locally at `/home/ubuntu/repos/Infi-AI` (`https://github.com/PupppyLoverr/Infi-AI`), default branch `main`, with full git history fetched. The repository currently identifies the desktop product as **Solyra OS** (working name), not NexiOS. Relevant branches include `origin/main`, `origin/nexiloop-debian-cutefish`, `origin/antigravity/macos27-droppy-liquid-glass`, `origin/cursor/solyra-liquid-glass-complete-9915`, and many experimental Devin/Cursor branches. `nexiloop-debian-cutefish` has the broadest tree (`os`, `third-party`, expanded docs/assets), while `main` is the active consolidated baseline.

### Current desktop stack observed

- Fedora bootc/container-image base direction, with Debian/Cutefish exploration on branches.
- `comp/`: a large vendored/forked niri compositor tree.
- `shell/panel/`: Rust shell panel with island/notch, dock, launcher, lock, notifications, material rendering, agent task UI, media, widgets, clipboard, and workspace state modules.
- `apps/`: zgx-based desktop apps including Settings, Files, Terminal, Browse, Setup, and shared UI.
- `agent/`: agent runtime pieces, permission hooks, sandbox/wrap work, opencode bridge.
- `crates/`: shared setup/config/token crates.
- `web/`: Tauri/React web shell.
- `tests/drive/`: QEMU drive harness.

### Reusable Nexiloop engineering assets

| Asset | Reuse decision for NexiOS |
|---|---|
| “Accent is a state, never decoration” | Adopted in NexiOS design tokens |
| Material model: Solid/See-through/Glass/Acrylic with legibility adaptation | Adapted as Solid/Translucent/Glass prototype materials; no acrylic copy |
| 4 px spacing grid and strict radii discipline | Adopted |
| Agent honesty rules: no simulated runtime, report exactly what events say | Adopted across Nexi AI, Connect, updater, browser, telephony |
| Agent task event contract (`started`, `milestone`, `approval_request`, `blocked`, `finished`, `failed`) | Useful future shared ecosystem protocol; not directly reused in the web prototype |
| zgx/Rust desktop shell code | Not transplanted; desktop-specific and not suitable for Android UI |
| Desktop wallpapers/branding concepts | Not copied into NexiOS prototype; mobile identity remains distinct |
| THIRD_PARTY notices and licence inventory practice | Adopted as a required documentation pattern |

### Risks and limitations found

- The desktop codebase is Linux/niri/zgx-specific; forcing it into Android would create a false architecture.
- `Infi-AI/LICENSE` is Apache-2.0 text but names Vercel, Inc.; ownership/applicability should be clarified before copying substantial code verbatim.
- Several UI branches are experimental and overlapping; branch names alone are not evidence of completeness.
- Some agent integrations are fixture-tested or documented contracts rather than production-verified services.
- No modification was made to `Infi-AI`; NexiloopOS/Solyra remains independent.

## Feature implementation matrix

| Feature | Platform evidence | User problem | NexiOS implementation in this run | Status |
|---|---|---|---|---|
| Grouped notifications | Android 16 auto-grouping; iOS grouping | Notification clutter | Grouped shade, quick actions, sensitive hiding | Implemented and verified in prototype |
| Live contextual activity | Android progress-centric notifications, Apple Live Activities, Samsung Now Bar, Nothing live updates | Users need glanceable ongoing tasks | Nexi Dynamic for media/timer/AI/Connect/transfer | Implemented and verified in prototype |
| Fluid but restrained material | iOS Liquid Glass, ColorOS translucency, Nothing restraint | Beauty without illegibility | Glass/translucent/solid material modes, reduced transparency | Implemented and verified in prototype |
| Tablet multitasking | iPadOS windowing, Samsung DeX/split, Android desktop windowing | Large screens need parallel work | Tablet-adaptive shell, taskbar, split app view | Partially implemented |
| System AI | Galaxy/OnePlus/ColorOS/Apple directions | Assistance without hidden data flow | Provider interface + deterministic local test double, cancellation/history/disclosure | Implemented and verified as test double; real inference blocked |
| Cross-device connectivity | Apple continuity, Quick Share, ecosystem features | Move files/state across devices | Connect pairing/trust model and protocol validators over local fixture boundary | Partially implemented |
| Direct messaging | Apple Messages/Samsung continuity references | Native communication | Local direct-message threads and transport disclosure | Partially implemented |
| Full AOSP product image | AOSP documentation | Bootable real OS | Not built: workstation fails official disk/RAM requirements | Blocked |
| GMS/Play Store | Google licensing/certification requirements | App compatibility/users expect Play | Not included, not claimed | Blocked/licensed external dependency |

## Research-to-engineering rules adopted

1. Prefer fewer controls that change real state over many decorative controls.
2. Treat translucency as a legibility problem, not a visual trick.
3. Make AI provider/network state visible before use.
4. Treat pairing and revocation as first-class security operations.
5. Never copy a proprietary implementation; implement the interaction principle in Nexi's own shape language.
6. Label incomplete integrations inside the product, not only in documentation.
