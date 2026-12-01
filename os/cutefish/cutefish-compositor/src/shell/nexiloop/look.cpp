// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "shell/nexiloop/look.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <optional>
#include <sys/stat.h>

#include "base/file_watcher.h"
#include "base/paths.h"
#include "base/settings.h"

namespace cutefish::shell::nexiloop {

namespace {

constexpr const char *kSurfaceKeys[] = {"Dock", "MenuBar", "ControlCenter", "Popup", "Notch", "Widget"};

std::optional<Look> &testingLook()
{
    static std::optional<Look> look;
    return look;
}

struct Cache
{
    Look look;
    struct timespec mtime = {};
    bool exists = false;
    std::chrono::steady_clock::time_point checked;
    bool loaded = false;
};

Cache &cache()
{
    static Cache instance;
    return instance;
}

float fixed(double value)
{
    return float(std::round(value * 256.0) / 256.0);
}

} // namespace

std::string lookPath()
{
    return base::paths::configHome() + "/nexiloop/look.conf";
}

Material parseMaterial(std::string_view text, Material fallback)
{
    if (text == "glass" || text == "Glass")
        return Material::Glass;
    if (text == "acrylic" || text == "Acrylic")
        return Material::Acrylic;
    if (text == "normal" || text == "Normal" || text == "solid")
        return Material::Normal;
    return fallback;
}

Look parseLook(const std::string &path)
{
    Look look;
    base::Settings settings(path);
    look.material = parseMaterial(settings.stringValue("Look/Material"), look.material);
    look.rim = std::clamp(settings.doubleValue("Look/Rim", look.rim), 0.0, 1.0);
    look.vibrancy = std::clamp(settings.doubleValue("Look/Vibrancy", look.vibrancy), 0.0, 1.0);
    look.specular = std::clamp(settings.doubleValue("Look/Specular", look.specular), 0.0, 1.0);
    look.avatarMenu = settings.stringValue("MenuBar/Logo") == "avatar";
    for (int i = 0; i < 6; ++i) {
        // The notch stays black unless asked: it stands in for a camera housing.
        const Material fallback = i == int(Surface::Notch) ? Material::Normal : look.material;
        look.surfaces[i] = parseMaterial(settings.stringValue(std::string("Surfaces/") + kSurfaceKeys[i]), fallback);
    }
    return look;
}

const Look &look()
{
    if (testingLook())
        return *testingLook();
    Cache &cache = nexiloop::cache();
    const auto now = std::chrono::steady_clock::now();
    if (cache.loaded && now - cache.checked < std::chrono::milliseconds(500))
        return cache.look;
    cache.checked = now;
    const std::string path = lookPath();
    struct stat st = {};
    const bool exists = ::stat(path.c_str(), &st) == 0;
    const bool same = cache.loaded && exists == cache.exists
            && (!exists || (st.st_mtim.tv_sec == cache.mtime.tv_sec && st.st_mtim.tv_nsec == cache.mtime.tv_nsec));
    if (!same) {
        cache.look = exists ? parseLook(path) : Look{};
        cache.exists = exists;
        cache.mtime = st.st_mtim;
        cache.loaded = true;
    }
    return cache.look;
}

Material materialFor(Surface surface)
{
    return look().surfaces[int(surface)];
}

void applyLook(render::GlassParams &glass, Surface surface, bool dark)
{
    if (!glass.enabled || glass.ignoresOpaqueBackdrop)
        return;
    const Look &l = look();
    switch (materialFor(surface)) {
    case Material::Glass:
        // Liquid Glass: a clear, lightly tinted lens with a bright lit rim and
        // vibrant colour behind it. Dark mode keeps a cool, light body rather
        // than a grey one, so the wallpaper reads through.
        glass.rim = fixed(std::max<double>(glass.rim, l.rim));
        glass.specularIntensity = fixed(l.specular);
        glass.sheen = fixed(0.12 + l.specular * 0.16);
        glass.saturation = fixed(1.0 + l.vibrancy * (dark ? 0.55 : 0.7));
        glass.chroma = fixed(std::max<double>(glass.chroma, 0.02));
        if (dark) {
            glass.tintRed = fixed(0.80);
            glass.tintGreen = fixed(0.86);
            glass.tintBlue = fixed(0.96);
            glass.tintAlpha = fixed(std::clamp<double>(glass.tintAlpha * 0.35, 0.10, 0.20));
        } else {
            glass.tintAlpha = fixed(std::clamp<double>(glass.tintAlpha * 0.6, 0.14, 0.36));
        }
        break;
    case Material::Acrylic:
        // Frosted: no lensing, a heavy blur (the kernel tops out near sigma 8)
        // under a denser tint.
        glass.displacement = 0;
        glass.chroma = 0;
        glass.specularIntensity = 0;
        glass.blurSigma = fixed(8.0);
        glass.saturation = fixed(1.0 + l.vibrancy * 0.5);
        glass.rim = fixed(l.rim * 0.7);
        glass.tintRed = glass.tintGreen = glass.tintBlue = fixed(dark ? 0.16 : 0.97);
        glass.tintAlpha = fixed(dark ? 0.62 : 0.58);
        break;
    case Material::Normal:
        // Nearly solid, as macOS does with Reduce Transparency.
        glass.displacement = 0;
        glass.chroma = 0;
        glass.specularIntensity = 0;
        glass.blurSigma = fixed(8.0);
        glass.saturation = 1;
        glass.rim = fixed(l.rim * 0.5);
        glass.tintRed = glass.tintGreen = glass.tintBlue = fixed(dark ? (surface == Surface::Notch ? 0.0 : 0.13) : 0.96);
        glass.tintAlpha = fixed(0.94);
        break;
    }
}

const char *materialName(Material material)
{
    switch (material) {
    case Material::Glass:
        return "glass";
    case Material::Acrylic:
        return "acrylic";
    case Material::Normal:
        return "normal";
    }
    return "glass";
}

Material nextMaterial(Material material)
{
    switch (material) {
    case Material::Glass:
        return Material::Acrylic;
    case Material::Acrylic:
        return Material::Normal;
    case Material::Normal:
        return Material::Glass;
    }
    return Material::Glass;
}

void setMaterial(Material material)
{
    const std::string path = lookPath();
    std::error_code error;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), error);
    {
        base::Settings settings(path);
        settings.setValue("Look/Material", materialName(material));
        for (int i = 0; i < 6; ++i) {
            if (i == int(Surface::Notch))
                continue;
            settings.remove(std::string("Surfaces/") + kSurfaceKeys[i]);
        }
    }
    cache().loaded = false;
    if (testingLook()) {
        for (int i = 0; i < 6; ++i)
            if (i != int(Surface::Notch))
                testingLook()->surfaces[i] = material;
        testingLook()->material = material;
    }
}

base::Signal<> &changed()
{
    static base::Signal<> signal;
    static base::FileWatch watch = [] {
        const std::string path = lookPath();
        std::error_code error;
        std::filesystem::create_directories(std::filesystem::path(path).parent_path(), error);
        return base::FileWatch::file(path, [] {
            cache().loaded = false;
            signal();
        });
    }();
    (void)watch;
    return signal;
}

void setLookForTesting(const Look &look)
{
    testingLook() = look;
}

} // namespace cutefish::shell::nexiloop
