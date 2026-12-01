// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <string>
#include <string_view>

#include "ui/window.h"

namespace cutefish::ui {

enum class MaterialMode {
    Normal,
    Acrylic,
    Glass,
};

enum class SurfaceRole {
    TopBar,
    Dock,
    ControlCenter,
    Notch,
    Popups,
    Overlays,
    Windows,
};

struct NexiloopLook {
    MaterialMode globalMode = MaterialMode::Glass;
    bool darkMode = true;
    bool reduceTransparency = false;
    bool increasedContrast = false;
    int glassIntensity = 50; // 0..100
    std::string barStyle = "menubar";
    std::string lockLayout = "depth";
    std::string activeSkin = "default";
    bool stageManager = false;

    std::string topBarOverride = "inherit";
    std::string dockOverride = "inherit";
    std::string controlCenterOverride = "inherit";
    std::string notchOverride = "inherit";
    std::string overlaysOverride = "inherit";

    static NexiloopLook load();
    MaterialMode effectiveMode(SurfaceRole role) const;
};

MaterialMode parseMaterialMode(std::string_view value, MaterialMode fallback = MaterialMode::Glass);

// Calibrated Liquid Glass / Acrylic / Normal tokens for cutefish-toolkit & compositor surfaces.
// Enforces the audited 0.5 tint target, 1.4 px bright rim, vibrancy, and WCAG contrast floor.
GlassMaterial nexiloopGlassMaterial(SurfaceRole role, bool darkMode, const NexiloopLook& look);
GlassMaterial nexiloopGlassMaterial(SurfaceRole role, bool darkMode);

// Rule D11 font resolution: defaults to Inter; uses SF Pro only if explicitly installed by user.
std::string nexiloopDefaultFontFamily(std::string_view requested = {});

} // namespace cutefish::ui
