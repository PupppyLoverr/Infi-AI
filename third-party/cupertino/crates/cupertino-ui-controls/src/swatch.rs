//! A choice drawn as a picture: a small mock of a look (light, dark or both) with its name under it, or a round dot of
//! a colour. The chosen one has a ring in the accent colour. One Tab stop; a click, Space or Return chooses it.

use crate::look::{self, paint_focus_ring};
use crate::press::{Keys, Outcome, Press};
use cupertino_geometry::{Insets, Point, Rect, Size};
use cupertino_theme::ui::{Color, ColorRole, StateVariant};
use cupertino_ui_core::layout::{Constraints, ContainerKind, LayoutSpec, Measured};
use cupertino_ui_core::{
    AccessibleStates, Action, Change, Event, EventCx, MeasureCx, PaintCx, Propagation, Role,
    SemanticsCx, Widget,
};
use cupertino_ui_render::{GradientStop, Paint, PaintOp, Shape};
use cupertino_ui_text::{AttributedText, FontWeight, ParagraphStyle, TextAlign, TextStyle};

/// A look the desktop can have, as a picture.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum SwatchLook {
    Light,
    Dark,
    /// Light and dark side by side: the look follows the time of day.
    Auto,
}

/// What a [`Swatch`] shows.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum SwatchFill {
    /// A mock of a window in this look, 66 by 45 points, with a caption.
    Look(SwatchLook),
    /// A dot of this sRGB colour, 22 points across.
    Color([u8; 3]),
    /// A dot of every accent colour in turn.
    Multicolor,
    /// A mock of a window whose text and controls get smaller as the step grows, from 0 (the largest text) up: a
    /// choice of how much room the display gives its content.
    Scale(u8),
    /// A mock of the notch over a desktop, in a look (the Notch pane's theme swatches and its live preview).
    Notch(NotchMock),
}

/// How [`SwatchFill::Notch`] draws the notch.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct NotchMock {
    /// The body's colour and opacity.
    pub body: [u8; 4],
    /// Text and controls on the body.
    pub ink: [u8; 3],
    pub accent: [u8; 3],
    /// Corner roundness, 0 (square) to 100 (round); `capsule` makes the open notch a full capsule.
    pub roundness: u8,
    pub capsule: bool,
    /// 0 pill, 1 notch flush with the top, 2 dot, 3 hidden until hover.
    pub idle: u8,
    /// Open (a page under its tab strip) or idle.
    pub expanded: bool,
    pub tabs: bool,
    /// Half light, half dark (the automatic look).
    pub split: bool,
    /// The large size of the live preview, rather than a swatch.
    pub large: bool,
    /// 90 compact, 100 regular, 112 large: how much of the screen the open notch takes.
    pub scale: u8,
}

const NOTCH_SIZE: Size = Size::new(66.0, 45.0);
const NOTCH_PREVIEW_SIZE: Size = Size::new(196.0, 110.0);

/// One choice of a row of choices drawn as pictures. `label` is its name, shown under a look's mock and read to
/// assistive technology for every kind. Build its element with `Element::new`.
pub struct Swatch<M> {
    pub label: String,
    pub fill: SwatchFill,
    pub selected: bool,
    pub enabled: bool,
    pub on_press: Option<M>,
}

/// The mock's size, its corners and the gap between its ring and itself.
const LOOK_SIZE: Size = Size::new(66.0, 45.0);
const LOOK_RADIUS: f64 = 6.0;
/// The dot's diameter.
const DOT: f64 = 22.0;
/// The ring of the chosen one: its width, and the room it takes around the picture.
const RING_WIDTH: f64 = 3.0;
const DOT_RING_WIDTH: f64 = 2.0;
const RING_GAP: f64 = 1.0;
/// Between the ring's room and the caption, and the caption's size and line height.
const CAPTION_GAP: f64 = 4.0;
const CAPTION_SIZE: f32 = 11.0;
const CAPTION_HEIGHT: f64 = 14.0;
/// The mock's colours: window, sidebar strip, a row of text and the accent pill, for the light and the dark look.
const MOCK_LIGHT: [[u8; 3]; 4] = [
    [246, 246, 248],
    [226, 226, 231],
    [190, 190, 196],
    [0, 122, 255],
];
const MOCK_DARK: [[u8; 3]; 4] = [[44, 44, 48], [34, 34, 38], [96, 96, 104], [0, 122, 255]];
/// A hairline round the mock, so a light one stands apart from a light window.
const MOCK_RIM_ALPHA: f32 = 0.16;
/// The colours of the multicolour dot, from one edge to the other.
const SPECTRUM: [[u8; 3]; 6] = [
    [224, 56, 62],
    [247, 130, 27],
    [255, 199, 38],
    [98, 186, 70],
    [0, 122, 255],
    [149, 61, 150],
];

fn rgb(c: [u8; 3]) -> Color {
    Color::from_rgba8([c[0], c[1], c[2], 255])
}

impl<M> Swatch<M> {
    fn is_look(&self) -> bool {
        matches!(self.fill, SwatchFill::Look(_) | SwatchFill::Scale(_) | SwatchFill::Notch(_))
    }

    /// The room the ring takes on each side.
    fn room(&self) -> f64 {
        if self.is_look() {
            RING_GAP + RING_WIDTH
        } else {
            DOT_RING_WIDTH + RING_GAP
        }
    }

    fn picture(&self) -> Rect {
        let room = self.room();
        match self.fill {
            SwatchFill::Look(_) | SwatchFill::Scale(_) => {
                Rect::new(room, room, LOOK_SIZE.width, LOOK_SIZE.height)
            }
            SwatchFill::Notch(m) => {
                let size = if m.large { NOTCH_PREVIEW_SIZE } else { NOTCH_SIZE };
                Rect::new(room, room, size.width, size.height)
            }
            _ => Rect::new(room, room, DOT, DOT),
        }
    }
}

/// A mock of a window in `colors` (window, sidebar strip, text, pill) filling `rect`.
fn mock(cx: &mut PaintCx<'_>, rect: Rect, colors: &[[u8; 3]; 4]) {
    let fill = |cx: &mut PaintCx<'_>, r: Rect, radius: f64, c: [u8; 3]| {
        cx.push(PaintOp::Fill {
            shape: Shape::RoundedRect { rect: r, radius },
            paint: Paint::Solid(rgb(c)),
        });
    };
    fill(cx, rect, 0.0, colors[0]);
    let strip = Rect::new(
        rect.min_x(),
        rect.min_y(),
        rect.width() * 0.3,
        rect.height(),
    );
    fill(cx, strip, 0.0, colors[1]);
    // the window's buttons, as three dots
    for i in 0..3 {
        let dot = Rect::new(
            rect.min_x() + 4.0 + 4.5 * f64::from(i),
            rect.min_y() + 4.0,
            3.0,
            3.0,
        );
        fill(cx, dot, 1.5, colors[2]);
    }
    // a selected row in the strip, and lines of text in the page
    let pill = Rect::new(
        rect.min_x() + 3.0,
        rect.min_y() + 14.0,
        strip.width() - 6.0,
        6.0,
    );
    fill(cx, pill, 2.0, colors[3]);
    let page = rect.inset(Insets {
        top: 7.0,
        left: strip.width() + 6.0,
        bottom: 0.0,
        right: 6.0,
    });
    for (i, width) in [1.0, 0.75, 0.9].into_iter().enumerate() {
        let line = Rect::new(
            page.min_x(),
            page.min_y() + 6.0 * i as f64,
            page.width() * width,
            2.5,
        );
        fill(cx, line, 1.25, colors[2]);
    }
}

/// A mock of a window filling `rect` whose lines of text get thinner and more numerous as `step` grows, so that the
/// row of mocks reads from larger text to more room.
fn scale_mock(cx: &mut PaintCx<'_>, rect: Rect, step: u8, colors: &[[u8; 3]; 4]) {
    let fill = |cx: &mut PaintCx<'_>, r: Rect, radius: f64, c: [u8; 3]| {
        cx.push(PaintOp::Fill {
            shape: Shape::RoundedRect { rect: r, radius },
            paint: Paint::Solid(rgb(c)),
        });
    };
    fill(cx, rect, 0.0, colors[0]);
    // the window's buttons
    for i in 0..3 {
        let dot = Rect::new(
            rect.min_x() + 4.0 + 4.5 * f64::from(i),
            rect.min_y() + 4.0,
            3.0,
            3.0,
        );
        fill(cx, dot, 1.5, colors[2]);
    }
    let step = f64::from(step.min(4));
    // the lines: thick and few at the start, thin and many at the end
    let height = 5.5 - step;
    let pitch = height + 2.5 - step * 0.35;
    let count = 3 + step as usize * 2;
    let page = rect.inset(Insets {
        top: 12.0,
        left: 6.0,
        bottom: 5.0,
        right: 6.0,
    });
    for i in 0..count {
        let y = page.min_y() + pitch * i as f64;
        if y + height > page.max_y() {
            break;
        }
        let width = [1.0, 0.8, 0.92, 0.6][i % 4];
        fill(
            cx,
            Rect::new(page.min_x(), y, page.width() * width, height),
            height / 2.0,
            colors[2],
        );
    }
    // the accent pill at the bottom
    let pill_height = 6.0 - step * 0.6;
    fill(
        cx,
        Rect::new(
            page.min_x(),
            rect.max_y() - 4.0 - pill_height,
            14.0 - step,
            pill_height,
        ),
        pill_height / 2.0,
        colors[3],
    );
}

fn rgba(c: [u8; 4]) -> Color {
    Color::from_rgba8(c)
}

fn faded(c: [u8; 3], alpha: f32) -> Color {
    Color::from_rgba8([c[0], c[1], c[2], (alpha.clamp(0.0, 1.0) * 255.0).round() as u8])
}

/// The notch over a desktop filling `rect`: a wallpaper, a menu bar, and the notch open or idle in the mock's look.
fn notch_mock(cx: &mut PaintCx<'_>, rect: Rect, m: &NotchMock) {
    let fill = |cx: &mut PaintCx<'_>, r: Rect, radius: f64, c: Color| {
        cx.push(PaintOp::Fill {
            shape: Shape::RoundedRect { rect: r, radius },
            paint: Paint::Solid(c),
        });
    };
    // a wallpaper, so glass and light looks read against something
    cx.push(PaintOp::Fill {
        shape: Shape::Rect(rect),
        paint: Paint::Linear {
            start: Point::new(rect.min_x(), rect.min_y()),
            end: Point::new(rect.max_x(), rect.max_y()),
            stops: vec![
                GradientStop { offset: 0.0, color: rgb([46, 72, 128]) },
                GradientStop { offset: 0.55, color: rgb([122, 92, 160]) },
                GradientStop { offset: 1.0, color: rgb([232, 150, 120]) },
            ],
        },
    });
    let k = rect.width() / NOTCH_SIZE.width;
    let bar = Rect::new(rect.min_x(), rect.min_y(), rect.width(), 4.0 * k);
    fill(cx, bar, 0.0, Color::from_rgba8([255, 255, 255, 60]));
    let cx_mid = rect.min_x() + rect.width() / 2.0;
    let round = f64::from(m.roundness.min(100)) / 100.0;
    let scale = f64::from(m.scale.clamp(80, 120)) / 100.0;
    let bodies: Vec<([u8; 4], [u8; 3])> = if m.split {
        vec![([242, 242, 247, 255], [0, 0, 0]), ([0, 0, 0, 255], [255, 255, 255])]
    } else {
        vec![(m.body, m.ink)]
    };
    for (i, (body, ink)) in bodies.iter().enumerate() {
        if m.split {
            let half = rect.width() / 2.0;
            let side = Rect::new(rect.min_x() + half * i as f64, rect.min_y(), half, rect.height());
            cx.push(PaintOp::PushClip(Shape::Rect(side)));
        }
        if m.expanded {
            let w = (rect.width() * 0.78 * scale).min(rect.width() - 4.0 * k);
            let h = (rect.height() * 0.66 * scale).min(rect.height() - 6.0 * k);
            let shape = Rect::new(cx_mid - w / 2.0, rect.min_y() + 2.0 * k, w, h);
            let radius = if m.capsule { h / 2.0 } else { (4.0 + 6.0 * round) * k };
            fill(cx, shape, radius, rgba(*body));
            let inner = shape.inset(Insets::uniform(3.0 * k));
            let mut top = inner.min_y();
            if m.tabs {
                // the tab strip: three icons, the first on the accent
                let d = 4.0 * k;
                let strip_w = 3.0 * d + 4.0 * k;
                let x0 = shape.min_x() + (shape.width() - strip_w) / 2.0;
                for t in 0..3 {
                    let dot = Rect::new(x0 + (d + 2.0 * k) * f64::from(t), top, d, d);
                    let c = if t == 0 { rgb(m.accent) } else { faded(*ink, 0.35) };
                    fill(cx, dot, d / 2.0, c);
                }
                top += d + 2.5 * k;
            }
            // art, two lines of text, a scrubber in the accent
            let art = Rect::new(inner.min_x(), top, 9.0 * k, 9.0 * k);
            fill(cx, art, 2.0 * k * (0.5 + round), faded(*ink, 0.22));
            let tx = art.max_x() + 3.0 * k;
            let tw = inner.max_x() - tx;
            fill(cx, Rect::new(tx, top + 1.0 * k, tw * 0.8, 2.2 * k), 1.1 * k, faded(*ink, 0.9));
            fill(cx, Rect::new(tx, top + 5.0 * k, tw * 0.55, 1.8 * k), 0.9 * k, faded(*ink, 0.5));
            let sy = (art.max_y() + 3.0 * k).min(inner.max_y() - 2.0 * k);
            fill(cx, Rect::new(inner.min_x(), sy, inner.width(), 1.6 * k), 0.8 * k, faded(*ink, 0.18));
            fill(cx, Rect::new(inner.min_x(), sy, inner.width() * 0.42, 1.6 * k), 0.8 * k, rgb(m.accent));
        } else {
            let top = rect.min_y() + 1.5 * k;
            match m.idle {
                1 => {
                    let r = Rect::new(cx_mid - 11.0 * k, rect.min_y(), 22.0 * k, 6.0 * k);
                    fill(cx, r, 3.0 * k * (0.4 + round), rgba(*body));
                }
                2 => {
                    let d = 5.5 * k;
                    fill(cx, Rect::new(cx_mid - d / 2.0, top, d, d), d / 2.0, rgba(*body));
                }
                3 => {
                    // hidden until hover: only a hint of where it waits
                    fill(cx, Rect::new(cx_mid - 9.0 * k, top, 18.0 * k, 1.2 * k), 0.6 * k, faded(*ink, 0.35));
                }
                _ => {
                    let r = Rect::new(cx_mid - 12.0 * k, top, 24.0 * k, 6.5 * k);
                    fill(cx, r, 3.25 * k * (if m.capsule { 1.0 } else { 0.45 + 0.55 * round }), rgba(*body));
                }
            }
        }
        if m.split {
            cx.push(PaintOp::PopClip);
        }
    }
}

impl<M: Clone + 'static> Widget<M> for Swatch<M> {
    type State = Press;

    fn layout(&self) -> LayoutSpec {
        LayoutSpec::new(ContainerKind::Leaf)
    }

    fn state(&self) -> Press {
        Press::default()
    }

    fn update(&self, old: &Self, _: &mut Press) -> Change {
        if self.fill != old.fill {
            Change::Layout
        } else if self.selected != old.selected
            || self.enabled != old.enabled
            || self.label != old.label
        {
            Change::Paint
        } else {
            Change::None
        }
    }

    fn measure(&self, _: &Press, _: Constraints, _: &mut MeasureCx<'_>) -> Measured {
        let picture = self.picture();
        let room = self.room();
        let caption = if self.is_look() {
            CAPTION_GAP + CAPTION_HEIGHT
        } else {
            0.0
        };
        Measured {
            size: Size::new(
                picture.width() + 2.0 * room,
                picture.height() + 2.0 * room + caption,
            ),
            baseline: None,
        }
    }

    fn event(&self, press: &mut Press, event: &Event, cx: &mut EventCx<'_, M>) -> Propagation {
        match press.event(event, self.enabled, Keys::SpaceAndReturn, cx) {
            Outcome::Ignored => Propagation::Continue,
            Outcome::Changed => {
                cx.request_paint();
                Propagation::Stop
            }
            Outcome::Activated(_) => {
                cx.request_paint();
                if let Some(message) = &self.on_press {
                    cx.emit(message.clone());
                }
                Propagation::Stop
            }
        }
    }

    fn paint(&self, _: &Press, cx: &mut PaintCx<'_>) {
        let env = cx.env().clone();
        let theme = &env.theme;
        let picture = self.picture();
        let text = theme.colors.get(ColorRole::Text, StateVariant::NORMAL);
        let radius = match self.fill {
            SwatchFill::Look(_) | SwatchFill::Scale(_) | SwatchFill::Notch(_) => LOOK_RADIUS,
            _ => DOT / 2.0,
        };
        cx.push(PaintOp::PushClip(Shape::RoundedRect {
            rect: picture,
            radius,
        }));
        match self.fill {
            SwatchFill::Look(SwatchLook::Light) => mock(cx, picture, &MOCK_LIGHT),
            SwatchFill::Look(SwatchLook::Dark) => mock(cx, picture, &MOCK_DARK),
            SwatchFill::Look(SwatchLook::Auto) => {
                let half = picture.width() / 2.0;
                let left = Rect::new(picture.min_x(), picture.min_y(), half, picture.height());
                let right = Rect::new(
                    picture.min_x() + half,
                    picture.min_y(),
                    half,
                    picture.height(),
                );
                for (side, colors) in [(left, &MOCK_LIGHT), (right, &MOCK_DARK)] {
                    cx.push(PaintOp::PushClip(Shape::Rect(side)));
                    mock(cx, picture, colors);
                    cx.push(PaintOp::PopClip);
                }
            }
            SwatchFill::Scale(step) => {
                let dark = theme.preferences.appearance.is_dark();
                scale_mock(
                    cx,
                    picture,
                    step,
                    if dark { &MOCK_DARK } else { &MOCK_LIGHT },
                );
            }
            SwatchFill::Notch(m) => notch_mock(cx, picture, &m),
            SwatchFill::Color(c) => look::fill(cx, picture, radius, Some(rgb(c))),
            SwatchFill::Multicolor => {
                let last = (SPECTRUM.len() - 1) as f32;
                cx.push(PaintOp::Fill {
                    shape: Shape::Rect(picture),
                    paint: Paint::Linear {
                        start: Point::new(picture.min_x(), picture.min_y()),
                        end: Point::new(picture.max_x(), picture.max_y()),
                        stops: SPECTRUM
                            .iter()
                            .enumerate()
                            .map(|(i, c)| GradientStop {
                                offset: i as f32 / last,
                                color: rgb(*c),
                            })
                            .collect(),
                    },
                });
            }
        }
        cx.push(PaintOp::PopClip);
        // a hairline round the picture
        look::stroke(
            cx,
            picture.inset(Insets::uniform(0.25)),
            radius - 0.25,
            0.5,
            look::faded(text, MOCK_RIM_ALPHA),
        );
        let ring_width = if self.is_look() {
            RING_WIDTH
        } else {
            DOT_RING_WIDTH
        };
        if self.selected {
            let accent = theme
                .colors
                .get(ColorRole::SelectedControlFill, StateVariant::NORMAL);
            let outer = picture.outset(RING_GAP + ring_width / 2.0);
            look::stroke(
                cx,
                outer,
                radius + RING_GAP + ring_width / 2.0,
                ring_width,
                accent,
            );
        }
        if self.is_look() {
            let style = TextStyle {
                weight: FontWeight(if self.selected {
                    700
                } else {
                    theme.type_scale.body.weight
                }),
                ..TextStyle::new(CAPTION_SIZE)
            };
            let paragraph = env.text.paragraph(
                &AttributedText::plain(&self.label, style),
                &ParagraphStyle {
                    align: TextAlign::Center,
                    ..ParagraphStyle::default()
                },
            );
            if let Ok(paragraph) = paragraph {
                let width = picture.width() + 2.0 * self.room();
                let layout = look::one_line(&paragraph, width);
                let x = (width - layout.size().width) / 2.0;
                let y = picture.max_y() + self.room() + CAPTION_GAP;
                look::glyphs(cx, &layout, Point::new(x, y), text);
            }
        }
        paint_focus_ring(
            cx,
            picture.outset(RING_GAP + ring_width),
            radius + RING_GAP + ring_width,
        );
    }

    fn semantics(&self, _: &Press, cx: &mut SemanticsCx<'_>) {
        cx.role(Role::Button);
        cx.name(self.label.clone());
        cx.states(AccessibleStates {
            disabled: !self.enabled,
            selected: self.selected,
            ..AccessibleStates::default()
        });
        if self.enabled {
            cx.focusable();
            cx.action(Action::Click);
        }
    }
}
