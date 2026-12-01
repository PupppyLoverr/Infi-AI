// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "wayland/protocols/background_effect.h"

#include <ext-background-effect-v1-server-protocol.h>
#include <unordered_map>

#include "base/region.h"
#include "compositor/surface.h"
#include "ui/path.h"
#include "wayland/server_util.h"

namespace cutefish::wayland {
namespace {

// The standard protocol carries an exact wl_region. Cutefish's private blur
// protocol carries rectangles and shapes; this adapter keeps the exact region
// as a shape while using its bounds as the damage/refresh rectangle.
std::unordered_map<wl_resource *, wl_resource *> &effectSurfaces()
{
    static std::unordered_map<wl_resource *, wl_resource *> surfaces;
    return surfaces;
}

struct EffectData {
    ~EffectData()
    {
        effectSurfaces().erase(surfaceResource);
        if (!surfaceAlive)
            return;
        wl_list_remove(&surfaceDestroyed.link);
        surface->setBackgroundBlur({}, 0);
        surface->setBackgroundBlurShape({});
    }

    wl_resource *surfaceResource = nullptr;
    compositor::Surface *surface = nullptr;
    wl_listener surfaceDestroyed {};
    bool surfaceAlive = true;
};

void surfaceDestroyedNotify(wl_listener *listener, void *)
{
    EffectData *data = wl_container_of(listener, data, surfaceDestroyed);
    data->surfaceAlive = false;
    data->surface = nullptr;
    effectSurfaces().erase(data->surfaceResource);
}

ui::Path regionPath(const base::Region &region)
{
    ui::Path path;
    path.setFillRule(ui::Path::FillRule::Winding);
    for (const base::Rect &rect : region) {
        const double x = rect.x();
        const double y = rect.y();
        const double right = x + rect.width();
        const double bottom = y + rect.height();
        path.moveTo(x, y);
        path.lineTo(right, y);
        path.lineTo(right, bottom);
        path.lineTo(x, bottom);
        path.close();
    }
    return path;
}

void effectDestroy(wl_client *, wl_resource *resource)
{
    wl_resource_destroy(resource);
}

void setBlurRegion(wl_client *, wl_resource *resource, wl_resource *regionResource)
{
    auto *data = getUserDataAs<EffectData>(resource);
    if (!data->surfaceAlive) {
        wl_resource_post_error(resource, EXT_BACKGROUND_EFFECT_SURFACE_V1_ERROR_SURFACE_DESTROYED,
                               "the associated surface has been destroyed");
        return;
    }
    compositor::Surface *surface = data->surface;
    if (!regionResource) {
        surface->setBackgroundBlur({}, 0);
        surface->setBackgroundBlurShape({});
        return;
    }

    const base::Region region = *getUserDataAs<base::Region>(regionResource);
    if (region.isEmpty()) {
        surface->setBackgroundBlur({}, 0);
        surface->setBackgroundBlurShape({});
        return;
    }
    surface->setBackgroundBlur(region.boundingRect(), 0);
    surface->setBackgroundBlurShape(regionPath(region));
}

const struct ext_background_effect_surface_v1_interface surfaceImplementation = {
    effectDestroy,
    setBlurRegion,
};

void managerDestroy(wl_client *, wl_resource *resource)
{
    wl_resource_destroy(resource);
}

void getBackgroundEffect(wl_client *client, wl_resource *resource, uint32_t id,
                         wl_resource *surfaceResource)
{
    if (effectSurfaces().contains(surfaceResource)) {
        wl_resource_post_error(resource, EXT_BACKGROUND_EFFECT_MANAGER_V1_ERROR_BACKGROUND_EFFECT_EXISTS,
                               "the surface already has a background effect object");
        return;
    }
    auto *effect = wl_resource_create(client, &ext_background_effect_surface_v1_interface, 1, id);
    if (!effect) {
        wl_client_post_no_memory(client);
        return;
    }

    auto data = std::make_unique<EffectData>();
    data->surfaceResource = surfaceResource;
    data->surface = getUserDataAs<compositor::Surface>(surfaceResource);
    data->surfaceDestroyed.notify = surfaceDestroyedNotify;
    wl_resource_add_destroy_listener(surfaceResource, &data->surfaceDestroyed);
    effectSurfaces()[surfaceResource] = effect;
    setImplementation(effect, &surfaceImplementation, std::move(data));
}

const struct ext_background_effect_manager_v1_interface managerImplementation = {
    managerDestroy,
    getBackgroundEffect,
};

void bind(wl_client *client, void *, uint32_t, uint32_t id)
{
    auto *resource = wl_resource_create(client, &ext_background_effect_manager_v1_interface, 1, id);
    if (!resource) {
        wl_client_post_no_memory(client);
        return;
    }
    wl_resource_set_implementation(resource, &managerImplementation, nullptr, nullptr);
    ext_background_effect_manager_v1_send_capabilities(
            resource, EXT_BACKGROUND_EFFECT_MANAGER_V1_CAPABILITY_BLUR);
    wl_client_flush(client);
}

} // namespace

wl_global *createBackgroundEffectGlobal(wl_display *display)
{
    return wl_global_create(display, &ext_background_effect_manager_v1_interface, 1, nullptr, bind);
}

} // namespace cutefish::wayland
