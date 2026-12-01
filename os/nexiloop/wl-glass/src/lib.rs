//! Cutefish glass for nexiloopOS's Rust apps (nexiloop Terminal on zgx,
//! Cupertino Settings).
//!
//! The compositor draws the glass: a refracting, lit lens over what lies
//! behind the window, through the `cutefish_surface_blur_v1` protocol. This
//! crate turns the user's look (`~/.config/nexiloop/look.conf`, the file the
//! shell follows) into those requests, so an app's window wears the same
//! material as the dock and Control Center.
//!
//! Toolkits such as winit own the Wayland connection; [`attach_foreign`]
//! borrows it from raw pointers (raw-window-handle gives both).

pub mod look;
pub mod protocol;

use look::{Look, Material};
use protocol::cutefish_surface_blur_v1::cutefish_surface_blur_v1::CutefishSurfaceBlurV1;
use wayland_client::globals::{registry_queue_init, GlobalListContents};
use wayland_client::protocol::{wl_registry, wl_surface::WlSurface};
use wayland_client::{Connection, Dispatch, Proxy, QueueHandle};

/// What the compositor is asked for, in wire units (logical pixels).
#[derive(Clone, Debug, PartialEq)]
pub struct GlassSpec {
    pub glass: bool,
    pub radius: i32,
    pub blur_sigma: f64,
    pub displacement: f64,
    pub chroma: f64,
    pub saturation: f64,
    pub rim: f64,
    pub specular: f64,
    pub sheen: f64,
    /// Straight (not premultiplied) colour and alpha.
    pub tint: [f64; 4],
}

impl GlassSpec {
    /// The window material for `look`, matching the shell's applyLook.
    pub fn for_look(look: &Look, dark: bool, radius: i32) -> GlassSpec {
        match look.material {
            Material::Glass => GlassSpec {
                glass: true,
                radius,
                blur_sigma: 1.2,
                displacement: 24.0,
                chroma: 0.03,
                saturation: 1.0 + look.vibrancy * if dark { 0.55 } else { 0.7 },
                rim: look.rim,
                specular: look.specular,
                sheen: 0.12 + look.specular * 0.16,
                // A window holds text: denser than a dock, still light-bodied.
                tint: if dark { [0.11, 0.12, 0.15, 0.62] } else { [0.98, 0.98, 1.0, 0.55] },
            },
            Material::Acrylic => GlassSpec {
                glass: true,
                radius,
                blur_sigma: 8.0,
                displacement: 0.0,
                chroma: 0.0,
                saturation: 1.0 + look.vibrancy * 0.5,
                rim: look.rim * 0.7,
                specular: 0.0,
                sheen: 0.0,
                tint: if dark { [0.16, 0.16, 0.17, 0.72] } else { [0.97, 0.97, 0.97, 0.66] },
            },
            Material::Normal => GlassSpec {
                glass: false,
                radius,
                blur_sigma: 0.0,
                displacement: 0.0,
                chroma: 0.0,
                saturation: 1.0,
                rim: 0.0,
                specular: 0.0,
                sheen: 0.0,
                tint: if dark { [0.13, 0.13, 0.14, 1.0] } else { [0.96, 0.96, 0.96, 1.0] },
            },
        }
    }

    /// Whether the app should paint its own background opaque (no glass).
    pub fn opaque(&self) -> bool {
        !self.glass
    }
}

struct State;

impl Dispatch<wl_registry::WlRegistry, GlobalListContents> for State {
    fn event(_: &mut Self, _: &wl_registry::WlRegistry, _: wl_registry::Event, _: &GlobalListContents,
             _: &Connection, _: &QueueHandle<Self>) {}
}

impl Dispatch<CutefishSurfaceBlurV1, ()> for State {
    fn event(_: &mut Self, _: &CutefishSurfaceBlurV1, _: <CutefishSurfaceBlurV1 as Proxy>::Event, _: &(),
             _: &Connection, _: &QueueHandle<Self>) {}
}

/// The compositor's glass, bound once per connection.
pub struct Glass {
    conn: Connection,
    blur: CutefishSurfaceBlurV1,
}

#[derive(Debug)]
pub enum Error {
    /// Not running on Cutefish's compositor (or an older one).
    Unsupported,
    Wayland(String),
}

impl std::fmt::Display for Error {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        match self {
            Error::Unsupported => write!(f, "the compositor has no cutefish_surface_blur_v1"),
            Error::Wayland(e) => write!(f, "wayland: {e}"),
        }
    }
}

impl std::error::Error for Error {}

impl Glass {
    pub fn bind(conn: &Connection) -> Result<Glass, Error> {
        let (globals, mut queue) = registry_queue_init::<State>(conn).map_err(|e| Error::Wayland(e.to_string()))?;
        let qh = queue.handle();
        let blur: CutefishSurfaceBlurV1 = globals.bind(&qh, 1..=1, ()).map_err(|_| Error::Unsupported)?;
        queue.roundtrip(&mut State).map_err(|e| Error::Wayland(e.to_string()))?;
        Ok(Glass { conn: conn.clone(), blur })
    }

    /// Asks for `spec` over the whole `width`×`height` window; the app then
    /// commits the surface as usual (the requests are pending surface state).
    pub fn apply(&self, surface: &WlSurface, width: i32, height: i32, spec: &GlassSpec) {
        let b = &self.blur;
        if !spec.glass {
            b.unset_glass(surface);
            b.unset(surface);
        } else {
            b.set(surface, 0, 0, width, height, spec.radius);
            b.set_glass(surface);
            b.set_glass_material(surface, spec.blur_sigma, spec.radius as f64, 16.0, 1.7, 2.5, spec.displacement,
                                 spec.chroma);
            b.set_glass_lighting(surface, 50.0, spec.specular, 42.0, spec.sheen, 0.0, 4.0);
            b.set_glass_tint(surface, spec.tint[0], spec.tint[1], spec.tint[2], spec.tint[3]);
            b.set_glass_saturation(surface, spec.saturation);
            b.set_glass_rim(surface, spec.rim);
        }
        let _ = self.conn.flush();
    }
}

/// For toolkits that own the connection (winit/zgx): `display` and `surface`
/// are the raw `wl_display*` and `wl_surface*` from raw-window-handle.
///
/// # Safety
/// Both pointers must be live objects of the same connection for the life of
/// the returned value.
pub unsafe fn attach_foreign(
    display: *mut std::ffi::c_void,
    surface: *mut std::ffi::c_void,
) -> Result<(Glass, WlSurface), Error> {
    use wayland_backend::client::{Backend, ObjectId};
    let backend = Backend::from_foreign_display(display.cast());
    let conn = Connection::from_backend(backend);
    let id = ObjectId::from_ptr(WlSurface::interface(), surface.cast()).map_err(|e| Error::Wayland(e.to_string()))?;
    let surface = WlSurface::from_id(&conn, id).map_err(|e| Error::Wayland(e.to_string()))?;
    Ok((Glass::bind(&conn)?, surface))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn parses_the_shell_look_file() {
        let look = Look::parse("[Look]\nMaterial=acrylic\nRim=3\nVibrancy=0.2\n[Surfaces]\nDock=glass\n");
        assert_eq!(look.material, Material::Acrylic);
        assert_eq!(look.rim, 1.0);
        assert_eq!(look.vibrancy, 0.2);
        let app = Look::parse("[Look]\nMaterial=glass\n[Surfaces]\nApp=normal\n");
        assert_eq!(app.material, Material::Normal);
    }

    #[test]
    fn materials_differ() {
        let mut look = Look::default();
        let glass = GlassSpec::for_look(&look, true, 14);
        assert!(glass.glass && glass.displacement > 0.0 && glass.rim > 0.9);
        look.material = Material::Acrylic;
        let acrylic = GlassSpec::for_look(&look, true, 14);
        assert_eq!(acrylic.displacement, 0.0);
        assert!(acrylic.tint[3] > glass.tint[3]);
        look.material = Material::Normal;
        assert!(GlassSpec::for_look(&look, false, 14).opaque());
    }

    #[test]
    fn missing_file_is_the_default() {
        let dir = tempfile::tempdir().unwrap();
        std::env::set_var("XDG_CONFIG_HOME", dir.path());
        assert_eq!(Look::load(), Look::default());
    }
}
