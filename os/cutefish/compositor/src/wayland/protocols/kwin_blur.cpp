// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "wayland/protocols/kwin_blur.h"

#include <optional>
#include <org-kde-kwin-blur-server-protocol.h>

#include "base/region.h"
#include "compositor/surface.h"
#include "wayland/server_util.h"

namespace cutefish::wayland {

namespace {

// A region larger than any surface: "the whole surface" when the client sets no region. The
// scene clips the blur rectangle to the surface.
constexpr int kWhole = 1 << 15;
constexpr int kCornerRadius = 12;

struct Blur {
    wl_resource *surface = nullptr;
    wl_listener surfaceDestroyed {};
    std::optional<base::Rect> pending; // client coordinates; nullopt = whole surface
};

void onSurfaceDestroyed(wl_listener *listener, void *)
{
    Blur *blur = wl_container_of(listener, blur, surfaceDestroyed);
    blur->surface = nullptr;
    wl_list_remove(&blur->surfaceDestroyed.link);
    wl_list_init(&blur->surfaceDestroyed.link);
}

void apply(wl_resource *surfaceResource, std::optional<base::Rect> rect)
{
    auto *surface = getUserDataAs<compositor::Surface>(surfaceResource);
    if (!surface)
        return;
    const base::Rect r = rect ? *rect : base::Rect(0, 0, kWhole, kWhole);
    // KWin's blur is a frosted backdrop, not a lens: Cutefish's plain background blur, with the
    // window's corner radius so the frost follows the rounded frame.
    surface->setBackgroundBlur(clientRect(r.x(), r.y(), r.width(), r.height()), kCornerRadius);
    render::GlassParams glass = surface->pendingGlass();
    glass.enabled = false;
    surface->setGlass(glass);
}

void blurCommit(wl_client *, wl_resource *resource)
{
    auto *blur = getUserDataAs<Blur>(resource);
    if (blur && blur->surface)
        apply(blur->surface, blur->pending);
}

void blurSetRegion(wl_client *, wl_resource *resource, wl_resource *region)
{
    auto *blur = getUserDataAs<Blur>(resource);
    if (!blur)
        return;
    if (!region) {
        blur->pending.reset();
        return;
    }
    const base::Region &r = *getUserDataAs<base::Region>(region);
    blur->pending = r.isEmpty() ? std::optional<base::Rect>(base::Rect()) : std::optional<base::Rect>(r.boundingRect());
}

void blurRelease(wl_client *, wl_resource *resource)
{
    wl_resource_destroy(resource);
}

const struct org_kde_kwin_blur_interface kBlurImpl = {
        .commit = blurCommit,
        .set_region = blurSetRegion,
        .release = blurRelease,
};

void destroyBlur(wl_resource *resource)
{
    auto *blur = getUserDataAs<Blur>(resource);
    if (!blur)
        return;
    if (blur->surface)
        wl_list_remove(&blur->surfaceDestroyed.link);
    delete blur;
}

void managerCreate(wl_client *client, wl_resource *resource, uint32_t id, wl_resource *surface)
{
    wl_resource *blurResource =
            wl_resource_create(client, &org_kde_kwin_blur_interface, wl_resource_get_version(resource), id);
    if (!blurResource) {
        wl_client_post_no_memory(client);
        return;
    }
    auto *blur = new Blur;
    blur->surface = surface;
    blur->surfaceDestroyed.notify = onSurfaceDestroyed;
    wl_resource_add_destroy_listener(surface, &blur->surfaceDestroyed);
    wl_resource_set_implementation(blurResource, &kBlurImpl, blur, destroyBlur);
}

void managerUnset(wl_client *, wl_resource *, wl_resource *surfaceResource)
{
    auto *surface = getUserDataAs<compositor::Surface>(surfaceResource);
    if (!surface)
        return;
    surface->setBackgroundBlur({}, 0);
    render::GlassParams glass = surface->pendingGlass();
    glass.enabled = false;
    surface->setGlass(glass);
}

const struct org_kde_kwin_blur_manager_interface kManagerImpl = {
        .create = managerCreate,
        .unset = managerUnset,
};

void bindManager(wl_client *client, void *, uint32_t version, uint32_t id)
{
    wl_resource *resource = wl_resource_create(client, &org_kde_kwin_blur_manager_interface, int(version), id);
    if (!resource) {
        wl_client_post_no_memory(client);
        return;
    }
    wl_resource_set_implementation(resource, &kManagerImpl, nullptr, nullptr);
}

} // namespace

wl_global *createKwinBlurGlobal(wl_display *display)
{
    return wl_global_create(display, &org_kde_kwin_blur_manager_interface, 1, nullptr, bindManager);
}

} // namespace cutefish::wayland
