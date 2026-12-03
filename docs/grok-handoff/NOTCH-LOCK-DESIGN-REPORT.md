# nexiloopOS: Notch (Dynamic Island), Lock Screen and Distro Design Report

*Analysis and recommendations only. No code was changed. Written 3 Dec 2026 (AEDT) against local `grok-master-rewrite` (014b63bb) and `origin/antigravity/macos27-droppy-liquid-glass`.*

Reference images: `/workspace/infi-ai-design/refs/ref-01.png` … `ref-28.png` (Aarav's 28 attachments, in order).
Zoomed crops: `/workspace/infi-ai-design/crops/`.
Antigravity demo shots used for comparison: `git show origin/antigravity/macos27-droppy-liquid-glass:demo/<name>.jpg`.
Our current shots: `/workspace/infi-ai-screens/6.5-island-*.png`, `6.8-lock-layout-*.png`.

---

## 0. TL;DR

* **Yes, keep the Cutefish stack, and run the notch as its own small process.** The best option is **not Quickshell**. It's a standalone `nexiloop-island` client written in C++20 on the **cutefish-toolkit** we already ship. That's the same Skia toolkit Calculator, Files and the polkit agent use, and `libcutefish-toolkit.so` (9.4 MB) is already on the ISO. The toolkit already binds `cutefish-surface-blur-v1` (glass), and it has D-Bus clients for audio, BlueZ and UPower.
  * **Marginal disk: about 1.5–3 MB** (binary plus SVG icons plus shaders), well inside 5–10 MB. **RAM: about 20–35 MB on a GPU** (shared toolkit pages), or about 45–55 MB on llvmpipe, judging by the polkit agent, a toolkit client at 56 MB PSS in `evidence/budgets.txt`.
  * It needs **one compositor change**: a new surface role, "island/overlay" (cutefish-shell-v2, or a minimal wlr-layer-shell). Today the compositor only offers a `desktop` role to one trusted client, and has **no wlr-layer-shell and no ext-session-lock**.
* **Quickshell is feasible but worse here.** It adds about 9–10 MB on disk: quickshell 0.3.2 is 6.1 MB installed (Arch), cpptrace is about 1 MB, and the missing QML modules are about 2.1 MB, because Qt6 Quick/QML is already on the ISO. But it costs about **100–230 MB RAM**; the spec §10 measured Quickshell at ~228 MB on a GPU. It isn't packaged for Debian trixie, it needs wlr-layer-shell that we don't have, its lock screen would need ext-session-lock, and it contradicts spec decision D10 ("retire Quickshell/QML").
* **The lock screen must stay inside the compositor** (`src/auth/`) for security. It should share a "media scene" library with the island so the art, lyrics and queue look identical.
* Our current island **has the features but not the look**. It has a text tab bar of 11 labels, no album art, text-only widget cards, a wide black bar for compact activities, and lock layouts drawn over the wallpaper with no art or controls. The antigravity QML is much closer to the refs and is the best **behavioural spec** to port from. Its geometry numbers aren't exact to the refs, though: its media card is 384×164 (2.34:1), while ref-03 measures about 1.89:1.

---

## 1. Image-by-image analysis

Measurements are in **image pixels** at each screenshot's own scale. Ratios and radii are relative, so use them as proportions. Colours were sampled with PIL; the median or most vivid pixel is shown.

### ref-01: Lock screen, Full Art (album "Please Please Please"), with the hardware notch
* **Frame:** a MacBook with a camera notch at top-centre: a black pill about 16×6 px at 475 px wide. The whole screen is the album art (a blue sky and the artist), full-bleed.
* **Clock:** a single line, top-centre, just under the notch: `19:33` (bold, white) and `Sun, 22 Nov` (regular, about 70% white). Both sit on the same baseline at the same size. Apple calls this the "Vision Clock".
* **Control cluster:** lower centre, about 32% of the screen width, over the art with no visible panel. That's "translucent Liquid Glass controls": the glyphs are white with a soft shadow.
  * Row 1: title `Please Please Please` (semibold) and artist (regular, secondary), with ☆ and ⋯ on the right.
  * Row 2: a scrubber with a white fill and a white track at 30%, elapsed `1:23` on the left and remaining `-1:42` on the right (tiny, tabular).
  * Row 3: shuffle, ◀◀, ❚❚ (largest), ▶▶, repeat.
  * Row 4: a volume slider with small and large speaker glyphs.
* **Bottom corners:** bottom-left, a circular glass button with a laptop glyph (the output device). Bottom-right, a two-segment glass pill (a quote bubble for lyrics, a list for the queue).
* **Interactions implied:** tapping the segments switches layouts; the output picker opens a list of sinks.

### ref-02: Island Calendar glance (expanded)
* **Island:** pure black #000000, 333×184 px, bottom radius about 22 px (ref-02 radius scan: 22, 18, 15…). It's attached to the top bezel.
* **Left column (about 45%):**
  * Header: `SUN` in red #F54047, bold, small caps; `25` in white, bold; `W44` in muted red #8A252D. Then two 18 px circular grey (#2C2C2E) buttons: `+` (new event) and ⤢ (expand).
  * Event cards: a 2 px rounded left bar in the event colour, on a tinted card at about 20% of that colour, with radius about 6. `Launch review / 10:00 – 11:00 AM` has an indigo bar #797BF9 on about #1A1A3A, with title and time both in the indigo tint. `Lunch with Sam / 12:30 – 1:45 PM` has an orange bar #F7753F on about #2A1408.
* **Right column:** `OCT` in red, bold, right-aligned. A weekday header `S M T W T F S` (white, semibold). A 7×5 grid where weekends are dimmed to about 45% white and **today is a filled red circle #F93E42** with white bold `25`.
* **Below:** a separate floating tab pill (home / tray / widgets).

### ref-03: Expanded Now Playing (crop: `crops/ref-03-media-expanded.png`)
* **Island:** 249×132 px, ratio **1.89:1**, black, radius about 24 px, with a 1 px dark rim (#2A2A2A) and a soft drop shadow.
* **Art:** about 48 px. The cover pops out of its square (the moon overflows top-left). That's the "cover comes alive" animated art (Apple Music motion art).
* **Text:** title `Levitating` (semibold about 15 px), then a white rounded-square **`L` badge** (black glyph, radius 3; it means lyrics are available). Artist `Dua Lipa` (regular about 13 px, about 60% white). Right side: a 4–6 bar **mini equaliser** in coral/red and grey.
* **Scrubber:** `1:28` and `−1:56` (11 px, tabular, about 60% white). The bar is about 6 px tall and fully rounded: track #181818, fill #8B8B8B (grey, not white).
* **Controls:** ☰ (queue), ◀◀, ❚❚ (largest, about 28 px), ▶▶, 💻 (output device). They're evenly spaced; the playback glyphs are white and the edge glyphs about 70% white.
* **Tab pill:** a separate capsule centred under the island, about 87×28 px, with a dark fill (#1A1A24, slightly translucent) and a rim. It has three icons: 🏠 (active, a lighter circle about #3A3A3C), tray and widgets grid. The gap to the island is about 8 px.

### ref-04: AirPods connected HUD (crop: `crops/ref-04-airpods-hud.png`)
* **Shape:** the island is **flush with the top bezel** and has **concave "ears"**: an inverse radius of about 14–16 px where the island meets the bezel. This is the hardware-notch extension look. Size about 263×100 px including the ears.
* **Content:** left, an AirPods glyph (white, 3D). Centre, `Connected` (small, regular, about 60% white) above `AirPods Pro` (semibold, white). Right, a **battery ring** about 30 px: a green #26CE53 stroke about 3 px over a dark track, with `80` in green bold in the centre.
* **Motion implied:** it grows from the notch with a spring and auto-dismisses after about 2.5 s.

### ref-05: Multi-widget island, three columns, on a desert wallpaper (crop: `crops/ref-05-detail.png`)
* **Island:** very wide, about 59% of the screen width. It's black with slight translucency at the edges, and has a radius of about 28 px.
* **Column 1, Now Playing compact card:** art, title with the L badge, artist, dotted equaliser, `1:06`, a grey scrubber, `−2:18`, then ◀◀ ❚❚ ▶▶ 💻.
* **Column 2, Calendar day:** `MON 23 W48` in the top right (red/white/muted red). Stacked event cards: `Design sync 10:00–10:45` (blue bar, blue #006FFA text on a navy card), `Lunch with Sam 13:30–14:30` (orange #FB8A02), and `Launch review` (purple, cut off, scrolls).
* **Column 3, Weather card:** a rounded about 18 px card with a blue gradient (#5A90DF to #3F74C6, median #5183CC). Top: `Cupertino ➚` (a location arrow). A large `21°` (thin/light about 30 px). `Mostly Sunny`, `H:25° L:14°`. An hourly row: `Now 11AM 12PM 1PM` with icons and `21° 22° 24° 25°`.
* **Separators:** thin vertical dividers between the columns (#2A2A2A).
* **Below:** the tab pill, with home active.

### ref-06: Widget edit mode (crop: `crops/ref-06-detail.png`)
* **Island:** taller. The three active cards have **dashed rounded outlines** (about 1 px, white at 25%) and **red `−` remove badges** (about 14 px red circles) at the top-right corners.
* **Calendar in edit mode:** shows its large variant with day events plus a month grid with `‹ ›` navigation and `NOV` in red.
* **Pomodoro card:**
  * `Focus` and `Break` segment pills (Focus is active: amber text on #3A2600).
  * A tick-mark ruler `15 20 25 30 35`, with the active `25` in white and a small amber ▲ pointer under the centre. Ticks are amber, fading to grey.
  * Bottom row: ▶ (a filled amber circle), 🔊 (amber outline), a stopwatch (grey), and a large **`25:00`** in amber (#FF9600, semibold, tabular, about 26 px).
* **Widget picker row:** 11 tiles, each an app-style icon about 36 px with a label below (10 px, 60% white, truncated with …). In order: **Weather, Now Playing ✓, Pomodoro ✓, Calendar ✓, Notes, Clipboard, System, Text Capture, Audio (mixer), Remover, Lyrics**. Selected tiles have a **blue #0A84FF check badge** at the bottom-right.
* **Right:** circular ✕ (cancel, grey) and ✓ (done).

### ref-07: Playing Next queue inside the island (crop: `crops/ref-07-queue-island.png`)
* **Island:** a tall drawer (ratio about 0.65), with the same header as ref-03. The ☰ button is highlighted (a pressed square) and the output glyph changes to an AirPods icon.
* **Divider:** a short centred grabber line.
* **List:** `Playing Next` (semibold 13 px). Rows have 32 px rounded (radius 6) art, title semibold 13 px, artist regular 11 px at 60% white, and a reorder glyph (≡ with an arrow) on the right. Example rows: Moonlit Water / Clear Sky, As It Was / Harry Styles, Espresso / Sabrina Carpenter, Flowers / Miley Cyrus.

### ref-08: Lock screen, Playing Next layout
* **Left half:** big blurred art, with the controls cluster as in ref-01 (title/artist, ☆ ⋯, scrubber `0:52 / -2:31`, transport, volume).
* **Right half:**
  * Over an **ambient blur wash** of the art's colours (magenta/red/teal), clock and date move to the **top right** and get small: `08:21 Sun, 22 Nov`.
  * Heading `Playing Next` (bold about 22 px), with `Continue Playing` beneath (secondary).
  * Two capsule glass buttons at the right: shuffle and repeat.
  * Seven rows with 44 px art (radius 6), title semibold and artist secondary, reorder glyphs, and hairline dividers at 10% white.
  * The bottom-right segmented pill has the queue segment active (a white circle).

### ref-09: Lock screen, Full Art & Depth (Levitating)
* The art fills the screen. There's a soft **radial vignette** and an edge blur: the art is scaled about 1.3× and blurred behind a sharp centre.
* A large clock `08:21` (bold) and `Sun, 22 Nov` (regular, secondary) sit top-centre on one line.
* The controls cluster is in the lower centre (crop: `crops/ref-09-lock-controls-cluster.png`).
* The glass buttons in the bottom corners are as in ref-01.

### ref-10: Lock screen, Live Lyrics (crop: `crops/ref-10-lyrics-column.png`)
* **Left:** art and controls.
* **Right column:** lyrics.
  * The **active line** is large (about 26–30 px), bold and pure white: `You, moonlight`.
  * Under it is a sub-line `(You, the moonlight)` with **word-level highlighting**: "(You, the" is white and "moonlight)" is grey, so it's a karaoke-style progressive fill.
  * Following lines are bold, the same size, about 35–45% white, and **progressively blurred**. The previous line fades at the top (`I'm levitating`, nearly invisible).
* The clock is in the top right. The bottom-right segmented pill has the lyrics segment active.

### ref-11: Calendar glance in glass mode, on an ice wallpaper, with a real menu bar
* The island here is **translucent glass** (median #132632 over a blue wallpaper), not opaque black. That makes "Notch material: Glass/Black" a user setting.
* The menu bar is visible: Finder / File / Edit / View / Go / Window / Help on the left, and the status icons and `Sun Oct 25 12:41 PM` on the right.
* The tab pill shows a **fourth icon** after a divider (a calendar with a gear, the "schedule/settings" shortcut). A pointer is hovering over it.

### ref-12: File shelf with a compress toast (crop: `crops/ref-12-detail.png`)
* **Island:** wide (about 4.7:1), with a black top fading to **frosted translucent at the bottom**. That's the "frostedBottom" style.
* **Toolbar:** left, three circular 32 px buttons: archive (zip), new folder +, and select-all (blue filled when active). Right: basket (Floating Basket) and trash.
* **Cards:** a horizontal row of about 150 px cards. The preview image is about 110×62 with radius 6. Name is bold 13 px. Meta is secondary 11 px, like `235 KB · 2560x1440`. The **selected card is filled #0091FF** with radius about 16.
* **Content:** Sonoma_Hero.jpg, Coast.jpg, Keynote_Deck.pdf (selected, `640 KB`), Notes.md (`210 bytes`, a live text preview page).
* **Tab pill:** the tray tab is active with a **count badge `4`**.
* **Toast:** a separate capsule under the pill. It's dark glass (#292E35 at about 90%) with a green check circle #35D978, `Compressed Keynote_Deck.pdf` in bold and `2.4 MB → 640 KB (-73%)` in secondary.

### ref-13: Shelf drag-out and a folder
* After "New folder", there's a `Brand_Assets` folder card (`2 items`), a blue macOS-style folder glyph.
* `Coast.jpg` is being dragged: a lifted stacked-cards ghost with a blue filename chip, and the original card stays blue-selected.
* The count badge is now `3`.

### ref-14: Shelf capability grid (marketing)
* Six features, each an outline icon plus a bold lead and secondary text:
  1. **Zip archives:** zip any selection, unzip in place.
  2. **Extract, shrink:** open archives, shrink photos and PDFs.
  3. **New folders:** gather picked files into one folder.
  4. **Folder drops:** drag files onto a tray folder.
  5. **Pinned folders:** pin one, and it stays in place.
  6. **Tracked folders:** watch a folder, and its files arrive in the tray.

### ref-15: Lock screen with motion art and depth (crop: `crops/ref-15-depth-clock-occlusion.png`)
* The clock line `14:30 Mon 23 Nov` is **partly hidden behind the subject's head** ("Mo… 3 Nov"). That's **Vision Clock Depth**: a person/subject segmentation mask is drawn above the clock.
* The art is a video loop (motion art). The controls are the same as in ref-01.

### ref-16: Lock layout picker (marketing site UI)
* A segmented capsule: `Full Art & Depth` (active, white #F5F5F7 with black text) | `Live Lyrics` | `Playing Next`, on a #1D1D1F track. A description sits below.
* It shows the three named layouts and that **"Depth" includes a neat single-line clock and translucent Liquid Glass controls**. For us it maps to Settings › Lock Screen and the in-lock segmented pill.

### ref-17: Storage Cleaner widget
* **Header:** `927.5 GB` (bold about 22 px) and `66.9 GB available` (secondary). Right: `of 994.4 GB` and a ↻ circle button.
* **Dot-matrix bar:** 5 rows by about 100 columns of tiny rounded squares. The first columns are blue (apps) and orange (cache); the rest are grey speckled (system), and the final columns are dark (available).
* **Legend row:** a blue grid icon `12 GB`, orange layers `8.2 kB`, gear `915.6 GB`.
* **Footer:** `Drop an app to uninstall` (secondary), a **teal sparkle button** (#66E1C4 on #1E4541) and a trash button (#282828).
* **Below:** the tab pill, with an **✕ close** circle beside it.

### ref-18: Hover peek on the tri-island (crop: `crops/ref-18-detail.png`)
* A compact pill expanded to two rows.
* Row 1: a calendar-clock icon (red/coral) on the left, `4:59` in coral red bold on the right.
* Row 2: a **marquee ticker** (`…sign review` scrolling left), then a clock icon and `4:59` (grey), with the next item (calendar icon) entering from the right.
* "Hover for the task and the time left."

### ref-19: Three compact activities (crop: `crops/ref-19-split-activities.png`)
* The island splits into **three separate black shapes**:
  * a 32 px circle with a coral calendar-clock icon (next event);
  * a centre pill about 160×32 with a coral "agent" glyph on the left and a **spinning progress ring** on the right (the coding agent);
  * a 32 px circle with an amber timer icon (Pomodoro).
* The gaps are about 8 px; the shapes morph out of one pill.

### ref-20: Per-app volume mixer
* **Top:** an amber speaker circle (active output mode), a mic circle (inactive) and a reset ↺ circle on the right.
* **List:** capsule sliders about 44 px tall, radius = h/2. Each has a fill (white at about 25%) up to its level and a **thin vertical unity tick** at 100%, then the app icon, the app name (bold for active streams, grey for idle ones) and a right-aligned `84%`.
* **Example:** Music 84%, Safari 62%, FaceTime 90% (dimmed, inactive), Podcasts 48%, TV 56%.

### ref-21: Shelf on a glass wallpaper ("Your files, up top")
* The shelf island is **detached** from the top, at the right third of the screen (on a wide display). Cards: Coast_Still.png (selected blue, `2.3 MB · 1672x941`), Keynote_Deck.pdf (`2.4 MB`), Brand_Assets (`Folder`), Dunes_Cover.jpg (`1.5 MB · 3000x3000`). The tray tab shows count 4.

### ref-22: Marketing collage (crop: `crops/ref-22-detail.png`)
* **Left:** lock now-playing (`Mr Electric Blue`). The clock `15:04 22 Nov` has a **"compress" icon button in the middle of the clock**: tapping it toggles the clock size or depth.
* **Top right:** **"Your music, a hover away."** A compact media island expands on hover. The **output picker** button sits at the bottom-right of the island, with the cursor on it.
* **Bottom right:** **"Reply from the island."** A message comes in, and you answer it in the island.

### ref-23: AI usage rings
* **Island:** flush with the bezel, with concave ears.
* **Header:** a ⏲ `Usage` label on the top left. Top right: a "list/sliders" circle (#2C2C2E) and an active **green circle** (#49A776), under the cursor.
* **Rings:** two about 60 px rings. **Claude** is a terracotta stroke #C47347 at 59% with the Claude glyph in the centre and `59% left` below. **Codex** is a red stroke at 6%, with a **blue badge** at the top right and `6% left` in red. The rings look blurred in the marketing shot: it's a motion frame.

### ref-24: Feature cards: Now Playing and Pomodoro
* These are the canonical compact cards.
* **Now Playing:** art with a red tint (Blinding Lights / The Weeknd), the L badge, the equaliser, `1:29 … −1:51`, and ☰ ◀◀ ❚❚ ▶▶ 💻. "Works with Apple Music, Spotify and YouTube Music."
* **Pomodoro:** `Focus` (amber pill) and `Break` (grey pill); a ruler `10…40` with `25` highlighted; `Start Timer` (an amber-tinted pill), 🔊, a stopwatch, and `25:00` in amber. "Also on your lock screen and your iPhone."
* **Page:** the price is "From A$15.06, once".

### ref-25: Windows 12 concept, floating taskbar with widgets (crop: `crops/ref-25-taskbar-widgets.png`)
* **Bottom left:** three widget tiles in a translucent dark magenta glass:
  * weather (`24°C`, a sun-cloud icon);
  * stock (a green ▲ `MSFT +0.46`);
  * a **media tile** with art, `Wheezing / Dylan Sitts, Ooyy` and ◀◀ ❚❚ ▶▶.
* **Right:** a separate floating rounded dock-taskbar with Start, Task View, Search, a divider, then the pinned apps.

### ref-26: Windows 12 concept desktop (light)
* **Wallpaper:** pastel 3D ribbon.
* **Clock:** a **big centred `12:23` clock** at the top (a light, desktop-level clock).
* **Bottom left:** a weather chip (`Istanbul 24°C`).
* **Bottom centre:** a floating dock with apps and a running indicator.
* **Bottom right:** a system tray capsule (Wi-Fi, volume, battery) and a **time/date capsule** (`12:23 November 12`) with a notification count badge `3`.
* **Style:** everything is floating with large radii (about 10–12 px), white glass at about 70%.

### ref-27: Windows 12 concept File Explorer with Tags (crop: `crops/ref-27-tag-chips-drag-collect.png`)
* **Window:** a dark acrylic window with a magenta tint.
* **Tabs:** a tab `● Important`, plus `+`.
* **Toolbar:** ‹ › New ▾, copy, paste, cut, rename, share, delete, view ▾, sort ▾, tag, ⋯.
* **Sidebar:** Home, OneDrive, Desktop, Documents, Downloads, Pictures, Projects, This PC, Network.
* **Content:** a large icon grid.
* **Bottom:** a floating action row with the capsules `Tags` (active pink), `Drag and Collect` and `Search`. Below it, a **row of tag chips** with coloured dots: Work, Important (active), Project, Design, Family, Trips, Finance.

### ref-28: Windows 12 concept, Explorer split with Drag and Collect
* The sidebar is **collapsed to icons**. The Explorer tiles the left half, with a gallery of PNG thumbnails.
* The right half shows **live thumbnails of other windows** (`Chat`, `Edge`) as glass cards: a snap-assist picker. A "snap" button sits in the title bar (top right, under the cursor).
* "Drag and Collect": drag items onto a collection, or pick a window to fill the other half.

---

## 2. The antigravity notch inventory (read-only)

Source files are in `shell/qs/*.qml` on `origin/antigravity/macos27-droppy-liquid-glass`. There's also an older Rust version in `shell/panel/src/island.rs`, `shelf.rs` and `lock.rs`, plus `web/src/surfaces/Island.tsx`.

| File | Lines | What it does |
|---|---|---|
| Island.qml | 1097 | **Modes:** `idle`, `compact`, `hud`, `reply`, `expanded` and `search`. **Tabs:** `media`, `shelf`, `widgets`, `cal`, `clip`, `pomodoro`, `cleaner`, `mixer`, `usage`, `face` and `tools`. **Geometry per mode/tab** (w/h/r table, below). **Springs:** open 3.4/0.30, close 5.0/0.42 (QML SpringAnimation). **Activities:** music, timer, next event, agent, recording and charging. **Tri-mode:** event circle, centre pill and timer circle. **Hover peek** is 236×58. **HUDs:** volume, mute, brightness, caps lock, charging and Bluetooth/AirPods (BlueZ battery). Toast. Concave "ears" when flush (AirPods HUD, usage, pomodoro). "frostedBottom" for cal and shelf. The tab pill has a shelf count badge. Caffeine. |
| MediaView.qml | 369 | 44×44 art, title, `[L]` badge, coral 6-bar equaliser, scrubber, ☰ queue drawer, lyrics drawer, prev/play/next, output **cycling** with `pactl set-default-sink` (not a picker). |
| LyricsService.qml | 201 | Looks for a local `.lrc`, then a cache, then **LRCLIB** `/api/get` and `/api/search`. Synced lyrics are preferred, with plain lyrics spaced evenly as a fallback. Shared by the island and the lock screen. |
| ShelfModel / ShelfView / FloatingBasket | 264 / 295 / 95 | Persistent tray (`~/.local/share/solyra/shelf.json`) with real sizes, dimensions, item counts and text previews. Zip/unzip, shrink photos and PDFs, new folder, folder drops, pinned folders, select and select-all, drag-out, compress toast, floating basket. **No tracked folders.** |
| ClipHistory / ClipView | 189 / 312 | `wl-paste --watch` history. Classifies colour, link, video and text. Categories Work and Personal, pin, favourite, incognito, password-manager skip, context menu. |
| CalendarGlance | 191 | Two columns (day header with ISO week, event cards, `+` quick event, month grid with today in red). |
| WidgetsDashboard | 432 | Three-column dashboard plus a customiser (− badges, picker tray, ✓ ✕). **Catalogue of 7**: Now Playing, Calendar, Weather (wttr.in), Pomodoro, Cleaner, Audio Mixer, AI Usage. |
| PomodoroWidget | 244 | Focus/Break, 10–40 ruler, start, sound and auto-break, tabular countdown. |
| StorageCleanerWidget | 292 | `df` and `du`, 5-row dot matrix, legend, drop-to-uninstall, clean caches, empty trash. |
| AudioMixerWidget | 233 | Per-stream capsule sliders via pactl/wpctl, unity tick, output and mic mode, reset. |
| UsageWidget | 210 | Claude and Codex rings from `ai-usage.json`, or a heuristic file count in `~/.claude` and `~/.codex`. |
| SearchView | 148 | Spotlight inside the island (636 wide). |
| NotchFace | 20 | A notch "face" (clock or face). |
| Lock.qml | 714 | Three modes, depth/lyrics/queue. Blurred ambient backdrop (1.36× scale, blurMax 64), full-art depth with a vignette, a lower glass controls cluster, a split layout with lyrics (6 lines: −1…+4, opacity steps) or the queue with shuffle and repeat, a bottom-left output button, a bottom-right 3-mode pill, and PAM unlock with a shake. **No real depth segmentation** (the clock is never occluded). |
| Theme.qml | 84 | Glass 0–100, tint = 0.12 + glass×0.78, ink #F5F5F7, ink2 62% white, ink3 38%, accent #0A84FF, radius 16, font Inter, mono JetBrains Mono, reduceMotion/reduceTransparency, `hideNotch`. |

**Antigravity island geometry (pt)**, the w × h with radius r, as a starting point:

| Mode or tab | Size, radius |
|---|---|
| idle | 116×25 r12 (124 when hovered) |
| compact | 242×25 r12 |
| tri | 122×32 r16 |
| peek | 236×58 r18 |
| hud | 284×25 r12 |
| AirPods HUD | 308×64 r22 |
| reply | 432×98 r24 |
| media | 384×164 r28 (the lyrics drawer is 356×324, the queue 356×364) |
| clip | 664×228 r26 |
| shelf | 580×204 r26 |
| cal | 510×196 r26 |
| widgets | 720×216 r28 (286 when customising) |
| pomodoro | 410×176 r26 |
| cleaner | 446×226 r26 |
| mixer | 420×(86 + 45n) r26 |
| usage | 396×184 r26 |
| tools | 540×256 r28 |
| search | 636×auto r26 |

> **Correction from the refs:** the media card in ref-03 is about **1.89:1**, not 2.34:1. Use about **304×160 r28**. The calendar in ref-02 is about 1.8:1 (≈ 360×200). The AirPods HUD in ref-04 is ≈ 2.6:1 including the ears.

### Feature comparison: refs vs antigravity vs our current build

| # | Feature | Refs | Antigravity (QML) | grok-master-rewrite (C++ island in the compositor) |
|---|---|---|---|---|
| 1 | Idle notch, flush with concave ears | 04, 23 | ✅ ears on some views | ⚠️ plain pill, no ears |
| 2 | Compact music activity (art plus equaliser) | 22 | ✅ | ⚠️ a text bar with a coloured dot |
| 3 | Tri-island, 3 separate shapes | 19 | ✅ | ❌ one wide bar (`6.5-island-compact-3-activities.png`) |
| 4 | Hover peek, 2 rows plus marquee | 18 | ✅ (no marquee) | ⚠️ the Peek state exists, but it's plain |
| 5 | Expanded media: art, L badge, equaliser, scrubber, ☰, output | 03, 22, 24 | ✅ | ⚠️ a placeholder note icon, no art, no L, no equaliser |
| 6 | Lyrics drawer (LRCLIB) | 03, 10 | ✅ | ⚠️ the lock reads a local .lrc only |
| 7 | Playing Next queue drawer | 07 | ✅ | ⚠️ an "UP NEXT" text list |
| 8 | Output device **picker** | 22 | ⚠️ cycles sinks | ❌ |
| 9 | **Icon tab pill** under the island, shelf badge, 4th icon | 03, 11, 12 | ✅ | ❌ an 11-label text tab bar inside the island |
| 10 | Calendar glance (red day, ISO week, tinted cards, grid) | 02, 05, 11 | ✅ | ⚠️ basic grid plus list |
| 11 | Three-column widget dashboard | 05 | ✅ | ⚠️ text cards (AC / 37% / 825 MB) |
| 12 | Edit mode (− badges, dashed outlines, 11-item picker) | 06 | ⚠️ picker of 7 | ❌ |
| 13 | Weather card (blue gradient, hourly) | 05 | ✅ wttr.in | ⚠️ the desktop weather widget exists, not in the island |
| 14 | Pomodoro ruler dial | 06, 24 | ✅ | ⚠️ big digits plus Start/Reset |
| 15 | Shelf cards, select, drag-out, toolbar | 12, 13, 21 | ✅ | ⚠️ minimal cards |
| 16 | Zip, shrink, new folder, folder drops, pinned | 14 | ✅ | ❌ |
| 17 | **Tracked folders** | 14 | ❌ | ❌ |
| 18 | Toast capsule under the pill | 12 | ✅ | ❌ |
| 19 | Storage Cleaner dot matrix plus drop-to-uninstall | 17 | ✅ | ⚠️ simple bars plus "Clean thumbnails" |
| 20 | Per-app mixer with capsule sliders | 20 | ✅ | ⚠️ output and mic only |
| 21 | AI usage rings | 23 | ✅ heuristic | ⚠️ text bars |
| 22 | AirPods HUD with battery ring | 04 | ✅ BlueZ | ⚠️ a ring glyph plus text, no real battery |
| 23 | Volume/brightness HUD | (ag 07) | ✅ | ✅ |
| 24 | Reply from island | 22 | ✅ | ✅ (basic) |
| 25 | Notes, Text Capture (OCR), Remover, System, Lyrics widgets | 06 | ❌ | ❌ |
| 26 | Clipboard manager (rich) | 06 (picker) | ✅ | ⚠️ a text list |
| 27 | Spotlight in the island | (ag 08) | ✅ | ✅ (a separate capsule) |
| 28 | Agent approvals in the island | ours | ❌ | ✅ (ahead) |
| 29 | Glass vs black notch material | 11 | ✅ | ✅ (a material setting) |

**Lock screen**

| # | Lock feature | Refs | Antigravity | Ours |
|---|---|---|---|---|
| L1 | Full-bleed album art backdrop | 01, 09, 15 | ✅ | ❌ (wallpaper only, `6.8-lock-layout-depth.png`) |
| L2 | Motion (video) art | 15, 22 | ❌ | ❌ |
| L3 | Single-line clock under the notch | 01, 09 | ✅ | ✅ (`depth` layout) |
| L4 | **Depth occlusion** (subject over the clock) | 15 | ❌ | ❌ |
| L5 | Glass controls cluster (transport, scrubber, volume, ☆ ⋯) | 01, 08, 09, 10 | ✅ | ❌ |
| L6 | Live Lyrics column, word-level highlight, blur falloff | 10 | ⚠️ line-level only | ⚠️ line-level, local .lrc |
| L7 | Playing Next column with shuffle and repeat | 08 | ✅ | ⚠️ a text list |
| L8 | Output button bottom-left, segmented pill bottom-right | 01, 08, 10 | ✅ | ❌ |
| L9 | Ambient colour wash from the art | 08, 10 | ✅ | ❌ |
| L10 | PAM and fingerprint unlock | – | ✅ PAM | ✅ PAM, fingerprint, greetd (ahead) |

---

## 3. Architecture options for a standalone notch

**Facts checked:**

* The protocol list `os/cutefish/compositor/protocols/` has:
  * `cutefish-shell-v1`, which has only the `desktop` role and is advertised to **one trusted connection** only;
  * `cutefish-surface-blur-v1`, which supports a rounded blur rect, a **glass lens**, material, lighting, tint, saturation, rim, an **arbitrary path shape** and blur over subsurfaces;
  * `org-kde-kwin-blur`, `cutefish-window-hints-v1`, `cutefish-window-placement-v1`, `wlr-data-control`, input-method, virtual-keyboard and `cutefish-computer-control-v1`.
  * There's **no `zwlr_layer_shell_v1` and no `ext_session_lock_v1`**. The spec §10 says so too.
* The toolkit (`os/cutefish/toolkit`) already binds `cutefish-surface-blur-v1` and `window-hints`. The compositor has a **`Spring` (response, dampingRatio)** in `src/scene/motion.h`, the same model as SwiftUI and Droppy.
* The ISO already ships `libqt6core/gui/qml/quick/waylandclient6` (via qt6-wayland and fcitx), `libcutefish-toolkit.so` (9.37 MB), `libcutefish-toolkit-base.so` (1.45 MB), and the `libcutefish-{audio,bluez,upower,timedate,…}-client` libraries.
* Quickshell isn't in Debian trixie (`apt-cache policy quickshell` is empty). On Arch, quickshell 0.3.2 is **6.1 MB installed** and depends on cpptrace, jemalloc, pipewire, pam, polkit and Qt6 declarative, svg and wayland.
* The QML modules missing from our ISO total about 2.1 MB installed: qml6-module-qtquick 598 KB, -window 72, -layouts 365, -shapes 88 plus libqt6quickshapes6 409, -effects 390, qtqml 77, workerscript 73. Controls would add about 13 MB and aren't needed.

| Option | Disk (marginal) | RAM (GPU / llvmpipe) | Glass blur | Spring morphing | Dev speed | Reuse antigravity QML | Compositor work |
|---|---|---|---|---|---|---|---|
| **(a) Quickshell** | **≈ 9–10 MB** (6.1 + ~1 cpptrace + ~2.1 QML modules + ~0.5 QML and icons). Plus **packaging Quickshell for Debian ourselves**. | **~100–230 MB** (spec measured ~228 MB on a GPU) / more on llvmpipe | Needs Quickshell to use `org_kde_kwin_blur` or `ext-background-effect` (we have the KDE one). Glass lens params can't be reached. | Good (SpringAnimation) | Fastest UI iteration; reuses about 5k lines of QML | **High**, but Hyprland/Process/pactl glue must be rewritten | **Must add wlr-layer-shell** (and ext-session-lock for its lock) |
| **(b) C++20 toolkit client `nexiloop-island`** ⭐ | **≈ 1.5–3 MB** (binary ~0.5–1.5 MB, SVG icon set ~0.5 MB, assets) | **~20–35 MB** / ~45–55 MB (the polkit agent, a toolkit client, is 56 MB on llvmpipe) | **Native**: full `cutefish-surface-blur-v1` glass lens, path shapes for the ears | Good: port `motion.h` Spring into the toolkit (or share it) | Medium (C++ but the same code as now) | Low for code, high for the spec (port its behaviour and numbers) | Add an "island" role: a cutefish-shell-v2 role or a minimal layer-shell |
| (c) Rust: smithay-client-toolkit + tiny-skia/vello | ≈ 3–6 MB static (vello pulls wgpu, ~10+ MB) | 15–40 MB | We'd write our own binding for cutefish-surface-blur (wayland-scanner in Rust, easy) | You build the springs yourself | Slow for rich UI (text layout, icons, lists) | None | Same as (b) |
| (d) Slint (Rust or C++) | ≈ 4–8 MB (Slint runtime plus femtovg/skia renderer). Not in Debian, vendored | 30–60 MB | Needs a custom Wayland integration; Slint's winit backend has **no layer-shell or blur** support upstream | Good (built-in animations, no true springs) | Good declarative UI | Medium (QML-like syntax) | Same as (b), plus a custom backend |
| (e) Keep it in the compositor (today) | **≈ 0.3–0.6 MB** inside cutefish-compositor (island.cpp is 48 KB of source) | 0 extra process; shares the compositor | Native (a direct GL backdrop filter) | Native Spring | Same as now | Low | None |

**The honest point about size:** the notch inside the compositor today costs less than 1 MB. A separate process doesn't make it smaller. The reasons to split it out are **crash isolation** (a notch bug can't take down the session), **faster iteration** (restart the notch without logging out), **a cleaner security boundary** (network fetches for LRCLIB, weather and AI usage don't run inside the compositor) and **independent updates**.

### Recommendation: option (b), a standalone `nexiloop-island` toolkit client, with a thin role protocol

1. **Compositor:** add `cutefish_shell_v1` version 2 with a new `island` role (or a generic `overlay`), restricted to trusted clients, giving:
   * placement at the top centre of a named output, above fullscreen windows and below the lock;
   * an input region that follows the shape (clicks outside pass through);
   * `no_focus`, with keyboard only while the reply, search or edit modes are open;
   * an event carrying the **hardware notch rectangle** (from EDID or a config file) and whether the output has a notch;
   * a **morph hint**, so the compositor can animate the blur shape at the same frame as the buffer. The blur protocol already has `set_shape`, so we just commit both in the same `wl_surface.commit`.

   That's smaller and safer than full wlr-layer-shell. Third-party shells stay out by design. Add wlr-layer-shell later only if we want Quickshell or Waybar compatibility.
2. **Client:** `nexiloop-island` (C++20, cutefish-toolkit, Skia).
   * The island shape is one Skia path, with the concave ears at the top and a variable bottom radius. Size, radius and content opacity are each driven by **springs**.
   * The glass comes from `set_glass` + `set_shape(path)` + `set_glass_tint`. "Black" mode draws #000 opaque and skips the blur.
   * Views are lazy pages, as today, moved out of `island.cpp`.
   * D-Bus service `org.nexiloop.Island` (keep the current interface so the Dock, Spotlight, agents and settingsd keep working).
3. **Data daemons:** none new. Use the existing toolkit clients (audio = PipeWire, bluez, upower, timedate) plus small in-process modules (MPRIS, EDS/ICS, inotify, LRCLIB via libcurl, which is already on the ISO).
4. **Lock screen:** stays in the compositor (`src/auth/auth_view.cpp`). Extract a shared **`media_scene`** static library (art, ambient blur, controls cluster, lyrics column, queue column) that both the island and the lock link. Same pixels, one codebase, and no lock screen in an untrusted process.
5. **Budget:** binary under 1.5 MB stripped (`-Os`, LTO, `--gc-sections`). Ship icons as one SVG sprite or a font, about 300 KB. Fonts come from the system (Inter is already used). **Total marginal about 2 MB**, with RAM measured on a GPU VM: target under 35 MB PSS.

**If Aarav prefers Quickshell anyway**, the route is:

1. Implement `zwlr_layer_shell_v1` (and later `ext_session_lock_v1`) in the compositor.
2. Package quickshell 0.3.2 and cpptrace as debs.
3. Install the 8 QML module packages.
4. Port the antigravity QML, replacing the Hyprland/`Process` glue.

That's about 9–10 MB on disk and 100–230 MB RAM. It blows the 150–200 MB idle budget by itself.

---

## 4. Feature spec: notch

**Priority:** P0 is needed for "looks like the refs"; P1 is the next wave; P2 is nice to have.

| # | Feature | Refs | States and transitions | Data source on Debian | Priority |
|---|---|---|---|---|---|
| N1 | **Idle notch.** A black pill emulating the camera housing. On notched panels it's flush with concave ears; on others it floats 6 px below the top. | 01, 04, 23 | idle ⇄ hover (grow +8 w, 120 ms delay) → compact, expanded | Output notch rect from the compositor event and EDID/DMI quirks; user setting `notch.mode = auto/always/off` | P0 |
| N2 | **Compact live activity.** Art thumb left (17–20 px, r4), title marquee hidden, equaliser right (coral). Other activities: timer, recording (red dot plus mm:ss), charging, agent spinner. | 22, ag 02 | idle → compact when an activity starts; priority order: approval > call > recording > timer > media > agent > event | MPRIS (`org.mpris.MediaPlayer2.*`), Pomodoro, the screenshot recorder, UPower, the agent bus | P0 |
| N3 | **Tri-island.** Up to 3 shapes: circle, pill, circle. Morphs out of the one pill with springs; 8 px gaps. | 19 | compact(≥2 activities) → tri; hover any → peek | Same as N2 | P1 |
| N4 | **Hover peek.** Two rows: icon plus primary value; a marquee ticker of the task name at about 30 px/s with a 12 px fade mask; time left. | 18 | tri/compact → peek on hover after 150 ms, back on leave after 300 ms | Same | P1 |
| N5 | **Expanded Now Playing.** About 304×160 r28: 48 px art (motion art if available), title semibold 15, L badge, artist 13 at 60%, equaliser, scrubber (draggable), ☰, ◀◀ ❚❚ ▶▶, output. | 03, 22, 24 | Click or hover-hold → expanded(media); scrubbing; ☰ → queue drawer; L → lyrics drawer | MPRIS Metadata (`mpris:artUrl`, `xesam:*`, `Position`, `Rate`), `org.mpris.MediaPlayer2.Player` methods; motion art via Apple Music animated-cover URLs only if the player exposes them (generally no; fall back to a Ken Burns effect on the art) | P0 |
| N6 | **Lyrics drawer.** 6 visible lines: active white bold, others 40%, blur and fall-off; word-level highlight when the LRC has `<mm:ss.xx>` word tags (Enhanced LRC). | 03 (L), 10 | Opens on L; auto-scroll with an ease-in-out 380 ms; tap a line to seek | LRCLIB `/api/get` → `/api/search`; cache in `~/.cache/nexiloop/lyrics/`; local `.lrc` first | P0 |
| N7 | **Playing Next drawer.** A 32 px art list, title and artist, reorder handle; tap to play. | 07 | ☰ toggles; the drawer grows with a spring | MPRIS `TrackList` interface (where supported: Spotify no, VLC/Rhythmbox/Elisa partially); fallback: "Queue unavailable for <player>" | P1 |
| N8 | **Output device picker.** A popover list of sinks (speakers, HDMI, Bluetooth with battery). | 22, 03 | 💻 → popover; select → `wpctl set-default` | PipeWire (`libcutefish-audio-client`) | P1 |
| N9 | **Tab pill.** A floating capsule under the expanded island: 🏠 Home, Tray (count badge), Widgets grid, a divider, then a contextual 4th icon (calendar settings) and an ✕ close button for widget pages. | 03, 11, 12, 17, 20 | Tabs cross-fade content (160 ms) while the island springs to the new size | – | P0 |
| N10 | **Calendar glance.** The day column (red weekday, white date, muted ISO week, `+`, ⤢), tinted event cards, a month grid with today in a red circle, ‹ › navigation. | 02, 05, 06, 11 | `+` → an inline quick-add row (keyboard focus); click an event → open Calendar | Evolution Data Server (if present), else `~/.local/share/nexiloop/calendar/*.ics` and CalDAV via the Calendar app; the existing cutefish-calendar store | P0 |
| N11 | **Widgets dashboard.** 1–3 columns with dividers; each card is one of the widget kinds. | 05 | Widgets tab; layout saved | `~/.config/nexiloop/island-widgets.json` | P0 |
| N12 | **Edit mode.** Dashed outlines, red − badges, the picker row (11 kinds, blue check on active), ✕ and ✓; drag to reorder. | 06 | Long-press or right-click → edit; ✓ saves, ✕ reverts | Same | P1 |
| N13 | **Weather card.** A blue gradient (night: navy; rain: grey-blue), place with an arrow, big temperature, condition, H/L, 4 hourly slots. | 05 | Refresh every 15 min | Our existing `nexiloop-weather` (the desktop widget) → open-meteo (no key) or wttr.in | P0 |
| N14 | **Pomodoro.** Focus/Break pills, a draggable ruler (5-minute major ticks, 1-minute minor), a pointer, start/stop, sound, auto-break, `25:00`. A compact timer activity while running. | 06, 24 | idle ⇄ running ⇄ break; fires a notification and chime at 0 | Internal; persists across restarts; mirrored on the lock screen | P0 |
| N15 | **File shelf.** A drop target: dragging any file toward the notch **opens the shelf** (a magnetic zone 80 px below). Cards show previews (image thumbnail, PDF first page, text page, folder), size · dimensions, select / multi-select / select-all, drag-out (copy or move), the basket. | 12, 13, 21 | Drag-enter → expand(shelf) with a "drop here" glow; drop → card springs in; badge count | wl_data_device DnD (toolkit); thumbnails via `libcutefish-files-thumbnails`; persists to `~/.local/share/nexiloop/shelf.json` | P0 |
| N16 | **Shelf actions.** Zip / unzip in place; shrink photos (JPEG/WebP re-encode) and PDFs (Ghostscript `/ebook`); new folder from the selection; drop onto a folder card; pin folder; **tracked folders** (inotify on e.g. ~/Downloads; new files appear in the tray). | 12, 13, 14 | Each action → a toast (N17) with before → after sizes | libarchive or `bsdtar`, libvips or ImageMagick (check the ISO), `gs`, inotify | P0 (zip, shrink, folder), P1 (tracked, pinned) |
| N17 | **Toast capsule.** Under the tab pill: a green check, a bold title and secondary detail; auto-hides after 3 s; slides up and fades. | 12 | Any action | – | P0 |
| N18 | **Storage Cleaner.** Used / available, a 5×N dot-matrix bar (apps blue, cache orange, system grey, free dark), legend, refresh, sparkle (clean caches, thumbnails, apt cache, journal vacuum via polkit), trash (empty Trash), **drop an app to uninstall**. | 17 | Clean → an animated dot sweep, then a toast with the space freed | `statvfs`, `du` on ~/.cache, apt via PackageKit (`libcutefish-packagekit-client`), Flatpak | P1 |
| N19 | **Per-app mixer.** Output/mic mode toggle, reset; capsule slider per stream with a unity tick at 100% (allow up to 150%), icon, name, %. Idle streams are dimmed. | 20 | Drag to set; double-click to reset | PipeWire stream nodes (`libcutefish-audio-client`, else libpipewire directly) | P1 |
| N20 | **AI usage rings.** Up to 3 rings (provider colour), % left, a badge for a warning/reset soon; the green button cycles the provider view. | 23 | Refresh every 5 min | **User-supplied**: Anthropic and OpenAI usage APIs (admin keys), Claude Code `~/.claude/` and Codex `~/.codex/` session logs (local estimates), plus **xAI/Grok**. To be decided with Aarav. | P2 |
| N21 | **AirPods / Bluetooth HUD.** Flush with ears: device glyph, `Connected`, name, a battery ring (green, amber under 20%, red under 10%). | 04 | On a BlueZ `Connected=true` → hud 2.5 s → idle | BlueZ `org.bluez.Battery1.Percentage`; AirPods L/R/case need the AAP protocol (librepods/MagicPods-style) — case battery P2 | P0 (single ring) |
| N22 | **System HUDs.** Volume, mute, brightness, keyboard backlight, caps lock, charging (green bolt, %), Do Not Disturb. | ag 07 | Keypress → hud 1.5 s | PipeWire, logind/backlight, UPower, our accelerators | P0 (exists) |
| N23 | **Reply from the island.** A notification with an inline reply action → the island grows to 432×98 with a text field and a send button. | 22 | Notification with `inline-reply` → reply; Enter sends → toast "Sent" | `org.freedesktop.Notifications` `inline-reply` capability (our notification server) | P1 |
| N24 | **More widgets from the picker:** **Notes** (quick note, Markdown, synced to `~/Notes`); **Clipboard** (rich history: colour, link, image, text; pin, favourite, incognito); **System** (CPU, RAM, GPU ring); **Text Capture** (select a region → OCR → copy); **Remover** (drop an image → background removed); **Lyrics** (a big lyric line card). | 06 | Each is a page and a card | Notes: files. Clipboard: the existing compositor clipboard service via `wlr-data-control` (trusted). System: /proc and the GPU. Text Capture: our screenshot portal plus **Tesseract** (about 5 MB with eng data, install on demand). Remover: **rembg/ONNX u2netp** (about 5 MB model, on demand) | P1 (Notes, Clipboard, System), P2 (OCR, Remover) |
| N25 | **Spotlight in the island.** | ag 08 | ⌘Space → island morphs into the search capsule | Our existing Spotlight | P1 (re-skin only) |
| N26 | **Agent approvals and agent activity** (ours, keep them). The agent spinner in the tri-island centre pill (ref-19). | 19 | Approval has top priority | Existing `org.nexiloop.Island` | P0 (exists) |
| N27 | **Notch settings.** Material Black/Glass, notch on non-notch displays, hide in fullscreen, hover vs click to expand, haptics/sounds, per-widget toggles. | 11 | – | Settings › Notch (Cupertino Settings) | P0 |

## 5. Feature spec: lock screen (keep it in the compositor, `src/auth/`)

| # | Feature | Refs | Details | Data | Priority |
|---|---|---|---|---|---|
| L1 | **Full Art & Depth layout.** | 01, 09, 15 | Art scaled to cover; a 1.3× blurred (σ ≈ 48 px) copy behind it to fill edges; a radial vignette (centre 0%, edges 35% black); a bottom gradient to 55% black under the controls | MPRIS art (`file://` or `https://` cached) | P0 |
| L2 | **Single-line clock** under the notch: time bold, date regular at 70%; a tap toggles big/small (ref-22's compress button). | 01, 09, 22 | Use the compositor clock, Inter Display, tabular numerals | – | P0 |
| L3 | **Depth occlusion.** The subject mask is drawn over the clock. | 15 | Compute a person/subject mask **once per track** (or per wallpaper) offline: MediaPipe selfie segmentation (about 250 KB tflite) or U²-Netp ONNX (about 4.7 MB) via onnxruntime on demand. Cache the mask PNG next to the art cache. Render order: art → clock → masked subject → controls | Art | P1 |
| L4 | **Motion art.** | 15, 22 | Use a video when the player provides an animated cover; else a subtle Ken Burns pan/zoom (0.5%/s) on the still art | Player-specific; usually not available on Linux | P2 |
| L5 | **Glass controls cluster:** title/artist, ☆ (love, if MPRIS supports it), ⋯ (menu: go to album, share), scrubber, shuffle, prev/play/next, repeat, volume. | 01, 08, 09, 10 | Width about 32% of the screen (min 420 px); glyphs white with a 20% drop shadow; no panel in Depth, a glass panel in the split layouts | MPRIS `Shuffle`, `LoopStatus`, `Volume` | P0 |
| L6 | **Live Lyrics layout.** Art and controls on the left half; the right half has the lyrics. | 10 | Active line 30 px bold white with a word-progress fill; next lines 40% plus a Gaussian blur of 0/1.5/3/4.5 px; a 400 ms ease-in-out scroll; the clock moves to the top right | LRCLIB (shared lib with the island) | P0 |
| L7 | **Playing Next layout.** | 08 | Heading 22 px bold, `Continue Playing` secondary; shuffle and repeat capsules; rows with 44 px art | MPRIS TrackList | P1 |
| L8 | **Corner controls:** an output button bottom-left (a picker sheet) and a segmented pill bottom-right (Depth / Lyrics / Queue; Depth is the default when tapping the active segment again). | 01, 08, 10 | Glass circles 40 px; the pill 2×36 px segments | PipeWire | P0 |
| L9 | **Ambient wash:** the art's 3 dominant colours as large blurred blobs moving slowly (about 60 s loop). | 08, 10 | k-means on a 32×32 art thumbnail | – | P1 |
| L10 | **No media playing:** fall back to the wallpaper, the big clock, and widgets (calendar, weather, Pomodoro). | – | Our existing classic/glance/editorial layouts | – | P0 (exists) |
| L11 | **Unlock:** password, fingerprint, greetd (ours); a shake on failure; `Enter Password` capsule. | ag 16 | Keep ours | PAM, fprintd | exists |
| L12 | **Security:** media controls work while locked (play/pause/skip, volume, output), but **no queue editing, no lyrics search typing, and no notifications content** unless allowed in Settings. | – | – | – | P0 |

## 6. Design tokens (notch and lock)

```yaml
color:
  island.black:        "#000000"            # opaque OLED black (refs 02, 03, 04, 17, 20, 23)
  island.rim:          "rgba(255,255,255,0.08)"   # 1px hairline (ref-03)
  island.glass.tint:   "rgba(16,18,24,0.55)"      # glass material (ref-11 median #132632 over blue)
  text.primary:        "#F5F5F7"
  text.secondary:      "rgba(255,255,255,0.62)"
  text.tertiary:       "rgba(255,255,255,0.38)"
  control.fill:        "#2C2C2E"            # circular 18–34 px buttons
  control.fillActive:  "#3A3A3C"            # active tab dot (ref-03)
  pill.track:          "#1D1D1F"            # segmented track (ref-16)
  pill.active:         "#F5F5F7"            # segmented active (black text)
  scrubber.track:      "#181818" (island) / "rgba(255,255,255,0.30)" (lock)
  scrubber.fill:       "#8B8B8B" (island) / "#FFFFFF" (lock)
  red:                 "#F93E42"            # calendar day + today circle (~systemRed dark #FF453A)
  red.muted:           "#8A252D"            # ISO week
  event.indigo:        "#797BF9" on "rgba(121,123,249,0.18)"
  event.orange:        "#F7753F"/"#FB8A02" on "rgba(251,138,2,0.18)"
  event.blue:          "#006FFA" on "rgba(0,111,250,0.18)"
  event.purple:        "#BF5AF2" on "rgba(191,90,242,0.18)"
  weather.day:         "linear(#5A90DF → #3F74C6)"   # median #5183CC
  select.blue:         "#0A84FF" (fill tiles: "#0091FF")
  success.green:       "#30D158" (ring sample #26CE53, toast check #35D978)
  amber:               "#FF9F0A" (sampled #FF9600 / #F69205; dim ticks #AA6508)
  teal:                "#66E1C4" on "#1E4541"  # cleaner sparkle
  coral.eq:            "#FF6B5E"           # equaliser / event activity
  ai.claude:           "#C47347"
  ai.codex:            "#FF453A"
  toast.bg:            "rgba(41,46,53,0.92)"   # #292E35
radius:
  island.idle: 12          # h/2 for compact pills
  island.expanded: 28      # 26–32; measured ≈ 0.10 × width on ref-03, ≈ 0.07 on ref-23
  island.ears: 14          # inverse radius where flush with bezel
  card: 12  tile.selected: 16  art.small: 4  art.list: 6  art.large: 10  weather.card: 18
  button.circle: 50%  tabPill: 50%  slider.capsule: 50%
spacing:  outer padding 16, inner gap 10–12, column divider 1px rgba(255,255,255,0.10), island → tab pill gap 8, pill → toast gap 8
blur:     island glass σ 30 + saturation 1.6; lock ambient σ 48–64 at 1.3× scale; lyrics fall-off 0 / 1.5 / 3 / 4.5 px
type (Inter; Inter Display ≥ 20px; tabular figures for every number):
  hud.label 11/500  title 15/600  subtitle 13/400  meta 11/500(tnum)
  cal.weekday 12/700 caps  cal.date 12/700  grid 11/600
  pomodoro.time 28/600 tnum  storage.big 22/700
  lock.clock 34/700 + date 34/400@70%   lock.title 16/600  lyric.active 30/700  lyric.other 30/700@40%
  queue.heading 22/700
motion (port src/scene/motion.h Spring {response, dampingRatio}):
  island.open:   response 0.38s, damping 0.80   # slight overshoot
  island.close:  response 0.30s, damping 1.00
  island.morph-between-tabs: response 0.34, damping 0.86
  tri.split:     response 0.42, damping 0.72 (visible separation bounce)
  content.fade:  160–220 ms ease-out (fade in after 40% of the size spring)
  hover.delay: 150 ms in / 300 ms out   hud.dwell: 1.5 s (2.5 s for AirPods)
  lyric.scroll: 400 ms ease-in-out    marquee: 30 px/s with a 12 px edge fade
  toast: slide 12 px up + fade, 240 ms, auto-hide 3 s
  reduce-motion: every spring → 120 ms cross-fade
```

## 7. General distro design (from all refs, including 25–28)

| Area | From the refs | What grok-master-rewrite has | Missing or recommended |
|---|---|---|---|
| **Wallpapers** | High-saturation photographic and 3D abstracts (ice 11, dunes 05/06, liquid chrome 20/21, ribbons 26) | 5 wallpapers from Aarav (wave, sunset street, boat, sea, abstract); a wallpaper module; decoration scenes | Add a "dynamic" family (light/dark variants plus time-of-day), and depth-ready wallpapers (a subject mask for the lock clock occlusion). Generate our own rather than shipping Apple or Windows-concept art. |
| **Glass material** | Two materials: **opaque black** for the notch, and **translucent glass** (ref-11, 21) for panels; Windows-concept **acrylic with a hue tint** (magenta in 25, 27, 28; white in 26) | `cutefish-surface-blur-v1` glass lens with tint, rim and saturation; Control Center › Appearance; notch material setting | Add a **wallpaper-derived tint** (the acrylic in 27/28 takes its colour from the wallpaper) and a light-mode glass (26). One `Material` enum everywhere: Black, Glass Clear, Glass Tinted, Acrylic(hue). |
| **Dock / taskbar widgets** | ref-25: weather, stock and a media tile left of a floating taskbar; ref-26: tray and clock capsules plus a notification badge | Dock with magnification and a Downloads stack; menu bar with status items; desktop widgets (calendar, live weather) | An optional **"Dock widgets" strip** (weather, media mini-player, stock, Pomodoro) docked left of the Dock, using the island's widget cards (shared code). An optional **floating clock capsule** for users who hide the menu bar. |
| **Desktop clock** | ref-26: a big centred clock | Lock layouts (editorial, glance) | A desktop "Glance" layer (a big clock plus a weather chip), off by default. |
| **Files: tags** | ref-27: **tag chips at the bottom** (Work, Important, Project, Design, Family, Trips, Finance), a tag tab | Colour tags with a Tags sidebar section; Gallery and Columns views | A bottom **tag chip bar** (filter by tag), the **tag as a tab** (`● Important`), a tag toolbar button, and default tag names like ref-27. |
| **Files: Drag and Collect** | ref-27/28: a collect bin; drag items in from many folders, then act on them all | – (the shelf exists only in the island) | **Unify with the island shelf**: a "Collect" panel in Files *is* the shelf (same `shelf.json`, same actions: zip, shrink, folder). One feature, two entry points. |
| **Snap with thumbnails** | ref-28: after snapping one window, the other half shows **live thumbnails** of open windows to pick | Snap Layouts popover, split view, Stage Manager (thumbnails are screen crops because per-window capture fails in the VM) | A **snap assist** picker on the free half using real per-window textures (the compositor owns them, so no capture protocol is needed in-process). Fixes the Stage Manager thumbnails as well. |
| **Floating, rounded everything** | Floating dock, capsules, 10–28 px radii | The Dock floats; menu bar | Audit radii against one scale: 6 / 10 / 12 / 16 / 20 / 28. |
| **Typography** | SF Pro look | Inter (from the antigravity Theme) | Inter plus Inter Display, tabular numbers on every clock and timer; check that fonts-inter is on the ISO (the CJK fonts were kept). |
| **Iconography** | SF Symbols-style outline/filled glyphs | Mixed Unicode glyphs in island.cpp (⌗ ● ⌕ ☾ ⌘ ⚙ ⏻ ▦) | **Replace the Unicode glyphs with a real SVG symbol set** (Lucide or Phosphor, MIT; about 300 KB for the subset) rendered by Skia. This alone closes much of the visual gap. |

## 8. Phased build plan

Effort is in focused engineer-days (agent-days are similar), assuming one person.

| Phase | Work | Effort | Exit gate |
|---|---|---|---|
| 0 | **Decisions** (the questions below). Freeze the tokens (§6). Pick the icon set. | 0.5 d | Answers recorded |
| 1 | **Compositor:** `cutefish_shell_v1` v2 `island` role (trusted, top-centre, above fullscreen, input-region passthrough, notch-rect event). Make sure blur `set_shape` and the buffer commit atomically. Tests in `protocol_binding_test`. | 2–3 d | A test client draws a springing pill with glass at 60 fps on a GPU VM |
| 2 | **`nexiloop-island` skeleton:** the toolkit app, the shape path with ears, springs (shared motion.h), states idle/compact/tri/peek/expanded/hud, the tab pill, toasts, the `org.nexiloop.Island` D-Bus interface moved from the compositor (keeping its API), a systemd user unit with restart. Remove island.cpp from the compositor once at parity. | 3–4 d | Our 6.5 screenshots reproduced out of process; crash-restart test |
| 3 | **Media:** MPRIS art with a cache, the L badge, equaliser, scrubber, queue (TrackList), the LRCLIB lyrics library (shared), output picker. Pixel-compare with ref-03 and ref-07 using an overlay. | 3 d | Side-by-side diff with refs 03, 07, 22 |
| 4 | **Calendar, weather, widgets dashboard and edit mode**, Pomodoro ruler | 3–4 d | refs 02, 05, 06, 24 |
| 5 | **Shelf:** DnD in and out, previews, zip/unzip, shrink, new folder, folder drops, pinned, tracked folders (inotify), toasts; share it with Files "Collect" | 4 d | refs 12, 13, 14, 21 |
| 6 | **HUDs:** AirPods ring (BlueZ Battery1), volume and brightness restyle, charging; the tri-island split and the peek marquee | 2 d | refs 04, 18, 19 |
| 7 | **Cleaner, mixer, AI usage**, plus Notes, Clipboard and System widgets | 3–4 d | refs 17, 20, 23 |
| 8 | **Lock:** the `media_scene` library; Full Art & Depth, Lyrics (word highlight), Playing Next, corner controls, ambient wash; then the depth mask (on demand) | 4–5 d (+2 d depth) | refs 01, 08, 09, 10, 15 |
| 9 | **Distro design:** SVG icon set swap, Dock widgets, Files tag chips and Collect, snap assist with real thumbnails, light glass | 5–7 d | refs 25–28 |
| 10 | **Budgets:** measure PSS on a **GPU VM** (the island under 35 MB), disk delta (under 3 MB), frame time of the morph (under 8 ms) | 1 d | Numbers in REPORT.md |

**Total ≈ 30–40 days for everything, or about 12–15 days for P0 only** (phases 1–5 core and 8 without depth).

### Risks

1. **MPRIS gaps.** Spotify and browsers don't expose TrackList (no queue), and there are no animated covers. *Mitigation:* honest empty states, plus a Ken Burns effect on the still art.
2. **LRCLIB availability and rate limits.** *Mitigation:* the local `.lrc` first, then a cache, then a polite user-agent.
3. **Depth segmentation cost.** It needs onnxruntime (about 15 MB) unless we use the tiny MediaPipe tflite path. *Mitigation:* make it an on-demand package, like Wine.
4. **Detecting the hardware notch on Linux.** Only some laptops expose it (Asahi MacBooks via DT; most x86 laptops have none). *Mitigation:* a config file and a Settings toggle.
5. **Copyright and trade dress.** See Q1.
6. **VM limits.** llvmpipe makes blur and springs look janky. Judge the look on a GPU.
7. **Moving the island out of the compositor** must keep the agent approval path secure: approvals must stay trusted-only, so check the D-Bus caller.

## 9. Questions for Aarav

1. **"Exactly as is":** Droppy (getdroppy.app) is a commercial Mac app. Do you want a *pixel-faithful* clone of its layouts (sizes, colours, interactions), which is legally OK for UI patterns, with **our own name, icons and copy**? Copying its icons, marketing text or name is not OK. We'd also never ship the album covers (Dua Lipa, Sabrina Carpenter, Benson Boone) or the Windows 12 concept art; we'd use our own demo art. OK?
2. **Process model:** are you happy with a **separate `nexiloop-island` process on our own toolkit (≈ 2 MB, ≈ 30 MB RAM)** instead of Quickshell (≈ 10 MB disk, 100–230 MB RAM, and needs layer-shell)? Or is Quickshell specifically important to you, for example to reuse the antigravity QML or to let users theme it with QML?
3. **Displays without a notch:** always show the island (floating pill), show it only on notched panels, or let the user choose (with the default "always")?
4. **Notch material default:** opaque black (refs 02–07) or glass (ref-11)?
5. **Expand trigger:** hover (Droppy default, ref-22 "a hover away") or click? And should a drag of files always open the shelf?
6. **AI usage widget:** which services, and from which data? Claude (Anthropic usage API or Claude Code local logs), Codex/OpenAI, Grok/xAI, Cursor, Gemini? Real API keys mean storing secrets in our keyring. OK?
7. **Weather provider:** Open-Meteo (no key, free) or another one? Default location: automatic (GeoClue) or set in the Setup Assistant?
8. **Calendar source:** local ICS plus CalDAV through our Calendar app, or also Google/Outlook via online accounts?
9. **Widget picker scope:** all 11 from ref-06 (Weather, Now Playing, Pomodoro, Calendar, Notes, Clipboard, System, Text Capture, Audio, Remover, Lyrics) plus our AI Usage and Cleaner? Text Capture (OCR) and Remover need about 5 MB downloads each on first use. OK as on-demand installs?
10. **Lock screen depth effect:** worth an on-demand ML download (about 5–15 MB) for the subject-over-clock effect, or skip it?
11. **Lock screen privacy:** should lyrics, the queue and notification previews show while locked by default?
12. **Windows 12 concept (refs 25–28):** should nexiloop borrow the **Dock widgets strip, Files tag chips, Drag and Collect and snap assist**, or were those only for inspiration? Do you want a light-mode desktop like ref-26?
13. **AirPods detail:** is the single battery ring (from BlueZ) enough, or do you want left/right/case batteries? That needs Apple's AAP protocol and is less reliable.
14. **Order:** should the notch work start after the current overnight to-do list finishes, or pause it?
