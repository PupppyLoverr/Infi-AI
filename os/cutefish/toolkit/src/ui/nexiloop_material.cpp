// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/nexiloop_material.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include "base/settings.h"

namespace cutefish::ui {

namespace {

std::string toLower(std::string_view sv)
{
    std::string out(sv);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    return out;
}

std::string configRoot()
{
    if (const char* xdg = std::getenv("XDG_CONFIG_HOME"); xdg && *xdg)
        return xdg;
    if (const char* home = std::getenv("HOME"); home && *home)
        return std::string(home) + "/.config";
    return "/tmp";
}

// Lightweight zero-dependency string value extractor for look.json fallback.
std::string jsonString(const std::string& body, std::string_view key)
{
    const std::string needle = "\"" + std::string(key) + "\"";
    size_t pos = body.find(needle);
    if (pos == std::string::npos)
        return {};
    pos = body.find(':', pos + needle.size());
    if (pos == std::string::npos)
        return {};
    pos = body.find('"', pos + 1);
    if (pos == std::string::npos)
        return {};
    const size_t end = body.find('"', pos + 1);
    if (end == std::string::npos)
        return {};
    return body.substr(pos + 1, end - pos - 1);
}

bool jsonBool(const std::string& body, std::string_view key, bool fallback)
{
    const std::string needle = "\"" + std::string(key) + "\"";
    size_t pos = body.find(needle);
    if (pos == std::string::npos)
        return fallback;
    pos = body.find(':', pos + needle.size());
    if (pos == std::string::npos)
        return fallback;
    while (pos + 1 < body.size() && std::isspace(static_cast<unsigned char>(body[pos + 1])))
        ++pos;
    if (body.compare(pos + 1, 4, "true") == 0)
        return true;
    if (body.compare(pos + 1, 5, "false") == 0)
        return false;
    return fallback;
}

int jsonInt(const std::string& body, std::string_view key, int fallback)
{
    const std::string needle = "\"" + std::string(key) + "\"";
    size_t pos = body.find(needle);
    if (pos == std::string::npos)
        return fallback;
    pos = body.find(':', pos + needle.size());
    if (pos == std::string::npos)
        return fallback;
    while (pos + 1 < body.size() && std::isspace(static_cast<unsigned char>(body[pos + 1])))
        ++pos;
    try {
        return std::stoi(body.substr(pos + 1));
    } catch (...) {
        return fallback;
    }
}

bool userHasSfProInstalled()
{
    const char* home = std::getenv("HOME");
    if (!home || !*home)
        return false;
    std::error_code ec;
    const std::filesystem::path userFonts = std::filesystem::path(home) / ".local/share/fonts";
    if (!std::filesystem::exists(userFonts, ec))
        return false;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(userFonts, ec)) {
        const std::string fn = toLower(entry.path().filename().string());
        if (fn.find("sf-pro") != std::string::npos || fn.find("sfpro") != std::string::npos)
            return true;
    }
    return false;
}

} // namespace

MaterialMode parseMaterialMode(std::string_view value, MaterialMode fallback)
{
    const std::string lower = toLower(value);
    if (lower == "normal" || lower == "solid" || lower == "opaque")
        return MaterialMode::Normal;
    if (lower == "acrylic" || lower == "frosted" || lower == "blur")
        return MaterialMode::Acrylic;
    if (lower == "glass" || lower == "liquid" || lower == "liquid-glass")
        return MaterialMode::Glass;
    return fallback;
}

NexiloopLook NexiloopLook::load()
{
    NexiloopLook look;
    const std::string root = configRoot();

    // 1. Cutefish's shell.conf is the primary native config source.
    const std::string shellPath = root + "/cutefish/shell.conf";
    if (std::filesystem::exists(shellPath)) {
        const base::Settings settings(shellPath);
        look.globalMode = parseMaterialMode(settings.stringValue("Material/Mode", "glass"));
        look.glassIntensity = std::clamp(int(settings.doubleValue("Material/GlassIntensity", 50)), 0, 100);
        look.reduceTransparency = settings.boolValue("Accessibility/ReduceTransparency", false);
        look.increasedContrast = settings.boolValue("Accessibility/IncreaseContrast", false);
        look.barStyle = toLower(settings.stringValue("MenuBar/Style", "menubar"));
        look.lockLayout = toLower(settings.stringValue("LockScreen/Layout", "depth"));
        look.stageManager = settings.boolValue("WindowManager/StageManager", false);
        look.topBarOverride = toLower(settings.stringValue("MaterialOverrides/topBar", "inherit"));
        look.dockOverride = toLower(settings.stringValue("MaterialOverrides/dock", "inherit"));
        look.controlCenterOverride = toLower(settings.stringValue("MaterialOverrides/controlCenter", "inherit"));
        look.notchOverride = toLower(settings.stringValue("MaterialOverrides/notch", "inherit"));
        look.overlaysOverride = toLower(settings.stringValue("MaterialOverrides/overlays", "inherit"));
    }

    // 2. Fallback / overlay from ~/.config/nexiloop/look.json (or solyra/look.json).
    for (const std::string& candidate : {root + "/nexiloop/look.json", root + "/solyra/look.json"}) {
        std::ifstream ifs(candidate);
        if (!ifs)
            continue;
        std::string body((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        if (const std::string m = jsonString(body, "appearanceMode"); !m.empty())
            look.globalMode = parseMaterialMode(m, look.globalMode);
        look.darkMode = jsonBool(body, "dark", look.darkMode);
        look.reduceTransparency = jsonBool(body, "reduceTransparency", look.reduceTransparency);
        look.increasedContrast = jsonBool(body, "increasedContrast", look.increasedContrast);
        look.glassIntensity = std::clamp(jsonInt(body, "glass", look.glassIntensity), 0, 100);
        if (const std::string bs = jsonString(body, "barStyle"); !bs.empty())
            look.barStyle = toLower(bs);
        if (const std::string ll = jsonString(body, "lockLayout"); !ll.empty())
            look.lockLayout = toLower(ll);
        if (const std::string sk = jsonString(body, "activeSkin"); !sk.empty())
            look.activeSkin = toLower(sk);
        look.stageManager = jsonBool(body, "stageManager", look.stageManager);
        break;
    }

    return look;
}

MaterialMode NexiloopLook::effectiveMode(SurfaceRole role) const
{
    if (reduceTransparency)
        return MaterialMode::Normal;
    std::string_view ov = "inherit";
    switch (role) {
    case SurfaceRole::TopBar:        ov = topBarOverride; break;
    case SurfaceRole::Dock:          ov = dockOverride; break;
    case SurfaceRole::ControlCenter: ov = controlCenterOverride; break;
    case SurfaceRole::Notch:         ov = notchOverride; break;
    case SurfaceRole::Popups:
    case SurfaceRole::Overlays:      ov = overlaysOverride; break;
    case SurfaceRole::Windows:       ov = "inherit"; break;
    }
    if (!ov.empty() && ov != "inherit")
        return parseMaterialMode(ov, globalMode);
    return globalMode;
}

GlassMaterial nexiloopGlassMaterial(SurfaceRole role, bool darkMode, const NexiloopLook& look)
{
    const MaterialMode mode = look.effectiveMode(role);
    const double strength = std::clamp(look.glassIntensity, 0, 100) / 100.0;
    GlassMaterial g;

    if (darkMode) {
        g.tintRed = 0.12;
        g.tintGreen = 0.13;
        g.tintBlue = 0.16;
    } else {
        g.tintRed = 0.97;
        g.tintGreen = 0.98;
        g.tintBlue = 1.00;
    }

    if (mode == MaterialMode::Normal) {
        g.blurSigma = 0;
        g.displacement = 0;
        g.chroma = 0;
        g.specularIntensity = 0;
        g.sheen = 0;
        g.saturation = 1.0;
        g.rim = 0;
        g.tintAlpha = 1.0;
        return g;
    }

    if (mode == MaterialMode::Acrylic) {
        g.blurSigma = 18.0 + 10.0 * strength;
        g.bevel = 0;
        g.depth = 0;
        g.ior = 1.0;
        g.displacement = 0;
        g.chroma = 0;
        g.specularIntensity = 0;
        g.sheen = 0.04;
        g.saturation = 1.12;
        g.rim = 0.8;
        const double base = darkMode ? 0.72 : 0.76;
        g.tintAlpha = std::min(0.95, base + (look.increasedContrast ? 0.14 : 0.0));
        return g;
    }

    // MaterialMode::Glass — Liquid Glass tokens (audited 0.5 target, 1.4 px specular rim, vibrancy).
    g.blurSigma = 4.2 + 2.4 * strength;
    g.bevel = 14.0;
    g.depth = 16.0;
    g.ior = 1.7;
    g.profile = 2.5;
    g.displacement = 18.0 + 14.0 * strength;
    g.chroma = 0.032;
    g.lightAngle = 50.0;
    g.specularIntensity = 0.28;
    g.shininess = 44.0;
    g.sheen = 0.12;
    g.saturation = 1.24;
    g.rim = 1.4;
    double baseAlpha = 0.52;
    if (role == SurfaceRole::ControlCenter || role == SurfaceRole::Popups || role == SurfaceRole::Overlays)
        baseAlpha = darkMode ? 0.56 : 0.60;
    else if (role == SurfaceRole::Notch)
        baseAlpha = darkMode ? 0.78 : 0.72;
    g.tintAlpha = std::min(0.94, baseAlpha + (look.increasedContrast ? 0.16 : 0.0));
    return g;
}

GlassMaterial nexiloopGlassMaterial(SurfaceRole role, bool darkMode)
{
    return nexiloopGlassMaterial(role, darkMode, NexiloopLook::load());
}

std::string nexiloopDefaultFontFamily(std::string_view requested)
{
    const std::string lower = toLower(requested);
    if ((lower.find("sf pro") != std::string::npos || lower.find("sfpro") != std::string::npos)
        && userHasSfProInstalled()) {
        return std::string(requested);
    }
    if (!requested.empty() && lower.find("sf pro") == std::string::npos && lower.find("sfpro") == std::string::npos)
        return std::string(requested);
    return "Inter";
}

} // namespace cutefish::ui
