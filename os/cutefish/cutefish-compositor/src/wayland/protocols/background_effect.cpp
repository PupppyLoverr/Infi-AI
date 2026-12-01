// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "wayland/protocols/background_effect.h"

#include <algorithm>
#include <ext-background-effect-v1-server-protocol.h>

#include "base/region.h"
#include "compositor/surface.h"
#include "ui/path.h"
#include "wayland/server_util.h"

namespace cutefish::wayland {

namespace {

// Rounded like an application window's corners.
constexpr int kRadius = 12;

// One per surface; forgets the surface when it goes first.
struct Effect
{
    wl_resource *surface = nullptr;
    wl_listener surfaceDestroyed {};
};

void surfaceDestroyed(wl_listener *listener, void *)
{
    Effect *effect = wl_container_of(listener, effect, surfaceDestroyed);
    wl_list_remove(&effect->surfaceDestroyed.link);
    wl_list_init(&effect->surfaceDestroyed.link);
    effect->surface = nullptr;
}

void destroyEffect(wl_resource *resource)
{
    auto *effect = static_cast<Effect *>(wl_resource_get_user_data(resource));
    if (effect->surface) {
        // Destroying the object drops the effect, as the protocol says.
        auto *surface = getUserDataAs<compositor::Surface>(effect->surface);
        surface->setBackgroundBlur({}, 0);
        surface->setBackgroundBlurShape({});
        wl_list_remove(&effect->surfaceDestroyed.link);
    }
    delete effect;
}

void effectDestroy(wl_client *, wl_resource *resource)
{
    wl_resource_destroy(resource);
}

void setBlurRegion(wl_client *, wl_resource *resource, wl_resource *regionResource)
{
    auto *effect = static_cast<Effect *>(wl_resource_get_user_data(resource));
    if (!effect->surface) {
        wl_resource_post_error(resource, EXT_BACKGROUND_EFFECT_SURFACE_V1_ERROR_SURFACE_DESTROYED,
                               "the surface is gone");
        return;
    }
    auto *surface = getUserDataAs<compositor::Surface>(effect->surface);
    if (!regionResource) {
        surface->setBackgroundBlur({}, 0);
        surface->setBackgroundBlurShape({});
        return;
    }
    const base::Region &region = *getUserDataAs<base::Region>(regionResource);
    base::Rect bounds;
    int count = 0;
    ui::Path shape;
    for (const base::Rect &rect : region) {
        bounds = count == 0 ? rect : bounds.united(rect);
        shape.addRect(ui::RectF(rect.x(), rect.y(), rect.width(), rect.height()));
        ++count;
    }
    if (count == 0 || bounds.isEmpty()) {
        surface->setBackgroundBlur({}, 0);
        surface->setBackgroundBlurShape({});
        return;
    }
    surface->setBackgroundBlur(bounds, std::min(kRadius, std::min(bounds.width(), bounds.height()) / 2));
    // One rectangle is the rounded rectangle; more follow their outline.
    surface->setBackgroundBlurShape(count > 1 ? shape : ui::Path());
}

const struct ext_background_effect_surface_v1_interface effectImplementation = {effectDestroy, setBlurRegion};

void managerDestroy(wl_client *, wl_resource *resource)
{
    wl_resource_destroy(resource);
}

void getBackgroundEffect(wl_client *client, wl_resource *resource, uint32_t id, wl_resource *surfaceResource)
{
    auto *effectResource = wl_resource_create(client, &ext_background_effect_surface_v1_interface,
                                              wl_resource_get_version(resource), id);
    if (!effectResource) {
        wl_client_post_no_memory(client);
        return;
    }
    auto *effect = new Effect;
    effect->surface = surfaceResource;
    effect->surfaceDestroyed.notify = surfaceDestroyed;
    wl_resource_add_destroy_listener(surfaceResource, &effect->surfaceDestroyed);
    wl_resource_set_implementation(effectResource, &effectImplementation, effect, destroyEffect);
}

const struct ext_background_effect_manager_v1_interface managerImplementation = {managerDestroy,
                                                                                  getBackgroundEffect};

void bind(wl_client *client, void *, uint32_t version, uint32_t id)
{
    auto *resource = wl_resource_create(client, &ext_background_effect_manager_v1_interface,
                                        std::min<uint32_t>(version, 1), id);
    if (!resource) {
        wl_client_post_no_memory(client);
        return;
    }
    wl_resource_set_implementation(resource, &managerImplementation, nullptr, nullptr);
    ext_background_effect_manager_v1_send_capabilities(resource, EXT_BACKGROUND_EFFECT_MANAGER_V1_CAPABILITY_BLUR);
}

} // namespace

wl_global *createBackgroundEffectGlobal(wl_display *display)
{
    return wl_global_create(display, &ext_background_effect_manager_v1_interface, 1, nullptr, bind);
}

} // namespace cutefish::wayland
