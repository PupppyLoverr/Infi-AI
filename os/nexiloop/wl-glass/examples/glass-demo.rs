//! A bare xdg-shell window that asks for nexiloop glass through this crate: proves the protocol path on
//! Cutefish. The body is drawn translucent so the compositor's glass shows through it.
use nexiloop_wl_glass::{Glass, Spec};
use std::io::Write;
use std::os::fd::AsFd;
use wayland_client::globals::{registry_queue_init, GlobalListContents};
use wayland_client::protocol::{wl_buffer, wl_compositor, wl_registry, wl_shm, wl_shm_pool, wl_surface};
use wayland_client::{delegate_noop, Connection, Dispatch, QueueHandle};
use wayland_protocols::xdg::shell::client::{xdg_surface, xdg_toplevel, xdg_wm_base};

struct App {
    configured: bool,
    closed: bool,
}

impl Dispatch<wl_registry::WlRegistry, GlobalListContents> for App {
    fn event(_: &mut Self, _: &wl_registry::WlRegistry, _: wl_registry::Event, _: &GlobalListContents, _: &Connection, _: &QueueHandle<Self>) {}
}
impl Dispatch<xdg_wm_base::XdgWmBase, ()> for App {
    fn event(_: &mut Self, base: &xdg_wm_base::XdgWmBase, e: xdg_wm_base::Event, _: &(), _: &Connection, _: &QueueHandle<Self>) {
        if let xdg_wm_base::Event::Ping { serial } = e {
            base.pong(serial);
        }
    }
}
impl Dispatch<xdg_surface::XdgSurface, ()> for App {
    fn event(app: &mut Self, s: &xdg_surface::XdgSurface, e: xdg_surface::Event, _: &(), _: &Connection, _: &QueueHandle<Self>) {
        if let xdg_surface::Event::Configure { serial } = e {
            s.ack_configure(serial);
            app.configured = true;
        }
    }
}
impl Dispatch<xdg_toplevel::XdgToplevel, ()> for App {
    fn event(app: &mut Self, _: &xdg_toplevel::XdgToplevel, e: xdg_toplevel::Event, _: &(), _: &Connection, _: &QueueHandle<Self>) {
        if let xdg_toplevel::Event::Close = e {
            app.closed = true;
        }
    }
}
delegate_noop!(App: ignore wl_compositor::WlCompositor);
delegate_noop!(App: ignore wl_surface::WlSurface);
delegate_noop!(App: ignore wl_shm::WlShm);
delegate_noop!(App: ignore wl_shm_pool::WlShmPool);
delegate_noop!(App: ignore wl_buffer::WlBuffer);
nexiloop_wl_glass::delegate_noop_glass!(App);

const W: i32 = 560;
const H: i32 = 360;
const R: i32 = 22;

fn main() {
    let conn = Connection::connect_to_env().expect("no Wayland display");
    let (globals, mut queue) = registry_queue_init::<App>(&conn).unwrap();
    let qh = queue.handle();
    let compositor: wl_compositor::WlCompositor = globals.bind(&qh, 4..=6, ()).unwrap();
    let shm: wl_shm::WlShm = globals.bind(&qh, 1..=1, ()).unwrap();
    let base: xdg_wm_base::XdgWmBase = globals.bind(&qh, 1..=6, ()).unwrap();
    let glass = Glass::bind(&globals, &qh);
    eprintln!("cutefish_surface_blur_v1: {}", if glass.available() { "bound" } else { "missing" });

    let surface = compositor.create_surface(&qh, ());
    let xdg = base.get_xdg_surface(&surface, &qh, ());
    let top = xdg.get_toplevel(&qh, ());
    top.set_title("nexiloop glass demo (nexiloop-wl-glass)".into());
    top.set_app_id("nexiloop-glass-demo".into());
    surface.commit();
    let mut app = App { configured: false, closed: false };
    while !app.configured {
        queue.blocking_dispatch(&mut app).unwrap();
    }

    // Premultiplied ARGB: transparent outside the rounded body, a faint light body inside, a bright 1.4 px rim.
    let mut file = tempfile();
    let stride = W * 4;
    let mut pixels = vec![0u8; (stride * H) as usize];
    for y in 0..H {
        for x in 0..W {
            let (fx, fy) = (x as f64 + 0.5, y as f64 + 0.5);
            let cx = fx.clamp(R as f64, (W - R) as f64);
            let cy = fy.clamp(R as f64, (H - R) as f64);
            let d = ((fx - cx).powi(2) + (fy - cy).powi(2)).sqrt();
            let inside = (R as f64 - d + 0.5).clamp(0.0, 1.0);
            let rim: f64 = if d > R as f64 - 1.9 { 0.55 } else { 0.0 };
            let header = if y < 44 { 0.10 } else { 0.0 };
            let a = (0.16 + rim + header).min(1.0) * inside;
            let v = (255.0 * a) as u8;
            let i = ((y * stride) + x * 4) as usize;
            pixels[i..i + 4].copy_from_slice(&[v, v, v, v]);
        }
    }
    file.write_all(&pixels).unwrap();
    let pool = shm.create_pool(file.as_fd(), stride * H, &qh, ());
    let buffer = pool.create_buffer(0, W, H, stride, wl_shm::Format::Argb8888, &qh, ());

    let spec = Spec::window(W, H, R).from_config("Demo");
    glass.apply(&surface, &spec);
    surface.attach(Some(&buffer), 0, 0);
    surface.damage_buffer(0, 0, W, H);
    surface.commit();
    while !app.closed {
        queue.blocking_dispatch(&mut app).unwrap();
    }
}

fn tempfile() -> std::fs::File {
    let dir = std::env::var("XDG_RUNTIME_DIR").unwrap_or_else(|_| "/tmp".into());
    let path = format!("{dir}/nexiloop-glass-demo-{}", std::process::id());
    let f = std::fs::OpenOptions::new().read(true).write(true).create(true).truncate(true).open(&path).unwrap();
    std::fs::remove_file(&path).ok();
    f
}
