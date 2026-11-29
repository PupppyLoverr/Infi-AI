//! The shell of a window in the full-height-sidebar style: the sidebar panel from the window's top edge to its bottom
//! edge, whose 52 pt top holds the compositor's window control buttons and moves the window, then a header slot and
//! the sidebar's content; beside it the content pane, which runs to the window's top edge under its floating toolbar.

use crate::glass::{nested_radius, paint_glass, GlassRole};
use crate::split::{split_element, DividerLook, DIVIDER};
use crate::toolbar::TOOLBAR_ROW;
use crate::window_drag::DragState;
use crate::{Handler, SplitLayout, SplitView};
use cupertino_geometry::{Insets, Point, Rect, Size};
use cupertino_theme::ui::{Color, ColorRole, StateVariant, Surface};
use cupertino_ui_core::layout::{
    Align, Axis, Constraints, ContainerKind, Flex, Justify, LayoutSpec, Measured, SizeSpec,
};
use cupertino_ui_core::platform::{CursorShape, MouseButton, PointerEvent};
use cupertino_ui_core::{
    Change, Element, Event, EventCx, Glass, GlassVariant, MeasureCx, PaintCx, Phase, Propagation,
    SemanticsCx, Widget, WindowBackground,
};
use cupertino_ui_render::{FillRule, Paint, PaintOp, PathVerb, Shape};

/// The window's corner radius, which the sidebar panel's corners follow: the theme's, the one the compositor shapes
/// the window with.
pub const WINDOW_CORNER_RADIUS: f64 = cupertino_theme::WINDOW_CORNER_RADIUS_REGULAR;
/// The background of a small window that is a single panel, such as an About window or a prompt for permission: the
/// sidebar's glass under the whole window, its corners the window's, so it reads as the same glass as a sidebar
/// window's panel: the abutted sidebar variant, which takes its inactive recipe while the window is not active. Where
/// the desktop's effects offer no glass it is the theme's opaque window colour in that shape.
pub const PANEL_WINDOW_BACKGROUND: WindowBackground = WindowBackground::Surface {
    surface: Surface::Sidebar,
    radius: WINDOW_CORNER_RADIUS,
    alpha: 1.0,
    glass: Some(Glass::sidebar().variant(GlassVariant::AbuttedSidebar)),
};
/// How far the sidebar panel lies inside the window's edges. The panel meets the top, leading and bottom edges, its
/// corners there the window's own; a panel inset from them would have [`nested_radius`] corners.
pub const SIDEBAR_PANEL_INSET: f64 = 0.0;
/// How far in from the panel's edges its warmer band reaches, and the band's colour at the edge, which fades out
/// towards the inside.
const EDGE_BAND: f64 = 20.0;
const EDGE_BAND_COLOR: [u8; 3] = [222, 214, 207];

/// The warm band along the leading and bottom edges of a panel `size` big. Both run the panel's full length, so the
/// corner between them takes the two bands over each other and is the warmest part, as the desktop shows through
/// there from two sides; a bottom band that started where the leading one ends left a paler square in the corner.
fn paint_edge_band(cx: &mut PaintCx<'_>, size: Size) {
    use cupertino_geometry::Point;
    use cupertino_theme::ui::Color;
    use cupertino_ui_render::GradientStop;
    let edge = Color::from_rgba8([
        EDGE_BAND_COLOR[0],
        EDGE_BAND_COLOR[1],
        EDGE_BAND_COLOR[2],
        255,
    ]);
    let stops = |inner: Color| {
        vec![
            GradientStop {
                offset: 0.0,
                color: edge,
            },
            GradientStop {
                offset: 1.0,
                color: inner,
            },
        ]
    };
    let clear = edge.with_alpha(0.0);
    let band = EDGE_BAND.min(size.width).min(size.height);
    cx.push(PaintOp::Fill {
        shape: Shape::Rect(Rect::new(0.0, 0.0, band, size.height)),
        paint: Paint::Linear {
            start: Point::new(0.0, 0.0),
            end: Point::new(band, 0.0),
            stops: stops(clear),
        },
    });
    cx.push(PaintOp::Fill {
        shape: Shape::Rect(Rect::new(0.0, size.height - band, size.width, band)),
        paint: Paint::Linear {
            start: Point::new(0.0, size.height),
            end: Point::new(0.0, size.height - band),
            stops: stops(clear),
        },
    });
}

/// The top of the sidebar panel that holds the window control buttons: the toolbar row's height.
pub const SIDEBAR_TOP: f64 = TOOLBAR_ROW;

/// A window laid out in the full-height-sidebar style, for a window opened with `DecorationMode::Sidebar`: the sidebar
/// panel beside the content pane, divided by a [`SplitView`]. The panel's glass is the [`GlassRole::SidebarPanel`]
/// role; the content pane paints the window background up to the window's top edge, so the window itself paints none
/// (`WindowBackground::None`). The top of the panel is the window's drag region, as a toolbar is: the compositor's
/// window control buttons lie there and take their presses first. Put a [`crate::NavigationStack`] in `content` for
/// the floating toolbar. Build its element with `Element::from`.
pub struct SidebarWindow<M> {
    /// The divider's accessible name.
    pub label: String,
    pub layout: SplitLayout,
    pub min_sidebar: f64,
    /// The widest a drag makes the sidebar; the content's minimum wins over it in a narrow window.
    pub max_sidebar: f64,
    pub min_content: f64,
    pub on_change: Option<Handler<SplitLayout, M>>,
    /// Below the window control buttons, above `sidebar`: a search field, say.
    pub sidebar_header: Option<Element<M>>,
    /// The sidebar's content; it takes the height the top and the header leave.
    pub sidebar: Element<M>,
    /// The pane beside the sidebar.
    pub content: Element<M>,
}

fn no_measure() -> Measured {
    Measured {
        size: Size::ZERO,
        baseline: None,
    }
}

fn column(insets: Insets) -> LayoutSpec {
    LayoutSpec {
        width: SizeSpec::Fill,
        height: SizeSpec::Fill,
        flex: Flex::grow(1.0),
        insets,
        ..LayoutSpec::new(ContainerKind::Stack {
            axis: Axis::Vertical,
            spacing: 0.0,
            align: Align::Stretch,
            justify: Justify::Start,
        })
    }
}

impl<M: 'static> From<SidebarWindow<M>> for Element<M> {
    fn from(window: SidebarWindow<M>) -> Self {
        let mut children = vec![Element::new(SidebarTop)];
        children.extend(window.sidebar_header);
        children.push(window.sidebar.fill());
        let panel = Element::new(Panel {
            inset: SIDEBAR_PANEL_INSET,
            children: vec![Element::new(PanelBody { children })],
        });
        let content = Element::new(ContentPane {
            children: vec![Element::new(UnderLine), window.content.fill()],
        });
        // where the sidebar's glass meets the content a fine rim, not a separator line
        split_element(
            SplitView {
                label: window.label,
                axis: Axis::Horizontal,
                leading: panel,
                trailing: content,
                layout: window.layout,
                min_leading: window.min_sidebar,
                max_leading: window.max_sidebar,
                min_trailing: window.min_content,
                on_change: window.on_change,
            },
            DividerLook::SidebarRim,
        )
    }
}

/// The sidebar pane: the panel inside its inset.
struct Panel<M> {
    inset: f64,
    children: Vec<Element<M>>,
}

impl<M: 'static> Widget<M> for Panel<M> {
    type State = ();

    fn layout(&self) -> LayoutSpec {
        column(Insets::uniform(self.inset))
    }

    fn take_children(&mut self) -> Vec<Element<M>> {
        std::mem::take(&mut self.children)
    }

    fn state(&self) {}

    fn update(&self, old: &Self, _: &mut ()) -> Change {
        if self.inset != old.inset {
            Change::Layout
        } else {
            Change::None
        }
    }

    fn measure(&self, _: &(), _: Constraints, _: &mut MeasureCx<'_>) -> Measured {
        no_measure()
    }

    fn event(&self, _: &mut (), _: &Event, _: &mut EventCx<'_, M>) -> Propagation {
        Propagation::Continue
    }

    fn paint(&self, _: &(), _: &mut PaintCx<'_>) {}

    fn semantics(&self, _: &(), _: &mut SemanticsCx<'_>) {}
}

/// The panel's glass under the top, the header and the sidebar.
struct PanelBody<M> {
    children: Vec<Element<M>>,
}

impl<M: 'static> Widget<M> for PanelBody<M> {
    type State = ();

    fn layout(&self) -> LayoutSpec {
        column(Insets::ZERO)
    }

    fn take_children(&mut self) -> Vec<Element<M>> {
        std::mem::take(&mut self.children)
    }

    fn state(&self) {}

    fn update(&self, _: &Self, _: &mut ()) -> Change {
        Change::None
    }

    fn measure(&self, _: &(), _: Constraints, _: &mut MeasureCx<'_>) -> Measured {
        no_measure()
    }

    fn event(&self, _: &mut (), _: &Event, _: &mut EventCx<'_, M>) -> Propagation {
        Propagation::Continue
    }

    fn paint(&self, _: &(), cx: &mut PaintCx<'_>) {
        let size = cx.size();
        let radius = nested_radius(WINDOW_CORNER_RADIUS, SIDEBAR_PANEL_INSET);
        // a panel that meets the window's edges takes the window's corners, which the compositor cuts
        let radius = if SIDEBAR_PANEL_INSET > 0.0 {
            radius
        } else {
            0.0
        };
        let shown = paint_glass(
            cx,
            GlassRole::SidebarPanel,
            Rect::new(0.0, 0.0, size.width, size.height),
            radius,
        );
        // over a light window's panel, along its leading and bottom edges, a warmer band where more of the desktop
        // shows through
        let prefs = cx.env().theme.preferences;
        if shown
            && cx.window_active()
            && !prefs.appearance.is_dark()
            && !prefs.appearance.is_high_contrast()
            && !prefs.reduce_transparency
        {
            paint_edge_band(cx, size);
        }
    }

    fn semantics(&self, _: &(), _: &mut SemanticsCx<'_>) {}
}

/// Fallback CSD traffic light button (rendered only when the compositor does
/// not supply `cupertino_app_effects_v1`, e.g. on Hyprland).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum TrafficButton {
    Close,
    Minimize,
    Maximize,
}

#[derive(Debug, Default)]
struct SidebarTopState {
    drag: DragState,
    hovered_cluster: bool,
    pressed: Option<TrafficButton>,
}

const TL_Y: f64 = 20.0;
const TL_R: f64 = 6.0;
const TL_HIT_R: f64 = 7.5;
const TL_BUTTONS: [(TrafficButton, f64); 3] = [
    (TrafficButton::Close, 20.0),
    (TrafficButton::Minimize, 40.0),
    (TrafficButton::Maximize, 60.0),
];

fn hit_traffic_cluster(local: Point) -> bool {
    local.x >= 11.0 && local.x <= 69.0 && local.y >= 11.0 && local.y <= 29.0
}

fn hit_traffic_button(local: Point) -> Option<TrafficButton> {
    for (btn, cx_x) in TL_BUTTONS {
        let dx = local.x - cx_x;
        let dy = local.y - TL_Y;
        if dx * dx + dy * dy <= TL_HIT_R * TL_HIT_R {
            return Some(btn);
        }
    }
    None
}

fn paint_traffic_lights(state: &SidebarTopState, cx: &mut PaintCx<'_>) {
    let dark = cx.env().theme.preferences.appearance.is_dark();
    let active = cx.window_active() || state.hovered_cluster;
    let inactive_fill = if dark {
        Color::from_rgba8([255, 255, 255, 52])
    } else {
        Color::from_rgba8([0, 0, 0, 38])
    };
    let rim = Color::from_rgba8([0, 0, 0, if dark { 72 } else { 42 }]);

    for (btn, x) in TL_BUTTONS {
        let is_pressed = state.pressed == Some(btn);
        let fill = if !active {
            inactive_fill
        } else {
            match (btn, is_pressed) {
                (TrafficButton::Close, false) => Color::from_rgba8([0xFF, 0x5F, 0x57, 0xFF]),
                (TrafficButton::Close, true) => Color::from_rgba8([0xDF, 0x41, 0x3A, 0xFF]),
                (TrafficButton::Minimize, false) => Color::from_rgba8([0xFE, 0xBC, 0x2E, 0xFF]),
                (TrafficButton::Minimize, true) => Color::from_rgba8([0xD9, 0x9B, 0x1E, 0xFF]),
                (TrafficButton::Maximize, false) => Color::from_rgba8([0x28, 0xC8, 0x40, 0xFF]),
                (TrafficButton::Maximize, true) => Color::from_rgba8([0x1B, 0xA6, 0x30, 0xFF]),
            }
        };
        let circle = Shape::RoundedRect {
            rect: Rect::new(x - TL_R, TL_Y - TL_R, TL_R * 2.0, TL_R * 2.0),
            radius: TL_R,
        };
        cx.push(PaintOp::Fill {
            shape: circle.clone(),
            paint: Paint::Solid(fill),
        });
        cx.push(PaintOp::Stroke {
            shape: circle,
            width: 0.5,
            paint: Paint::Solid(rim),
        });

        if state.hovered_cluster {
            let (glyph_color, verbs) = match btn {
                TrafficButton::Close => (
                    Color::from_rgba8([0x4D, 0x00, 0x00, 0xE8]),
                    vec![
                        PathVerb::MoveTo(Point::new(x - 2.6, TL_Y - 2.6)),
                        PathVerb::LineTo(Point::new(x + 2.6, TL_Y + 2.6)),
                        PathVerb::MoveTo(Point::new(x + 2.6, TL_Y - 2.6)),
                        PathVerb::LineTo(Point::new(x - 2.6, TL_Y + 2.6)),
                    ],
                ),
                TrafficButton::Minimize => (
                    Color::from_rgba8([0x80, 0x4B, 0x00, 0xE8]),
                    vec![
                        PathVerb::MoveTo(Point::new(x - 3.0, TL_Y)),
                        PathVerb::LineTo(Point::new(x + 3.0, TL_Y)),
                    ],
                ),
                TrafficButton::Maximize => (
                    Color::from_rgba8([0x00, 0x57, 0x00, 0xE8]),
                    vec![
                        PathVerb::MoveTo(Point::new(x - 2.8, TL_Y)),
                        PathVerb::LineTo(Point::new(x + 2.8, TL_Y)),
                        PathVerb::MoveTo(Point::new(x, TL_Y - 2.8)),
                        PathVerb::LineTo(Point::new(x, TL_Y + 2.8)),
                    ],
                ),
            };
            cx.push(PaintOp::Stroke {
                shape: Shape::Path {
                    verbs,
                    fill_rule: FillRule::NonZero,
                },
                width: 1.25,
                paint: Paint::Solid(glyph_color),
            });
        }
    }
}

/// The top of the sidebar panel: room for the window control buttons, and the window's drag region.
struct SidebarTop;

impl<M: 'static> Widget<M> for SidebarTop {
    type State = SidebarTopState;

    fn layout(&self) -> LayoutSpec {
        LayoutSpec {
            width: SizeSpec::Fill,
            height: SizeSpec::Fixed(SIDEBAR_TOP),
            ..LayoutSpec::new(ContainerKind::Leaf)
        }
    }

    fn state(&self) -> SidebarTopState {
        SidebarTopState::default()
    }

    fn update(&self, _: &Self, _: &mut SidebarTopState) -> Change {
        Change::None
    }

    fn measure(&self, _: &SidebarTopState, _: Constraints, _: &mut MeasureCx<'_>) -> Measured {
        no_measure()
    }

    fn event(
        &self,
        state: &mut SidebarTopState,
        event: &Event,
        cx: &mut EventCx<'_, M>,
    ) -> Propagation {
        if !cx.app_effects() && cx.phase() != Phase::Capture {
            let origin = cx
                .bounds()
                .map(|r| Point::new(r.x, r.y))
                .unwrap_or(Point::new(0.0, 0.0));
            let to_local = |p: Point| Point::new(p.x - origin.x, p.y - origin.y);
            match *event {
                Event::Pointer(PointerEvent::Enter { position }, _)
                | Event::Pointer(PointerEvent::Motion { position }, _) => {
                    let local = to_local(position);
                    let hovered = hit_traffic_cluster(local);
                    if hovered != state.hovered_cluster {
                        state.hovered_cluster = hovered;
                        cx.request_paint();
                    }
                    if hovered {
                        cx.set_cursor(Some(CursorShape::Default));
                    }
                    if state.pressed.is_some() {
                        return Propagation::Stop;
                    }
                }
                Event::Pointer(PointerEvent::Leave, _) => {
                    if state.hovered_cluster || state.pressed.is_some() {
                        state.hovered_cluster = false;
                        state.pressed = None;
                        cx.release_pointer();
                        cx.request_paint();
                    }
                }
                Event::Pointer(
                    PointerEvent::Button {
                        button: MouseButton::Left,
                        pressed: true,
                        position,
                        ..
                    },
                    _,
                ) => {
                    let local = to_local(position);
                    if let Some(btn) = hit_traffic_button(local) {
                        state.hovered_cluster = true;
                        state.pressed = Some(btn);
                        cx.capture_pointer();
                        cx.request_paint();
                        return Propagation::Stop;
                    }
                }
                Event::Pointer(
                    PointerEvent::Button {
                        button: MouseButton::Left,
                        pressed: false,
                        position,
                        ..
                    },
                    _,
                ) if state.pressed.is_some() => {
                    let pressed_btn = state.pressed.take();
                    cx.release_pointer();
                    cx.request_paint();
                    let local = to_local(position);
                    if let (Some(btn), Some(released_btn)) = (pressed_btn, hit_traffic_button(local))
                    {
                        if btn == released_btn {
                            match btn {
                                TrafficButton::Close => cx.close_window(),
                                TrafficButton::Minimize => cx.minimize_window(),
                                TrafficButton::Maximize => cx.maximize_window(),
                            }
                        }
                    }
                    return Propagation::Stop;
                }
                Event::Cancel => {
                    if state.pressed.is_some() || state.hovered_cluster {
                        state.pressed = None;
                        state.hovered_cluster = false;
                        cx.request_paint();
                    }
                }
                _ => {}
            }
        }
        state.drag.event(event, cx)
    }

    fn paint(&self, state: &SidebarTopState, cx: &mut PaintCx<'_>) {
        if !cx.app_effects() {
            paint_traffic_lights(state, cx);
        }
    }

    fn semantics(&self, _: &SidebarTopState, _: &mut SemanticsCx<'_>) {}
}

/// The room under the divider's line at the content pane's leading edge, which the line covers.
struct UnderLine;

impl<M: 'static> Widget<M> for UnderLine {
    type State = ();

    fn layout(&self) -> LayoutSpec {
        LayoutSpec {
            width: SizeSpec::Fixed(DIVIDER),
            height: SizeSpec::Fill,
            ..LayoutSpec::new(ContainerKind::Leaf)
        }
    }

    fn state(&self) {}

    fn update(&self, _: &Self, _: &mut ()) -> Change {
        Change::None
    }

    fn measure(&self, _: &(), _: Constraints, _: &mut MeasureCx<'_>) -> Measured {
        Measured {
            size: Size::new(DIVIDER, 0.0),
            baseline: None,
        }
    }

    fn event(&self, _: &mut (), _: &Event, _: &mut EventCx<'_, M>) -> Propagation {
        Propagation::Continue
    }

    fn hit(&self, _: &(), _: cupertino_geometry::Point) -> bool {
        false
    }

    fn paint(&self, _: &(), _: &mut PaintCx<'_>) {}

    fn semantics(&self, _: &(), _: &mut SemanticsCx<'_>) {}
}

/// The content pane: the window background from the window's top edge to its bottom edge, drawn by the compositor
/// where the desktop can ([`Surface::WindowBackground`]) and painted where it cannot. It begins under the divider's
/// line, so its background meets the sidebar's glass, and its content beside the line.
struct ContentPane<M> {
    children: Vec<Element<M>>,
}

impl<M: 'static> Widget<M> for ContentPane<M> {
    type State = ();

    fn layout(&self) -> LayoutSpec {
        LayoutSpec {
            width: SizeSpec::Fill,
            height: SizeSpec::Fill,
            flex: Flex::grow(1.0),
            ..LayoutSpec::new(ContainerKind::Stack {
                axis: Axis::Horizontal,
                spacing: 0.0,
                align: Align::Stretch,
                justify: Justify::Start,
            })
        }
    }

    fn take_children(&mut self) -> Vec<Element<M>> {
        std::mem::take(&mut self.children)
    }

    fn state(&self) {}

    fn update(&self, _: &Self, _: &mut ()) -> Change {
        Change::None
    }

    fn measure(&self, _: &(), _: Constraints, _: &mut MeasureCx<'_>) -> Measured {
        no_measure()
    }

    fn event(&self, _: &mut (), _: &Event, _: &mut EventCx<'_, M>) -> Propagation {
        Propagation::Continue
    }

    fn paint(&self, _: &(), cx: &mut PaintCx<'_>) {
        // where the desktop can, the compositor draws the background, so the toolbar's glass over it reads the window
        // and not the desktop behind it
        if cx.material(Surface::WindowBackground, 0.0, 1.0) {
            return;
        }
        let state = StateVariant {
            window_active: cx.window_active(),
            ..StateVariant::NORMAL
        };
        let size = cx.size();
        let color = cx
            .env()
            .theme
            .colors
            .get(ColorRole::WindowBackground, state);
        if let Some(color) = color {
            cx.push(PaintOp::Fill {
                shape: Shape::Rect(Rect::new(0.0, 0.0, size.width, size.height)),
                paint: Paint::Solid(color),
            });
        }
    }

    fn semantics(&self, _: &(), _: &mut SemanticsCx<'_>) {}
}


#[cfg(test)]
mod traffic_light_tests {
    use super::*;

    #[test]
    fn traffic_light_hit_targets_match_mac_cluster() {
        assert_eq!(hit_traffic_button(Point::new(20.0, 20.0)), Some(TrafficButton::Close));
        assert_eq!(hit_traffic_button(Point::new(40.0, 20.0)), Some(TrafficButton::Minimize));
        assert_eq!(hit_traffic_button(Point::new(60.0, 20.0)), Some(TrafficButton::Maximize));
        assert_eq!(hit_traffic_button(Point::new(100.0, 20.0)), None);
        assert!(hit_traffic_cluster(Point::new(40.0, 20.0)));
        assert!(!hit_traffic_cluster(Point::new(100.0, 20.0)));
    }
}
