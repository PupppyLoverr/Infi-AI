// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_WAYLAND_BACKGROUND_EFFECT_H
#define CUTEFISH_WAYLAND_BACKGROUND_EFFECT_H

#include <wayland-server-core.h>

namespace cutefish::wayland {

wl_global *createBackgroundEffectGlobal(wl_display *display);

} // namespace cutefish::wayland

#endif // CUTEFISH_WAYLAND_BACKGROUND_EFFECT_H
