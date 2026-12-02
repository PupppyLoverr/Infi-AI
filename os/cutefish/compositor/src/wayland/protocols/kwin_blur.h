// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_WAYLAND_KWIN_BLUR_H_
#define CUTEFISH_WAYLAND_KWIN_BLUR_H_

#include <wayland-server-core.h>

namespace cutefish::wayland {

// nexiloop: org_kde_kwin_blur_manager, mapped onto the surface's Cutefish background blur and
// Liquid Glass (the same state cutefish_surface_blur_v1 sets). Clients that only know KDE's blur,
// such as zgx (nexiloop Terminal), GTK/Qt apps with KWin blur, get Cutefish glass this way.
wl_global *createKwinBlurGlobal(wl_display *display);

} // namespace cutefish::wayland

#endif
