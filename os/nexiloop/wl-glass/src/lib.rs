//! nexiloop-wl-glass (spec §2.2 X1/X2): gives a Rust Wayland client the same glass as Cutefish's own toolkit
//! windows. It binds `cutefish_surface_blur_v1` and `cutefish_window_hints_v1` and applies nexiloop's Liquid
//! Glass tokens (the ones the compositor fork's `shell/nexiloop/liquid_glass.cpp` uses: 1.4 px bright rim,
//! vibrancy 1.45, specular 0.32, sheen 0.10, body alpha = glass level, 0.5 by default) read from
//! `~/.config/nexiloop/shell.conf` (`Appearance/Material`, `Appearance/GlassLevel`), which settingsd writes.
//!
//! Two ways in:
//! * [`Glass::bind`] on a connection the app owns (`wayland-client`).
//! * [`foreign::attach`] for a surface another library owns (zgx/winit, Cupertino), through its raw
//!   `wl_display*` / `wl_surface*`, on the same connection (libwayland's foreign display support).

use std::path::PathBuf;
use wayland_client::globals::GlobalList;
use wayland_client::protocol::wl_surface::WlSurface;
use wayland_client::{Connection, Dispatch, Proxy, QueueHandle};

pub mod protocol {
    pub mod blur {
        #![allow(dead_code, non_camel_case_types, unused_unsafe, unused_variables, non_upper_case_globals, non_snake_case, unused_imports, missing_docs, clippy::all)]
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
        #![allow(dead_code, non_camel_case_types, unused_unsafe, unused_variables, non_upper_case_globals, non_snake_case, unused_imports, missing_docs, clippy::all)]
        use wayland_client;
        use wayland_client::protocol::*;
        pub mod __interfaces {
            use wayland_client::protocol::__interfaces::*;
            wayland_scanner::generate_interfaces!("protocols/cutefish-window-hints-v1.xml");
        }
        use self::__interfaces::*;
        wayland_scanner::generate_client_code!("protocols/cutefish-window-hints-v1.xml");
    }
}

use protocol::blur::cutefish_surface_blur_v1::CutefishSurfaceBlurV1;
use protocol::hints::cutefish_window_hints_v1::CutefishWindowHintsV1;

/// The material of a surface, as Settings → Appearance names them.
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Material {
    /// Opaque: no blur.
    Normal,
    /// Frosted blur, no lens.
    Acrylic,
    /// Liquid Glass: lens, rim, specular light.
    Glass,
}

/// What [`Glass::apply`] sends: a rounded rectangle in surface-local logical pixels plus the material values.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Spec {
    pub x: i32,
    pub y: i32,
    pub width: i32,
    pub height: i32,
    pub radius: i32,
    pub material: Material,
    /// 0..1, how much of the body is tint; the audited target is 0.5.
    pub level: f64,
    pub rim: f64,
    pub saturation: f64,
    pub specular: f64,
    pub sheen: f64,
    pub dark: bool,
}

impl Spec {
    /// A whole-window rectangle with nexiloop's defaults.
    pub fn window(width: i32, height: i32, radius: i32) -> Self {
        Spec { x: 0, y: 0, width, height, radius, material: Material::Glass, level: 0.5, rim: 1.4, saturation: 1.45, specular: 0.32, sheen: 0.10, dark: false }
    }

    /// Reads `Appearance/Material`, `Appearance/GlassLevel` and `Appearance/Theme` from `shell.conf`
    /// (`<surface>Material` overrides the material for one surface, e.g. `TerminalMaterial`).
    pub fn from_config(mut self, surface: &str) -> Self {
        let conf = read_conf(&config_path());
        let get = |section: &str, key: &str| conf.iter().find(|(s, k, _)| s == section && k == key).map(|(_, _, v)| v.clone());
        let material = get("Appearance", &format!("{surface}Material")).or_else(|| get("Appearance", "Material"));
        self.material = match material.as_deref().map(str::to_ascii_lowercase).as_deref() {
            Some("normal") => Material::Normal,
            Some("acrylic") => Material::Acrylic,
            _ => Material::Glass,
        };
        if let Some(level) = get("Appearance", "GlassLevel").and_then(|v| v.parse::<f64>().ok()) {
            self.level = level.clamp(0.0, 1.0);
        }
        self.dark = get("Appearance", "Theme").map(|t| t.eq_ignore_ascii_case("dark")).unwrap_or(false);
        self
    }

    /// The tint under the highlights (rgba, 0..1): light bodies by default, dark in the dark theme.
    pub fn tint(&self) -> [f64; 4] {
        let alpha = self.level.clamp(0.0, 1.0);
        if self.dark { [0.11, 0.11, 0.13, alpha] } else { [0.97, 0.97, 0.99, alpha] }
    }
}

pub fn config_path() -> PathBuf {
    let base = std::env::var_os("XDG_CONFIG_HOME").map(PathBuf::from).unwrap_or_else(|| {
        PathBuf::from(std::env::var_os("HOME").unwrap_or_default()).join(".config")
    });
    base.join("nexiloop/shell.conf")
}

/// `[Section]` / `key=value` lines as (section, key, value).
pub fn read_conf(path: &std::path::Path) -> Vec<(String, String, String)> {
    let mut out = Vec::new();
    let mut section = String::new();
    for line in std::fs::read_to_string(path).unwrap_or_default().lines() {
        let line = line.trim();
        if line.starts_with('#') || line.starts_with(';') || line.is_empty() {
            continue;
        }
        if let Some(name) = line.strip_prefix('[').and_then(|l| l.strip_suffix(']')) {
            section = name.trim().to_string();
        } else if let Some((k, v)) = line.split_once('=') {
            out.push((section.clone(), k.trim().to_string(), v.trim().to_string()));
        }
    }
    out
}

/// The bound Cutefish globals; either may be missing on another compositor, and then nothing is sent.
pub struct Glass {
    blur: Option<CutefishSurfaceBlurV1>,
    hints: Option<CutefishWindowHintsV1>,
}

impl Glass {
    pub fn bind<D>(globals: &GlobalList, qh: &QueueHandle<D>) -> Self
    where
        D: Dispatch<CutefishSurfaceBlurV1, ()> + Dispatch<CutefishWindowHintsV1, ()> + 'static,
    {
        Glass { blur: globals.bind(qh, 1..=1, ()).ok(), hints: globals.bind(qh, 1..=1, ()).ok() }
    }

    pub fn available(&self) -> bool {
        self.blur.is_some()
    }

    /// Sends the material for `surface`; takes effect on the surface's next commit.
    pub fn apply(&self, surface: &WlSurface, spec: &Spec) {
        let Some(blur) = &self.blur else { return };
        send(blur, surface, spec);
        if let Some(hints) = &self.hints {
            hints.set_shadow(surface, 1);
        }
    }
}

fn send(blur: &CutefishSurfaceBlurV1, surface: &WlSurface, spec: &Spec) {
    if spec.material == Material::Normal || spec.width <= 0 || spec.height <= 0 {
        blur.unset(surface);
        return;
    }
    blur.set(surface, spec.x, spec.y, spec.width, spec.height, spec.radius.max(0));
    match spec.material {
        Material::Glass => {
            blur.set_glass(surface);
            let [r, g, b, a] = spec.tint();
            blur.set_glass_tint(surface, r, g, b, a);
            blur.set_glass_rim(surface, spec.rim / 1.4);
            blur.set_glass_saturation(surface, spec.saturation);
            // light from the top left, our specular and sheen; the compositor keeps its lens defaults
            blur.set_glass_lighting(surface, -45.0, spec.specular, 24.0, spec.sheen, 0.0, 0.0);
        }
        _ => blur.unset_glass(surface),
    }
}

/// Requests have no events; these let any state bind the globals.
#[macro_export]
macro_rules! delegate_noop_glass {
    ($ty:ty) => {
        wayland_client::delegate_noop!($ty: ignore $crate::protocol::blur::cutefish_surface_blur_v1::CutefishSurfaceBlurV1);
        wayland_client::delegate_noop!($ty: ignore $crate::protocol::hints::cutefish_window_hints_v1::CutefishWindowHintsV1);
    };
}

#[cfg(feature = "foreign")]
pub mod foreign {
    //! Glass for a surface owned by another library, on that library's own `wl_display`.
    use super::*;
    use wayland_backend::client::{Backend, ObjectId};
    use wayland_client::globals::registry_queue_init;

    struct State;
    impl Dispatch<wayland_client::protocol::wl_registry::WlRegistry, wayland_client::globals::GlobalListContents> for State {
        fn event(_: &mut Self, _: &wayland_client::protocol::wl_registry::WlRegistry, _: wayland_client::protocol::wl_registry::Event, _: &wayland_client::globals::GlobalListContents, _: &Connection, _: &QueueHandle<Self>) {}
    }
    crate::delegate_noop_glass!(State);

    /// Keeps the bound globals alive for later [`Attached::apply`] calls.
    pub struct Attached {
        connection: Connection,
        glass: Glass,
        surface: WlSurface,
    }

    impl Attached {
        pub fn apply(&self, spec: &Spec) {
            self.glass.apply(&self.surface, spec);
            let _ = self.connection.flush();
        }
        pub fn available(&self) -> bool {
            self.glass.available()
        }
    }

    /// # Safety
    /// `display` must be a live `wl_display*` and `surface` a live `wl_surface*` of that display, both owned by
    /// the caller's library for as long as the returned value is used.
    pub unsafe fn attach(display: *mut std::ffi::c_void, surface: *mut std::ffi::c_void) -> Option<Attached> {
        let backend = unsafe { Backend::from_foreign_display(display.cast()) };
        let connection = Connection::from_backend(backend);
        let (globals, mut queue) = registry_queue_init::<State>(&connection).ok()?;
        let glass = Glass::bind(&globals, &queue.handle());
        queue.roundtrip(&mut State).ok()?;
        let id = unsafe { ObjectId::from_ptr(WlSurface::interface(), surface.cast()) }.ok()?;
        let surface = WlSurface::from_id(&connection, id).ok()?;
        Some(Attached { connection, glass, surface })
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn config_overrides_material_and_level() {
        let dir = std::env::temp_dir().join(format!("wlglass-{}", std::process::id()));
        std::fs::create_dir_all(dir.join("nexiloop")).unwrap();
        std::fs::write(dir.join("nexiloop/shell.conf"), "[Appearance]\nMaterial=glass\nTerminalMaterial=acrylic\nGlassLevel=0.55\nTheme=dark\n").unwrap();
        unsafe { std::env::set_var("XDG_CONFIG_HOME", &dir) };
        let s = Spec::window(100, 100, 12).from_config("Terminal");
        assert_eq!(s.material, Material::Acrylic);
        assert!((s.level - 0.55).abs() < 1e-9);
        assert!(s.dark);
        let g = Spec::window(100, 100, 12).from_config("Settings");
        assert_eq!(g.material, Material::Glass);
        // the audited glass target: body alpha within ±0.05 of 0.5
        assert!((Spec::window(1, 1, 0).tint()[3] - 0.5).abs() <= 0.05);
    }
}
