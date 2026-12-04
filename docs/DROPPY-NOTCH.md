# Droppy, read off its 23 screenshots: the notch we are matching

Status: **spec + phases 1 and 2 in the code** (2026-12-01), on branch
`capy-rewrite`. The island lives in
`os/cutefish/cutefish-compositor/src/shell/island/`; §3 says what changed,
§4 what each remaining Droppy surface still needs.

Reference: 23 screenshots of **Droppy**, a Dynamic Island for macOS
(`~/Desktop` set of 2026-11-27, 17:08–17:15). Every number below is measured
from those PNGs by connected-component segmentation, corner-arc fitting,
per-region colour sampling and OCR at 3–8× — not eyeballed. The full
measurement logs are `~/.capy/work/droppy-spec-0.md` (island states),
`droppy-spec-8.md` (panels and widgets) and `droppy-spec-16.md` (lock screen
and marketing); this file is the summary an engineer builds from.

**Vision was not available for this pass.** `read` on every one of the 23
PNGs returns "this route does not support image tool results", on
`particle-1` and on a `google/gemini-4-neon` subagent alike, so nothing here
is an impression of a picture: it is pixels, fitted curves and histogram
values. Where a value is normative rather than measured it says so.

---

## 1. The system, in ten numbers

| | |
|---|---|
| **Island fill** | `#000000`–`#030306`, α ≈ 0.94 over a backdrop blur; 5–10 % of a bright wallpaper bleeds through at the edges and the foot only |
| **Chrome** | one 1 px hairline on the top edge, white 30 % at its middle, gone before the corners, ~10 % along the foot. No specular streak, no rim on the other three sides, no accent in the chrome anywhere |
| **Widths** | 171 (every narrow state) → 433 → 600 → 681 → 1056 |
| **Heights** | 91 → 118 → 158 → 202 → 219 → 252 → 700 |
| **Header module** | fixed **91 px tall**, pixel-identical across the 91/219/252 states: art 32 (r 7) at +8,+8; title at +6 from the art (13 px semibold `#EEEEEE`); artist 11 `#949494`; times 8.5 tabular `#8F8F8F`; scrub rail 2 px (white 12 % / 90 %); transport on a **30.75 px pitch**, bare white 85 % |
| **Radii** | 13.5 at 91–252 tall; 15–22 at 158–202; 25.5 at 700; **47 px** for expanded panels (constant, not proportional); 27 px for menu-bar popovers; capsules = h/2 |
| **Type** | one scale — 13 semibold title, 11 regular subtitle, 8.5 tabular meta — multiplied by the surface's scale; above 250 tall the title steps to 22–26. Weight, not size, separates adjacent lines |
| **Cards** | white at 6–8 % over the black, radius 10–12, no border; controls are 47 px circles on a 56 px pitch in panels, 24–31 px targets in the narrow states |
| **Accents** | only inside content: calendar red `#C22E31`, event blue `#0865D9`, amber `#C78536`, clipboard blue `#0A5AD8`, success `#39D779`, selection `#008EFB`/`#0091FF`, agent red `#EA7B78`, timer amber `#EC9F2E` |
| **Motion** | one surface interpolating width and height with content cross-fading at thresholds; the top edge is pinned, the bottom grows; the queue slides in under a mask; lyrics scroll a line at a time over ~250 ms |

The single most useful structural finding: **states are not separate layouts.**
Every music state is the same 91-tall header module with a panel appended
underneath — lyrics add 128 px, the queue adds 161 px — so an expansion only
ever animates the bottom edge while width, header and controls stay put.

---

## 2. Image by image

### `170813` — three panes: player · agenda · weather
1092 × 717 desktop. Island **600 × 118, r 19**, three columns at 36 / 32 / 29 %
with 6 px gutters and 6 px outer padding.
- **Player (218 wide):** art 36 (r 8), title `Levitating` 17 semibold `#EEEEEE`, artist 10 `#949494`, an "E" badge, `⋯` at the trailing edge; progress `1:06 ——— −2:18` with a 2 px rail; five transport icons on a left-aligned cluster at 85 % white.
- **Agenda (194):** right-aligned header `MON 23 W48` in calendar red, then three rows on a 30 px pitch, each a 5 px coloured bar + title (14 semibold) + time (11 at 55 %), tinted fills `#031E3B` / `#3F1F04`; a fourth row at 40 % is the "add" affordance.
- **Weather card (175 × 100, r 10):** vertical blue gradient `#4E7ABF → #608CCB`, temperature ~28 light, condition, `H:26° L:16°`, then four forecast columns.
- **Resting pill** 80 × 25 hangs 9 px below the island: three icons at 24 px pitch.
- **Feature:** a three-source dashboard — now playing, today's agenda, weather — in one surface.

### `170818` — three panes + app drawer + confirm row
1157 × 436. Island **681 × 202, r 22**; columns 30 / 42 / 22 % separated by 13 px *soft slots* (blurred gaps, luminance ≈ 40) rather than hairlines.
- Player is the same 91 module at 1.39×; calendar column splits into an agenda list and a month grid (weekday initials on an 18 px pitch, six 21 px day rows, today in accent red, month switch `‹ NOV ›`); focus column is a `Focus | Break` segmented control, a 13-bar streak graph on a 6 px pitch, a control row and `25:00`.
- A full-width **app drawer** strip (icons at 24 px pitch with 8 px labels) and a cancel/confirm pair at its right, over the island's lower band.
- **Feature:** the island becomes a mini desktop — launcher, calendar and focus timer, dismissed with one confirm row.

### `170826` — clipboard shelf with a context menu
1136 × 292. Island **433 × 158, r 15**, 10 px padding. Header: filter chips (`Clipboard` selected, `Work`, `Personal`) 18 px tall, gear at the right. Body: **116 × 116 cards on a 7 px gap**, the fourth clipped by the edge, so the row scrolls horizontally. Each card: a 15 px header pill (status dot, type label, age), a 92 px body (text / centred link glyph / full-bleed colour swatch), a 6 px footer caption. A five-row context menu (Copy ⌘C, Pin ⌘P, Add to favourites ★, Open ⌘O, Delete ⌫) overlays it, black 92 %, r 12, 17 px rows.
- **Feature:** clipboard history as a shelf of typed cards, with a right-click menu and an overlay panel.

### `170834` — compact player (the base unit)
443 × 165 crop. Island **171 × 91, r 13.5**, 8 px padding, three rows: identity (art 32 r 7, title 13, badge, `⋯`), scrub (`1:06` / 2 px rail / `−2:18`), transport (five icons on a **30.75–31 px pitch**, middle exactly on the island's centre, 18 px left inset and 16 px right). Monochrome white-on-black; the artwork is the only colour; play/pause is the only control at 95 % vs 80–85 % for the rest.
- **Built in phase 1** (see §3). Everything else in Droppy hangs off this state.

### `170848` — player + karaoke lyrics
**171 × 219, r 13.5**: the same 91 header, then three centred lyric lines on a **19 px pitch** (active bold full white, the neighbours 42 % and 30 %), then a 17 px circular action at the bottom right. Width and header unchanged — height is the only thing that moved.
- **Feature:** synced lyrics in the island. **Needs** a lyrics source (LRC/time-stamped text) keyed by track, and a track-position hook, which GSMTC does not give us.

### `170859` — player + playing-next queue
**171 × 252, r 13.5**: header, a 1 px white 8 % separator inset 8 px, the label `Playing Next` (8 px, 600, 55 %), then four rows on a **30 px pitch** (thumb 22 r 5, title 10 semibold, artist 9 at 50 %, a trailing queue glyph at 40 %); the fourth row is flush to the bottom padding, implying scroll.
- **Feature:** the queue in the island. **Needs** a queue read (Spotify/Apple Music/browser) — GSMTC exposes the current session only.

### `171023` — full-window player with the queue rail
1112 × 737. Panel **1056 × 700, r 25.5**: art field 56 % (blurred cover, darkened 25 %, r 18) with the transport overlay in its lower third (title 14, artist 12, 4 px progress, five 24 px icons, a 2 px volume slider, output glyph, two 24 px circles), a queue rail 44 % (black 88 % over a blurred copy of the cover) with `Playing Next` 26 semibold and **48 × 48 thumbs on a 57.5 px pitch**, and the clock `08:21 Sun, 22 Nov` top right at 15 px, weight as the separator.
- **Feature:** the music player as a window-sized surface, cover as the ground.

### `171029` — immersive player, queue closed
**1056 × 703, r 25.5**: artwork bleeds to all four edges, ~40 px blur, vignetted; the clock centred 67 px below the top; a left-aligned text stack (title 14, artist 12 at 70 %, 11 px scrubber, transport on a 64 px pitch, 2 px volume) with no scrim — legibility comes from the blur. Closing the queue moves height by 3 px and slides the rail under a mask.
- **Feature:** ambient mode, the state a person leaves on while music plays.

### `171046` — full-art now-playing, lyrics column
A whole display: art full-bleed at 55 % width, lyrics column at 45 % (active line 19 semibold, neighbours 15 at 35–45 %, pitch 55–62), a floating transport cluster with no container at all, sitting on the artwork's darkest region. Star and `⋯` on the title row; 7 px played segment over a 4 px track.
- **Feature:** lyrics as a full-screen reading surface, no chrome.

### `171057` — calendar dropdown under the menu bar
1120 × 263. Menu bar 26 px `#050505`; panel **237 × 114, r 27 (0.237 H)** — the compact-popover token — two columns: agenda cards (navy `(19,16,43)`, amber `(31,15,13)`, 9 px apart) and a month grid on a 16 px column pitch / 14 px row pitch, the selected day 26 on a 13 px red disc. Panel material is a **downward alpha ramp**: black 100 % at the top edge to 46 % at the foot.
- **Feature:** the menu-bar calendar popover; the ramp is the material rule for every menu-bar-anchored panel.

### `171111` — expanded shelf with selection and toast
1010 × 608. Panel **858 × 311, r 47** (constant radius, 0.151 H), padding 25/22/24. Row 1: five **47 px circles on a 56 px pitch** (`#262626`, one selected `#002B4D` fill with a `#0091FF` glyph). Row 2: four tiles on a 205 px pitch, cell 195 × 200, the selected one filled `#0091FF` at r 25 with its thumbnail at natural size and its title/meta inverted. A floating nav pill (capsule 198 × 46, chroma-stripped white) and a toast (642 × 54, r 27, black 92 %, `#39D779` check disc).
- **Feature:** the file shelf with a selection model (tool selection tints 17 %; object selection fills solid) and a compression toast.

### `171137` — same shelf, three items
**850 × 312** — within 8 px of the four-item panel, so the panel is a fixed size, not content-hugging. Columns are left-aligned from a 25 px inset and empty space stays on the right; the nav pill's badge counts the items (4 → 3).
- **Feature:** fixed-size shelf; the count badge is the only thing that changes.

### `171147` — six-item feature grid
Marketing, no container: two rows of three, icons 61 px tall, bold lead-in 19 semibold, body 19 regular `#8E8E93` at 70 %, pitch 462 / 279.
- **Feature:** the empty-shelf explainer — what the shelf does before the first drop.

### `171156` — lock-screen player, punched-through clock
**36 × 18, r 9** island, opaque `#000` on a luminance-1 backdrop, sitting *inside* a single-line clock (`14:30 … 3 Nov`) whose middle word is occluded and re-emerges after it. The clock is one string laid out behind the island, so expansion must re-lay it out rather than clip it. Transport on a 77 px pitch, 4 px scrubber with a 6 px played segment, a 46 px display-mode circle and a two-icon pill at the foot.
- **Feature:** the lock screen — the island as part of the clock, not an overlay on it.

### `171205` — segmented control and CTA
Trough 539 × 68 (capsule) `#1D1D1F`, white selected capsule 200 × 55 with a **6.5 px inset** on every side, CTA 306 × 70 `#333336` with a 45 px white circle carrying a black plus.
- **Feature:** the control set Drappy uses for `Live Lyrics | Playing Next` — the switch between the two panels of the player state.

### `171238` — storage cleaner widget
Card **673 × 387, r 47**, opaque black, 17 px inset. `927.5 GB` at 24 semibold, `of 994.4 GB` at 14 (55 %), a capacity trough of **5 px cells on an 8 px pitch** (70 × 6) coloured by owner (`#0091FF` / orange 60 % / grey), a four-item legend, a drop prompt at 45 %, and two 45 px action circles (teal `(31,112,94)`, `#262626`).
- **Feature:** a storage/usage widget with a micro-grid bar. **Needs** disk usage and per-category sizes.

### `171254` — "three things at once", one merged island
Marketing hero. Island **311 × 107** holding a calendar slot over a coding-agent task row; headline cap 22 on a 39 px pitch; the pointer captured over the surface.
- **Feature:** a two-source island — next event above, an agent task with its time left below.

### `171302` — the same three sources as three islands
Three capsules, all **51 tall, r 25.5 = h/2**: `57 × 51` (agent, ring Ø38 stroke 4, salmon `#EA7B78`), `197 × 51` (media, glyph + a determinate ring Ø23), `57 × 51` (focus timer, amber `#EC9F2E`). Gaps 18 / 17 px. Zero text anywhere.
- **Feature:** the resting arrangement — detached capsules, one ring per source, each a full-surface target; and the morph that merges 343 → 311 wide into `171254`'s single surface. **Part-built:** our satellites already detach; ours carries marks, not rings.

### `171312` — per-app volume panel + dock
519 × 367, **r 40 (0.109 H)**, `#090909` (3 % wallpaper bleeds through). Header: Ø35 chips (`#262626`), the speaker tinted orange. Five rows 50 px tall on a 5–6 px gap, each a **level chip whose width is the value** — measured **240 px = 100 %**, terminating on a 1 px hairline at the panel's exact centre — with the app icon in the chip, the label at 20 semibold `#E6E6E6` and the percentage right-aligned at 16 tabular `#959595`. Two-level chip brightness (25 % / 14 %) reads as the hover state.
- **Feature:** per-app volume with meters behind the labels. **Needs** a per-session volume API (Windows gives us one system level).

### `171317` — dropped-files panel + tab bar
**655 × 239, r 40**, opaque black. Header chips Ø35 plus a bare folder glyph; four cards on a **156.5 px pitch**, unselected cards nothing but icon + name + meta, the selected one a `#008EFB` chip 148 × 152 (r 17) with a 16:9 thumb and a wider meta line (`2.3 MB · 1672x941`). A 188 × 38 tab bar below with a selected capsule and a count badge.
- **Feature:** a drop target with a card grid and one selection. **Part-built:** our tray holds files, but draws tiles rather than a selectable card row.

### `171413` — lock screen + two small islands
A lock-screen mock with full-bleed art and a bottom player (`Mr Electric Blue` / `Benson Boone`, `−2:12`), plus two half-scale islands: a music island **143 × 84 (r 18)** with art 21 × 28, a 4-bar level meter, a 5 px progress row and five glyphs; and a **81 × 24** message capsule with an avatar and one line of hint text.
- **Feature:** message reply from the island, and the island scaled down to 143 px still reading as the same object.

### `171455` — Usage panel
**441 × 186, r 26 (0.14 H)**, opaque black, 18/16/17/30 padding. Header `Usage` at 8 semibold `#8E8E93` with two Ø24 chips (`#1E1E1E`, one green-tinted `#1A4630` = hover). Two gauge rings **Ø72, 6 px stroke, 86 px apart**, each with a 7 px label and a 6 px dimmed value under it.
- **Feature:** two quota gauges in the island (agent plan limits). **Needs** rate-limit data, which our harnesses already emit — this one is close.

### `171522` — "There's more. A lot more."
Two nearer-miss widgets: a Now Playing card **485 × 202** and a Pomodoro **496 × 182** whose timer is a **horizontal tick ruler** (9.1 px pitch, 2 px ticks, readout 114 × 35, accent dot `#FF9F0A`), not a dial.
- **Feature:** the Pomodoro ruler, and the confirmation that our ring-based timer should have a ruler presentation.

### How to read a radius off these
Radius is a **constant**, not a ratio: 47 px at 311, 312 and 387 tall; 27 px for menu-bar popovers; capsules everywhere else. The 13.5 px of the narrow states is the same 47 at their scale. An implementation that scales the radius with the height reads wrong at every size but one.

---

## 3. What landed, in the island

`os/cutefish/cutefish-compositor/src/shell/island/island.cpp` and `island.h`,
two commits: `fc8d6d2b` (material and the compact player) and `3038a38f`
(the drawer).

1. **Material.** Every state paints opaque `#000000` and one hairline along
   the top edge at white 30 %, inset from the corners. Removed: the `#0B0B0D`
   panel fill, the 4-sided `strokeRoundedRect` rim, and the tinted-glass
   branch. The corner is now a property of the state, not of the height:
   `kOpenRadius` 47 for the drawer, `kCompactRadius` 20 for the media card,
   `h/2` capped for the idle notch and the HUD.
2. **Compact player** (reference `170834`): `kMediaActivityWidth/Height`
   became **171 × 91** (was 228 × 64), art 32 at r 7 at +8,+8, the track at
   13 `#EEEEEE`, the artist at 11 `#949494`, the times at 9 `#8F8F8F`
   either side of a 2 px rail at +50, and previous / play-pause / next as
   24 px targets on Droppy's 30.75 px pitch at +62, wired to the real
   `MprisPlayer` calls (`previous`, `playPause`, `next`) with hit rects in
   `pointerRelease`. The green dot and the equaliser bars that used to sit in
   that card are gone — the transport replaced them.
3. **The drawer**, rebuilt rather than restyled, on `171023`/`171029`:
   - the media page is the cover as the leading field (46 % of the width,
     r 18, full height) with the track block low and left on it — title 22
     weight 600, artist 15 at 62 %, a 2 px scrubber, transport on a 46 px
     pitch — and the queue rail beside it (22 px thumbs on a 30 px row pitch,
     r 5), which is Droppy's two-material split;
   - the pane switch is Droppy's segmented trough from `171205`: a 28 px
     `#1D1D1F` capsule, the selected segment a white pill with a black label,
     the other at 62 % white, nothing stroked;
   - the tab row is the same trough, so the drawer carries one control family
     instead of five tinted pills with a stroke each;
   - lyrics run on the 19 px pitch with the active line bright and its
     neighbours at 40 % and 25 %, which is `170848`'s behaviour at this size.
4. **HUD** (262 × 90, was 224 × 108): a 40 px ring, 4 px stroke, at the
   leading edge with its glyph inside, and the reading beside it.

Verified in the captured ISO rather than by eye: the HUD measures
**262 × 90** in `docs/shots/debian/surfaces-llvmpipe/08-island-hud-volume.jpg`
(224 × 108 in the frame taken before these commits), and the drawer's tab
band carries one near-white capsule, which is the trough drawing. What the
capture cannot show is the 171 × 91 media card: the VM driver posts a generic
activity and opens drawer pages, never starting a media session, so
`m_showsPlayer` stays false and that card is not drawn in any frame.

## 4. The rest, and what each piece is waiting on

| Droppy surface | Ours today | To build it |
|---|---|---|
| Compact player 171 × 91 | **shipped** (phase 1) | — |
| Player + lyrics 171 × 219 | no lyrics | a time-stamped lyrics source (LRC from the file/ID3, or a lookup); GSMTC gives no lyrics |
| Player + queue 171 × 252 | no queue | a queue read (Spotify/Apple Music/Music web APIs); GSMTC gives the current session only |
| Three panes (player · agenda · weather) 600 × 118 | Home tab has one slot | an agenda source (Calendar) and a weather fetch; the layout is a day's work once the data is there |
| App drawer 681 × 202 | the app's launcher exists | a notch-side strip of `kx.launcher` entries and a confirm row |
| Clipboard shelf 433 × 158 with cards | Tray tab: typed tiles | card-sized tiles, filter chips, a right-click menu. Data exists |
| Full-window player 1056 × 700 | Music tab is 460 wide | a `window`-sized presentation of the player, cover as ground. Data exists |
| Immersive player 1056 × 703 | — | same, minus the rail |
| Lock-screen island 36 × 18 in the clock | — | a lock-screen surface at all (not an island feature) |
| Per-app volume panel | one system level | a per-session volume API |
| Storage cleaner 673 × 387 | — | disk usage per category |
| Usage gauges 441 × 186 | — | rate-limit windows are already emitted by the harnesses; wire them into the notch |
| Pomodoro ruler 496 × 182 | Timer with a ring | a ruler presentation of the same timer. Data exists |
| Tri-island 57/197/57 capsules | satellites (marks, 32 px) | rings and glyphs inside the capsules, 51 tall, no text |
| Lock-screen/message reply pill 81 × 24 | — | a message source |

The three that are pure layout on data we already hold — **clipboard shelf cards, the Pomodoro ruler, and the tri-island rings** — are next; the three that need a new source before a line of UI is honest — **lyrics, queue, per-app volume** — are behind those sources, because a panel drawn over invented lyrics is a lie the references can't be checked against.

---

## 5. Phase plan

1. **Done**: material (black + one hairline) and the compact player module.
2. **Next, on data we have**: the player grows downward — 171 × 219 queue and 171 × 252 "playing next" states need a queue, so instead: the *lyrics* slot becomes a **"what's playing next in this app"** placeholder only if a queue exists, and the cordon stays honest. Ship the tri-island rings, the tray's card row with selection and context menu, and the timer's ruler.
3. **Then**: rate-limit gauges (171455) and the wide three-pane Home (171254's two-row arrangement at 600 wide).
4. **Blocked on sources**: lyrics, queue, per-app volume, weather, calendar, storage split, lock screen.
