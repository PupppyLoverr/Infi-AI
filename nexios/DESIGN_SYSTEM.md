# NexiOS design system

## Principles

1. **Calm graphite, expressive state.** Structure is neutral. Accent marks what is active, live, or actionable.
2. **Glass must earn its place.** Translucency is used on layered system surfaces where context matters; critical controls can become solid.
3. **Honest affordances.** A control that does not change real state is labelled as a boundary or not shipped.
4. **One operating system, two forms.** Phone and tablet share tokens but not layout density or multitasking behaviour.
5. **Accessible by default.** Contrast, scalable type, keyboard/pointer reachability, reduced motion, and reduced transparency are product requirements.

## Colour tokens

| Token | Dark | Light | Use |
|---|---|---|---|
| `bg` | `#07080C` | `#EEF0F6` | prototype harness / deepest background |
| `surface` | `#171922` | `#FFFFFF` | solid cards and app frames |
| `surface-glass` | `rgba(20,22,30,.68)` | `rgba(255,255,255,.62)` | layered shell surfaces |
| `text` | `#F5F5F7` | `#171922` | primary text |
| `text-dim` | `rgba(245,245,247,.66)` | `rgba(23,25,34,.68)` | secondary text only |
| `hairline` | `rgba(255,255,255,.14)` | `rgba(0,0,0,.12)` | separators |
| `accent` | `#0A84FF` default | `#0A84FF` default | live state and primary actions |
| `danger` | `#FF6B61` | `#D94339` | destructive actions |
| `warning` | `#F4B942` | `#9A6800` | incomplete integration notices |

Accent presets: blue `#0A84FF`, violet `#7A5CFF`, teal `#00B8A9`, coral `#F55D3E`, amber `#F4B942`, monochrome `#F5F5F7`.

## Typography

- Face: Inter Variable in the prototype.
- Display clock: 64–110 px, tight negative tracking, weight ~760.
- App titles: 22 px, weight 700, negative tracking.
- Section titles: 16 px, weight 650.
- Body/control text: 12–14 px.
- Metadata: 10–12 px; never used for long body copy.
- Font scaling: 85–130% in Settings; affects the shell immediately.

## Shape, spacing, and layout

- Base grid: 4 px.
- Common gaps: 8, 10, 12, 14, 16, 18 px.
- Small controls: 12–16 px radius.
- Cards/sheets: 18–28 px radius.
- Phone shell radius: 42 px exterior, 34 px screen.
- Tablet shell radius: 30 px exterior, 23 px screen.
- Phone home grid: 4–6 columns.
- Tablet home grid: at least 5 columns, usually 6–8 depending preference.

## Materials

| Material | Behaviour | Use |
|---|---|---|
| Glass | restrained blur, saturation lift, translucent tint | system panels and app chrome |
| Translucent | lighter blur/tint | low-risk layered cards |
| Solid | opaque fill | legibility-critical and reduced-transparency mode |

Reduced transparency forces solid treatment. The long-term Android implementation should adapt density based on wallpaper luminance and content contrast, inspired by the documented Solyra material model but implemented independently.

## Motion

- Standard easing: `cubic-bezier(.2,.8,.2,1)`.
- Micro-interactions: 160 ms.
- Surface expansion: 240 ms.
- Boot pulse: 1.1 s loop.
- Reduced motion overrides decorative animation and transition duration.
- Target Android implementation must measure frame stability; no performance claim is made from this prototype.

## Iconography and brand

The current mark is a simple geometric `N` in a rounded square. Native Android app icons are original locally rendered geometric line icons with per-surface accent colours; they avoid font-dependent Unicode glyphs and do not copy Nothing/Apple/Samsung/OnePlus assets or trademarks.

## Nexi Dynamic

Nexi Dynamic is an expandable black contextual surface:

- compact state: live dot, title, concise detail
- expanded state: progress, contextual actions, cancellation/open actions
- media, timer, AI, Connect, transfer, call, idle kinds
- no fabricated hardware dependency; cutout adaptation remains a target-platform task

## Accessibility rules

- Touch targets target at least 44×44 px in production Android; some prototype desktop-density controls are smaller and remain a known gap.
- Controls expose labels, `aria-pressed`/`aria-expanded` where appropriate in the prototype.
- Sensitive notification content is hidden by default.
- Reduced motion and reduced transparency are user-controlled.
- Light and dark themes must both preserve contrast.
- Screen-reader validation on Android/TalkBack remains unverified until an Android build exists.

## Responsive rules

Phone:

- single-column apps
- bottom dock
- compact home grid
- modal/full-screen app presentation

Tablet:

- wider shell and multi-column settings
- persistent/floating taskbar concept
- split-view app pairing
- larger drawer grid
- pointer/keyboard expectations documented for target platform

Desktop-windowing, stylus, and external display support are not claimed.
