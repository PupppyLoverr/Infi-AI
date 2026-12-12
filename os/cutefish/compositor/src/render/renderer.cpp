// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "render/renderer.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

namespace cutefish::render {

namespace {
std::optional<Color> s_opaqueBackdrop;
}

std::optional<Color> opaqueBackdrop()
{
    return s_opaqueBackdrop;
}

void setOpaqueBackdrop(std::optional<Color> color)
{
    s_opaqueBackdrop = color;
}

namespace {
bool s_softwareRendering = false;
std::vector<std::function<void()>> &softwareRenderingObservers()
{
    static std::vector<std::function<void()>> observers;
    return observers;
}
}

bool reducedEffects()
{
    static const bool reduced = [] {
        const char *value = std::getenv("NEXILOOP_REDUCE_EFFECTS");
        return value && std::string(value) == "1";
    }();
    return reduced;
}

bool softwareRendering()
{
    return s_softwareRendering;
}

void setSoftwareRendering(bool software)
{
    if (software == s_softwareRendering)
        return;
    s_softwareRendering = software;
    for (const auto &observer : std::vector<std::function<void()>>(softwareRenderingObservers()))
        observer();
}

void addSoftwareRenderingObserver(std::function<void()> callback)
{
    softwareRenderingObservers().push_back(std::move(callback));
}

const Renderer::TextureSet& Renderer::cachedTextureSet(const std::string& key,
                                                       const std::function<TextureSet()>& make)
{
    const auto found =
        std::find_if(m_textureCache.begin(), m_textureCache.end(), [&](const auto& item) {
            return item.key == key;
        });
    if (found != m_textureCache.end()) {
        m_textureCache.splice(m_textureCache.begin(), m_textureCache, found);
        return m_textureCache.front().textures;
    }

    // Factory only rasterizes/uploads; it must not call back into the scene.
    auto textures = make();
    ++m_textureCacheMisses;
    if (m_textureCache.size() == textureCacheLimit)
        m_textureCache.pop_back();
    m_textureCache.push_front({key, std::move(textures)});
    return m_textureCache.front().textures;
}

} // namespace cutefish::render
