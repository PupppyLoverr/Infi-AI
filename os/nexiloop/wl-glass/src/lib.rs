//! Cutefish's private glass and window-hint protocols for Rust clients.
//!
//! The generated modules are intentionally public: compositor-facing clients
//! use the same event queue and registry as the rest of their Wayland code,
//! rather than this crate taking over their connection. `GlassState` is a
//! small registry implementation for clients that do not already have one.

use wayland_client::{protocol::wl_surface, Connection, Dispatch, EventQueue, Proxy, QueueHandle};

pub mod blur {
    #![allow(clippy::all, missing_docs)]
    use wayland_client;
    use wayland_client::protocol::*;

    pub mod __interfaces {
        use wayland_client::protocol::__interfaces::*;
        wayland_scanner::generate_interfaces!("protocols/cutefish-surface-blur-v1.xml");
    }
    use self::__interfaces::*;
    wayland_scanner::generate_client_code!("protocols/cutefish-surface-blur-v1.xml");
}

pub mod hints {
    #![allow(clippy::all, missing_docs)]
    use wayland_client;
    use wayland_client::protocol::*;

    pub mod __interfaces {
        use wayland_client::protocol::__interfaces::*;
        wayland_scanner::generate_interfaces!("protocols/cutefish-window-hints-v1.xml");
    }
    use self::__interfaces::*;
    wayland_scanner::generate_client_code!("protocols/cutefish-window-hints-v1.xml");
}

pub use blur::cutefish_surface_blur_v1::CutefishSurfaceBlurV1;
pub use hints::cutefish_window_hints_v1::CutefishWindowHintsV1;

/// Geometry of one rounded backdrop-filter rectangle, in surface-local
/// logical pixels. The compositor applies it atomically at surface commit.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct BlurRect {
    pub x: i32,
    pub y: i32,
    pub width: i32,
    pub height: i32,
    pub radius: i32,
}

/// Optical glass values accepted by `set_glass_material`. `fixed` conversion
/// is done by the caller through [`fixed`], matching the protocol's signed
/// 24.8 representation.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct GlassMaterial {
    pub blur_sigma: f64,
    pub bevel: f64,
    pub depth: f64,
    pub index_of_refraction: f64,
    pub profile: f64,
    pub displacement: f64,
    pub chroma: f64,
}

impl Default for GlassMaterial {
    fn default() -> Self {
        Self {
            blur_sigma: 8.0,
            bevel: 14.0,
            depth: 8.0,
            index_of_refraction: 1.5,
            profile: 2.2,
            displacement: 5.0,
            chroma: 0.12,
        }
    }
}

/// Wayland `wl_fixed`: signed 24.8.
pub fn fixed(value: f64) -> i32 {
    (value * 256.0).round() as i32
}

/// A small registry that captures both Cutefish globals. Clients with their
/// own registry can bind the same names and versions directly instead.
#[derive(Default)]
pub struct GlassState {
    pub blur: Option<CutefishSurfaceBlurV1>,
    pub hints: Option<CutefishWindowHintsV1>,
}

impl GlassState {
    pub fn connect() -> Result<(Connection, EventQueue<Self>, Self), wayland_client::ConnectError> {
        let connection = Connection::connect_to_env()?;
        let display = connection.display();
        let mut queue = connection.new_event_queue();
        let qh = queue.handle();
        display.get_registry(&qh, ());
        let mut state = Self::default();
        // The first roundtrip learns the globals; the second receives the
        // bound objects' initial events (these interfaces currently send none,
        // but compositors may add events in a compatible version).
        queue.roundtrip(&mut state).ok();
        queue.roundtrip(&mut state).ok();
        Ok((connection, queue, state))
    }
}

impl Dispatch<wayland_client::protocol::wl_registry::WlRegistry, ()> for GlassState {
    fn event(
        state: &mut Self,
        registry: &wayland_client::protocol::wl_registry::WlRegistry,
        event: wayland_client::protocol::wl_registry::Event,
        _: &(),
        _: &Connection,
        qh: &QueueHandle<Self>,
    ) {
        use wayland_client::protocol::wl_registry::Event;
        if let Event::Global { name, interface, version } = event {
            if interface == CutefishSurfaceBlurV1::interface().name {
                state.blur = Some(registry.bind::<CutefishSurfaceBlurV1, _, _>(name, version.min(1), qh, ()));
            } else if interface == CutefishWindowHintsV1::interface().name {
                state.hints = Some(registry.bind::<CutefishWindowHintsV1, _, _>(name, version.min(1), qh, ()));
            }
        }
    }
}

impl Dispatch<CutefishSurfaceBlurV1, ()> for GlassState {
    fn event(
        _: &mut Self,
        _: &CutefishSurfaceBlurV1,
        _: blur::cutefish_surface_blur_v1::Event,
        _: &(),
        _: &Connection,
        _: &QueueHandle<Self>,
    ) {
    }
}

impl Dispatch<CutefishWindowHintsV1, ()> for GlassState {
    fn event(
        _: &mut Self,
        _: &CutefishWindowHintsV1,
        _: hints::cutefish_window_hints_v1::Event,
        _: &(),
        _: &Connection,
        _: &QueueHandle<Self>,
    ) {
    }
}

/// Set or replace a rounded background blur rectangle. The client still owns
/// painting translucency; this controls the composited backdrop behind it.
pub fn set_blur(blur: &CutefishSurfaceBlurV1, surface: &wl_surface::WlSurface, rect: BlurRect) {
    blur.set(surface, rect.x, rect.y, rect.width, rect.height, rect.radius);
}

pub fn unset_blur(blur: &CutefishSurfaceBlurV1, surface: &wl_surface::WlSurface) {
    blur.unset(surface);
}

pub fn set_glass(
    blur: &CutefishSurfaceBlurV1,
    surface: &wl_surface::WlSurface,
    material: GlassMaterial,
    tint: [f64; 4],
) {
    blur.set_glass(surface);
    blur.set_glass_material(
        surface,
        material.blur_sigma,
        material.bevel,
        material.depth,
        material.index_of_refraction,
        material.profile,
        material.displacement,
        material.chroma,
    );
    blur.set_glass_tint(surface, tint[0], tint[1], tint[2], tint[3]);
}

/// Window presentation hints. These are metadata only: no focus or shell
/// privileges are granted by setting them.
pub fn set_skip_taskbar(hints: &CutefishWindowHintsV1, surface: &wl_surface::WlSurface, skip: bool) {
    hints.set_skip_taskbar(surface, u32::from(skip));
}

pub fn set_always_on_top(hints: &CutefishWindowHintsV1, surface: &wl_surface::WlSurface, on_top: bool) {
    hints.set_always_on_top(surface, u32::from(on_top));
}

pub fn set_restore_id(hints: &CutefishWindowHintsV1, surface: &wl_surface::WlSurface, id: &str) {
    hints.set_restore_id(surface, id.to_string());
}

pub fn set_restore_size(hints: &CutefishWindowHintsV1, surface: &wl_surface::WlSurface, width: i32, height: i32) {
    hints.set_restore_size(surface, width, height);
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn fixed_point_conversion() {
        assert_eq!(fixed(1.0), 256);
        assert_eq!(fixed(1.5), 384);
        assert_eq!(fixed(-0.5), -128);
    }

    #[test]
    fn material_defaults_are_valid_geometry() {
        let material = GlassMaterial::default();
        assert!(material.blur_sigma >= 0.0);
        assert!(material.bevel >= 0.0);
        assert!(material.depth >= 0.0);
        assert!(material.index_of_refraction >= 1.0);
        assert!(material.profile >= 0.0);
        assert!(material.chroma >= 0.0);
    }
}
