//! Asks a Cutefish compositor for backdrop blur and glass on a surface.
//!
//! `wl_fixed` values are 24.8. Geometry in the blur `set` request is whole
//! logical pixels. The probe speaks to the real `WAYLAND_DISPLAY`.

use wayland_client::protocol::wl_registry;
use wayland_client::{Connection, Dispatch, QueueHandle};

#[derive(Clone, Debug, PartialEq)]
pub struct Globals {
    pub names: Vec<String>,
}

impl Globals {
    pub fn has(&self, interface: &str) -> bool {
        self.names.iter().any(|name| name == interface)
    }

    pub fn blur(&self) -> bool {
        self.has("cutefish_surface_blur_v1")
    }

    pub fn hints(&self) -> bool {
        self.has("cutefish_window_hints_v1")
    }
}

struct Collect(Vec<String>);

impl Dispatch<wl_registry::WlRegistry, ()> for Collect {
    fn event(
        state: &mut Self,
        _: &wl_registry::WlRegistry,
        event: wl_registry::Event,
        _: &(),
        _: &Connection,
        _: &QueueHandle<Self>,
    ) {
        if let wl_registry::Event::Global { interface, .. } = event {
            state.0.push(interface);
        }
    }
}

pub fn probe() -> Result<Globals, String> {
    let conn = Connection::connect_to_env().map_err(|error| error.to_string())?;
    let mut queue = conn.new_event_queue();
    let handle = queue.handle();
    let _registry = conn.display().get_registry(&handle, ());
    let mut collect = Collect(Vec::new());
    queue.roundtrip(&mut collect).map_err(|error| error.to_string())?;
    Ok(Globals { names: collect.0 })
}

/// 24.8 fixed point, the encoding `set_glass_material` uses.
pub fn to_fixed(value: f64) -> i32 {
    (value * 256.0).round() as i32
}

pub fn from_fixed(value: i32) -> f64 {
    value as f64 / 256.0
}

/// Liquid Glass defaults from the nexiloop theme: 1.4 px rim, vibrancy 0.5.
pub struct GlassMaterial {
    pub blur_sigma: f64,
    pub bevel: f64,
    pub depth: f64,
    pub ior: f64,
    pub profile: f64,
    pub displacement: f64,
    pub chroma: f64,
    pub rim: f64,
    pub vibrancy: f64,
}

impl Default for GlassMaterial {
    fn default() -> Self {
        Self {
            blur_sigma: 1.2,
            bevel: 14.0,
            depth: 16.0,
            ior: 1.7,
            profile: 2.5,
            displacement: 36.0,
            chroma: 0.05,
            rim: 1.4,
            vibrancy: 0.5,
        }
    }
}

impl GlassMaterial {
    pub fn fixed(&self) -> [i32; 9] {
        [
            to_fixed(self.blur_sigma),
            to_fixed(self.bevel),
            to_fixed(self.depth),
            to_fixed(self.ior),
            to_fixed(self.profile),
            to_fixed(self.displacement),
            to_fixed(self.chroma),
            to_fixed(self.rim),
            to_fixed(self.vibrancy),
        ]
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn fixed_point_round_trip() {
        assert_eq!(to_fixed(1.4), 358);
        assert!((from_fixed(to_fixed(0.5)) - 0.5).abs() < 0.01);
        let material = GlassMaterial::default();
        assert_eq!(material.fixed()[7], to_fixed(1.4));
        assert_eq!(material.fixed()[8], to_fixed(0.5));
    }
}
