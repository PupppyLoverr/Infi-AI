//! Client bindings generated from Cutefish's protocol XML.
#![allow(non_upper_case_globals, non_camel_case_types, missing_docs, clippy::all)]

pub mod cutefish_surface_blur_v1 {
    use wayland_client;
    use wayland_client::protocol::*;

    pub mod __interfaces {
        use wayland_client::protocol::__interfaces::*;
        wayland_scanner::generate_interfaces!("protocols/cutefish-surface-blur-v1.xml");
    }
    use self::__interfaces::*;

    wayland_scanner::generate_client_code!("protocols/cutefish-surface-blur-v1.xml");
}
