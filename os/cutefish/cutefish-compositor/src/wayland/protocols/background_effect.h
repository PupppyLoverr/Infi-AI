// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#ifndef CUTEFISH_WAYLAND_BACKGROUND_EFFECT_H_
#define CUTEFISH_WAYLAND_BACKGROUND_EFFECT_H_

#include <wayland-server-core.h>

namespace cutefish::wayland {

// nexiloop: the standard ext-background-effect-v1, so clients that ask for
// blur the portable way (winit and zgx apps such as nexiloop Terminal and
// Cupertino Settings, and toolkits that adopt it) get Cutefish's backdrop
// blur, the same path cutefish_surface_blur_v1's `set` takes.
wl_global *createBackgroundEffectGlobal(wl_display *display);

} // namespace cutefish::wayland

#endif
