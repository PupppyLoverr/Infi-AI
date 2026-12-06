// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// The notch's look (Settings > Notch > Theme): a preset (Midnight, Graphite, Light, Accent
// tint, Liquid Glass, Auto from the wallpaper), the accent colour, corner roundness, size, the
// idle shape, animation speed and the tab strip. Read from shell.conf [Island]; resolveTheme()
// is pure so the tests can check every preset.

#ifndef CUTEFISH_SHELL_ISLAND_ISLAND_THEME_H_
#define CUTEFISH_SHELL_ISLAND_ISLAND_THEME_H_

#include <optional>
#include <string>
#include <vector>

#include "ui/painter.h"

namespace cutefish::shell::island {

struct Theme {
    std::string preset = "midnight"; // midnight graphite light accent glass auto
    std::string material = "black";  // black (opaque) glass acrylic
    bool light = false;              // dark text on a light body
    ui::Color body = ui::Color::rgb(0x000000);
    ui::Color ink = ui::Color::rgb(0xFFFFFF);
    ui::Color text = ui::Color::rgb(0xF5F5F7);
    ui::Color control = ui::Color::rgb(0x2C2C2E);
    ui::Color controlActive = ui::Color::rgb(0x3A3A3C);
    ui::Color scrubTrack = ui::Color::rgb(0x2A2A2A);
    ui::Color scrubFill = ui::Color::rgb(0x8B8B8B);
    ui::Color rim = ui::Color {255, 255, 255, 20};
    ui::Color accent = ui::Color::rgb(0x0A84FF);
    // Corner radius as a share of the default: square 0.35, soft 0.65, round 1; full keeps capsules.
    double roundness = 1;
    bool capsule = false;
    // Every shape and page scaled: compact 0.9, regular 1, large 1.12.
    double scale = 1;
    // The spring's response multiplied by this: slow 1.45, normal 1, fast 0.65; 0 is no animation.
    double speed = 1;
    std::string idle = "pill"; // pill notch dot hidden
    bool tabs = true;
    std::string tabLabels = "hover"; // hover always never
};

// The named accents, in the order Settings shows them.
struct NamedAccent {
    const char *id;
    uint32_t rgb;
};
const std::vector<NamedAccent> &accents();
std::optional<ui::Color> parseAccent(const std::string &value);

struct ThemeInputs {
    std::string preset, material, glassTone, accent, roundness, size, speed, idle, tabs, tabLabels;
    // For Auto and for the "wallpaper" accent: the wallpaper's three dominant colours, dark first.
    bool wallpaperKnown = false;
    ui::Color wallA, wallB, wallC;
};
Theme resolveTheme(const ThemeInputs &in);

// The theme from shell.conf, recomputed when the file or the wallpaper's palette changes.
const Theme &theme();

// While alive, the kit's colour tokens follow the theme; restored on destruction.
class ThemeScope
{
public:
    ThemeScope();
    ~ThemeScope();
    ThemeScope(const ThemeScope &) = delete;
    ThemeScope &operator=(const ThemeScope &) = delete;

private:
    ui::Color m_saved[9];
};

// WCAG relative luminance, 0..1.
double luminance(ui::Color c);
ui::Color mix(ui::Color a, ui::Color b, double t);

} // namespace cutefish::shell::island

#endif
