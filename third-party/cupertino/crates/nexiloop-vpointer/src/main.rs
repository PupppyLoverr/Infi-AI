//! nexiloop-vpointer: move and click a virtual pointer in the Wayland session
//! named by `WAYLAND_DISPLAY` (the Agent Desktop), never the user's own.
//!
//! usage: nexiloop-vpointer move X Y [WIDTH HEIGHT]
//!        nexiloop-vpointer click X Y [left|right|middle] [WIDTH HEIGHT]
//!        nexiloop-vpointer scroll DY

use wayland_client::protocol::{wl_registry, wl_seat};
use wayland_client::{Connection, Dispatch, QueueHandle};
use wayland_protocols_wlr::virtual_pointer::v1::client::{
    zwlr_virtual_pointer_manager_v1::ZwlrVirtualPointerManagerV1, zwlr_virtual_pointer_v1::ZwlrVirtualPointerV1,
};

#[derive(Default)]
struct State {
    manager: Option<ZwlrVirtualPointerManagerV1>,
    seat: Option<wl_seat::WlSeat>,
}

impl Dispatch<wl_registry::WlRegistry, ()> for State {
    fn event(
        state: &mut Self,
        registry: &wl_registry::WlRegistry,
        event: wl_registry::Event,
        _: &(),
        _: &Connection,
        qh: &QueueHandle<Self>,
    ) {
        if let wl_registry::Event::Global { name, interface, version } = event {
            match interface.as_str() {
                "zwlr_virtual_pointer_manager_v1" => {
                    state.manager = Some(registry.bind(name, version.min(2), qh, ()));
                }
                "wl_seat" if state.seat.is_none() => {
                    state.seat = Some(registry.bind(name, version.min(7), qh, ()));
                }
                _ => {}
            }
        }
    }
}

macro_rules! ignore {
    ($t:ty) => {
        impl Dispatch<$t, ()> for State {
            fn event(_: &mut Self, _: &$t, _: <$t as wayland_client::Proxy>::Event, _: &(), _: &Connection, _: &QueueHandle<Self>) {}
        }
    };
}
ignore!(ZwlrVirtualPointerManagerV1);
ignore!(ZwlrVirtualPointerV1);
ignore!(wl_seat::WlSeat);

const BTN_LEFT: u32 = 0x110;
const BTN_RIGHT: u32 = 0x111;
const BTN_MIDDLE: u32 = 0x112;

fn num(args: &[String], i: usize, default: u32) -> u32 {
    args.get(i).and_then(|s| s.parse().ok()).unwrap_or(default)
}

fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let usage = "usage: nexiloop-vpointer move X Y [W H] | click X Y [left|right|middle] [W H] | scroll DY";
    let Some(cmd) = args.first().cloned() else {
        eprintln!("{usage}");
        std::process::exit(2);
    };
    let conn = Connection::connect_to_env().unwrap_or_else(|e| {
        eprintln!("nexiloop-vpointer: no Wayland session: {e}");
        std::process::exit(1)
    });
    let mut queue = conn.new_event_queue();
    let qh = queue.handle();
    conn.display().get_registry(&qh, ());
    let mut state = State::default();
    let _ = queue.roundtrip(&mut state);
    let Some(manager) = state.manager.clone() else {
        eprintln!("nexiloop-vpointer: the compositor has no wlr-virtual-pointer");
        std::process::exit(1)
    };
    let ptr = manager.create_virtual_pointer(state.seat.as_ref(), &qh, ());
    let t = 0u32;
    match cmd.as_str() {
        "move" | "click" => {
            let (x, y) = (num(&args, 1, 0), num(&args, 2, 0));
            let button = args.get(3).map(String::as_str).unwrap_or("left");
            let off = if cmd == "click" && matches!(button, "left" | "right" | "middle") { 4 } else { 3 };
            let (w, h) = (num(&args, off, 1280), num(&args, off + 1, 800));
            ptr.motion_absolute(t, x.min(w), y.min(h), w, h);
            ptr.frame();
            if cmd == "click" {
                let code = match button {
                    "right" => BTN_RIGHT,
                    "middle" => BTN_MIDDLE,
                    _ => BTN_LEFT,
                };
                ptr.button(t, code, wayland_client::protocol::wl_pointer::ButtonState::Pressed);
                ptr.frame();
                ptr.button(t + 1, code, wayland_client::protocol::wl_pointer::ButtonState::Released);
                ptr.frame();
            }
        }
        "scroll" => {
            let dy: f64 = args.get(1).and_then(|s| s.parse().ok()).unwrap_or(0.0);
            ptr.axis(t, wayland_client::protocol::wl_pointer::Axis::VerticalScroll, dy);
            ptr.frame();
        }
        _ => {
            eprintln!("{usage}");
            std::process::exit(2);
        }
    }
    ptr.destroy();
    let _ = queue.roundtrip(&mut state);
}
