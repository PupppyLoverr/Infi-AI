# Hi-Fi browser and notch upgrades: plan

Status: approved 2026-12-06. Order: notch upgrades first, then Hi-Fi.

## Decisions

- Hi-Fi is `nexiloop-ask` (os/nexiloop/ask, WebKit via cutefish-webkit) renamed and grown, not a new engine.
- Size: Hi-Fi's own package under 50 MB. WebKit stays a shared system library (about 95 MB plus
  32 MB JavaScriptCore on Debian 13) and is not counted. Servo was rejected: 49 MB compressed
  download for v0.8.0 and weaker site compatibility.
- RAM: under 100 MB with 5 tabs is only expected with tab sleeping (one live tab, four suspended
  to a snapshot). Unmeasured; the first Hi-Fi step is the measurement.
- Notch: editing Grok's notch is allowed for this work, but every existing page keeps its layout
  and behaviour. Additions are additive; defaults reproduce today's look.

## Part 1: Notch

- New widgets (14 exist): Battery and power, Network and Bluetooth, Timer and stopwatch, World
  clock, Reminders, Downloads, Quick toggles, Hi-Fi tabs and agent status, Stocks or crypto,
  Calculator and unit converter. Every value comes from the device or the widget says there is none.
- Theme options on top of Black / Liquid Glass / Acrylic: accent colour, tint, corner style, size
  (compact / regular / large), glow on or off, per-widget colour.
- Icons: one consistent set (single weight and size grid) across widgets.
- Settings > Notch exposes all of it with a live preview.

## Part 2: Hi-Fi

- Approvals before payments, deletions, sending messages and anything unclear: card with amount,
  account, exact words and recipient; Deny / Approve in the window and the notch.
- Click preview: screenshot with the target marked before the agent presses it.
- Undo: restorable bin where the site allows it; every agent action logged.
- Bring your own model through the nL Intelligence harness picker.
- AI off switch plus per-feature toggles (agent in new tabs, page summaries).
- Spaces, pinned tabs, vertical tabs, command bar, import from Firefox and Chromium.
- Customise: Auto / Light / Dark, density, tab layout, type, optional dither and grain.
- Agent Spaces (as in ego): each agent gets its own group of tabs, never steals focus; a
  `hifi-browser` command opens a Space, loads pages, snapshots, clicks, types and resumes by ID;
  parallel agents, live watch, Take over; optional separate cookie jar per Space.
- Not included: Chrome extensions, Ask's "Handle" phone agent.

## Order of work

1. Notch widgets, themes and icons; Settings pane; screenshots.
2. Measure WebKit RAM with 5 tabs, with and without sleeping.
3. Rename to Hi-Fi; tabs, Spaces, tab sleeping, new look.
4. Agent Spaces and `hifi-browser`.
5. Approvals, click preview, undo, AI switch, import.
6. Tests, size and RAM report, live screenshots.

## Status (implemented)

Notch widgets, themes and icons, and the Hi-Fi browser with agent Spaces, approvals, undo,
import, `hifi-browser` and the Hi-Fi notch widget are implemented. Measurements and what was
checked live are in `docs/consolidation/HIFI-REPORT.md`.

- Package budget: met (about 1 MB installed).
- RAM budget (under 100 MB with 5 tabs): **not met**. Measured 377 MB with four tabs asleep and
  776 MB all live, in a software-rendered VM.
