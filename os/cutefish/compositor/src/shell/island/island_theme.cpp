// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/island/island_theme.h"

#include <sys/stat.h>

#include <algorithm>
#include <chrono>
#include <cmath>

#include "base/settings.h"
#include "base/url.h"
#include "core/preferences.h"
#include "shell/island/island_kit.h"
#include "shell/nexiloop/nexiloop_config.h"

namespace cutefish::shell::island {

using ui::Color;

const std::vector<NamedAccent> &accents()
{
    static const std::vector<NamedAccent> list = {
            {"blue", 0x0A84FF},   {"purple", 0xBF5AF2}, {"pink", 0xFF375F},  {"red", 0xFF453A},
            {"orange", 0xFF9F0A}, {"yellow", 0xFFD60A}, {"green", 0x30D158}, {"teal", 0x40C8E0},
            {"graphite", 0x98989D},
    };
    return list;
}

std::optional<Color> parseAccent(const std::string &value)
{
    for (const auto &a : accents())
        if (value == a.id)
            return Color::rgb(a.rgb);
    if (value.size() == 7 && value[0] == '#') {
        uint32_t v = 0;
        for (size_t i = 1; i < 7; ++i) {
            const char c = value[i];
            int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (d < 0)
                return std::nullopt;
            v = v * 16 + uint32_t(d);
        }
        return Color::rgb(v);
    }
    return std::nullopt;
}

static double channel(uint8_t v)
{
    const double c = v / 255.0;
    return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}

double luminance(Color c)
{
    return 0.2126 * channel(c.r) + 0.7152 * channel(c.g) + 0.0722 * channel(c.b);
}

Color mix(Color a, Color b, double t)
{
    auto m = [t](uint8_t x, uint8_t y) { return uint8_t(std::lround(x + (y - x) * t)); };
    return Color {m(a.r, b.r), m(a.g, b.g), m(a.b, b.b), m(a.a, b.a)};
}

// Chroma, 0..255: how far a colour is from grey.
static int chroma(Color c)
{
    return std::max({c.r, c.g, c.b}) - std::min({c.r, c.g, c.b});
}

static void darkSurfaces(Theme &t, Color body)
{
    t.light = false;
    t.body = body;
    t.ink = Color::rgb(0xFFFFFF);
    t.text = Color::rgb(0xF5F5F7);
    t.control = mix(body, Color::rgb(0xFFFFFF), 0.14);
    t.controlActive = mix(body, Color::rgb(0xFFFFFF), 0.22);
    t.scrubTrack = mix(body, Color::rgb(0xFFFFFF), 0.15);
    t.scrubFill = Color::rgb(0x8B8B8B);
    t.rim = Color {255, 255, 255, 20};
}

static void lightSurfaces(Theme &t, Color body)
{
    t.light = true;
    t.body = body;
    t.ink = Color::rgb(0x000000);
    t.text = Color::rgb(0x1D1D1F);
    t.control = mix(body, Color::rgb(0x000000), 0.07);
    t.controlActive = mix(body, Color::rgb(0x000000), 0.13);
    t.scrubTrack = mix(body, Color::rgb(0x000000), 0.1);
    t.scrubFill = Color::rgb(0x6E6E73);
    t.rim = Color {0, 0, 0, 22};
}

Theme resolveTheme(const ThemeInputs &in)
{
    Theme t;
    std::string preset = in.preset;
    // Before presets, the material alone chose the look.
    // "material" (Settings' default) is the same: follow the material.
    if (preset.empty() || preset == "material")
        preset = in.material == "glass" || in.material == "acrylic" ? "glass" : "midnight";
    static const char *known[] = {"midnight", "graphite", "light", "accent", "glass", "auto"};
    if (std::find(std::begin(known), std::end(known), preset) == std::end(known))
        preset = "midnight";
    t.preset = preset;

    // The accent: named, #rrggbb, or the wallpaper's most colourful colour.
    Color accent = Color::rgb(0x0A84FF);
    const Color walls[3] = {in.wallA, in.wallB, in.wallC};
    const Color *vivid = nullptr;
    if (in.wallpaperKnown)
        for (const Color &c : walls)
            if (!vivid || chroma(c) > chroma(*vivid))
                vivid = &c;
    if (auto a = parseAccent(in.accent))
        accent = *a;
    else if ((in.accent == "wallpaper" || (in.accent.empty() && preset == "auto")) && vivid && chroma(*vivid) > 24)
        accent = luminance(*vivid) < 0.08 ? mix(*vivid, Color::rgb(0xFFFFFF), 0.35) : *vivid;
    t.accent = accent;

    if (preset == "midnight") {
        darkSurfaces(t, Color::rgb(0x000000));
        t.control = Color::rgb(0x2C2C2E);
        t.controlActive = Color::rgb(0x3A3A3C);
        t.scrubTrack = Color::rgb(0x2A2A2A);
    } else if (preset == "graphite") {
        darkSurfaces(t, Color::rgb(0x2C2C2E));
    } else if (preset == "light") {
        lightSurfaces(t, Color::rgb(0xF2F2F7));
    } else if (preset == "accent") {
        darkSurfaces(t, mix(Color::rgb(0x0B0B0D), accent, 0.30));
    } else if (preset == "glass") {
        const bool lightGlass = in.glassTone == "light";
        t.material = in.material == "acrylic" ? "acrylic" : "glass";
        if (lightGlass) {
            lightSurfaces(t, Color::rgb(0xFFFFFF).withAlpha(t.material == "acrylic" ? 0.78 : 0.46));
            t.control = Color::rgb(0x000000).withAlpha(0.08);
            t.controlActive = Color::rgb(0x000000).withAlpha(0.14);
        } else {
            darkSurfaces(t, Color::rgb(0x000000).withAlpha(t.material == "acrylic" ? 0.72 : 0.42));
            t.control = Color::rgb(0xFFFFFF).withAlpha(0.12);
            t.controlActive = Color::rgb(0xFFFFFF).withAlpha(0.2);
            t.scrubTrack = Color::rgb(0xFFFFFF).withAlpha(0.16);
        }
    } else { // auto: light on a bright wallpaper, otherwise the wallpaper's darkest colour deepened
        if (!in.wallpaperKnown) {
            darkSurfaces(t, Color::rgb(0x000000));
        } else {
            const double mean = (luminance(in.wallA) + luminance(in.wallB) + luminance(in.wallC)) / 3;
            if (mean > 0.5)
                lightSurfaces(t, mix(Color::rgb(0xF5F5F7), in.wallC, 0.12));
            else
                darkSurfaces(t, mix(Color::rgb(0x050506), in.wallA, 0.35));
        }
    }

    const std::string &r = in.roundness;
    t.roundness = r == "square" ? 0.35 : r == "soft" ? 0.65 : 1.0;
    t.capsule = r == "full";
    t.scale = in.size == "compact" ? 0.9 : in.size == "large" ? 1.12 : 1.0;
    t.speed = in.speed == "slow" ? 1.45 : in.speed == "fast" ? 0.65 : in.speed == "off" ? 0.0 : 1.0;
    // Old names: squircle is the pill, hardware the notch.
    const std::string &idle = in.idle;
    t.idle = idle == "dot" ? "dot" : idle == "hardware" || idle == "notch" ? "notch" : idle == "hidden" ? "hidden" : "pill";
    t.tabs = in.tabs != "off" && in.tabs != "false";
    t.tabLabels = in.tabLabels == "always" || in.tabLabels == "never" ? in.tabLabels : "hover";
    return t;
}

static std::string wallpaperPath()
{
    static std::string cached;
    static long long seen = -2;
    const std::string file = preferencesFile("services");
    struct stat st {};
    const long long mtime = ::stat(file.c_str(), &st) == 0 ? (long long)st.st_mtime : -1;
    if (mtime != seen) {
        seen = mtime;
        cached.clear();
        if (mtime >= 0) {
            const base::Settings settings(file);
            if (settings.intValue("Appearance/BackgroundType", 0) == 0) {
                const std::string w = settings.stringValue("Appearance/Wallpaper", "");
                cached = base::url::toLocalFile(w).value_or(w);
            }
        }
    }
    return cached;
}

const Theme &theme()
{
    static Theme current;
    static std::string signature = "\x01";
    static std::chrono::steady_clock::time_point checked;
    const auto now = std::chrono::steady_clock::now();
    if (now - checked < std::chrono::milliseconds(200) && signature != "\x01")
        return current;
    checked = now;
    auto &cfg = nexiloop::Config::instance();
    ThemeInputs in;
    in.preset = cfg.value("Island/Theme", "");
    in.material = cfg.value("Island/Material", "black");
    in.glassTone = cfg.value("Island/GlassTone", "dark");
    in.accent = cfg.value("Island/Accent", "");
    in.roundness = cfg.value("Island/Roundness", "round");
    in.size = cfg.value("Island/Size", "regular");
    in.speed = cfg.value("Island/AnimationSpeed", "normal");
    in.idle = cfg.value("Island/IdleShape", "pill");
    in.tabs = cfg.value("Island/ShowTabs", "on");
    in.tabLabels = cfg.value("Island/TabLabels", "hover");
    const bool wantsWallpaper = in.preset == "auto" || in.accent == "wallpaper";
    std::string wall;
    if (wantsWallpaper) {
        wall = wallpaperPath();
        if (!wall.empty()) {
            const Palette pal = palette(wall);
            if (pal.valid) {
                in.wallpaperKnown = true;
                in.wallA = pal.a;
                in.wallB = pal.b;
                in.wallC = pal.c;
            }
        }
    }
    std::string sig = in.preset + "|" + in.material + "|" + in.glassTone + "|" + in.accent + "|" + in.roundness + "|" +
                      in.size + "|" + in.speed + "|" + in.idle + "|" + in.tabs + "|" + in.tabLabels + "|" + wall + "|" +
                      (in.wallpaperKnown ? std::to_string(in.wallA.r) + "," + std::to_string(in.wallA.g) + "," +
                                                   std::to_string(in.wallB.b) + "," + std::to_string(in.wallC.r)
                                         : "-");
    if (sig != signature) {
        signature = std::move(sig);
        current = resolveTheme(in);
    }
    return current;
}

ThemeScope::ThemeScope()
{
    const Theme &t = theme();
    Color *slots[9] = {&tok::ink,        &tok::text,       &tok::control,   &tok::controlActive, &tok::scrubTrack,
                       &tok::scrubFill,  &tok::selectBlue, &tok::rim,       &tok::pillTrack};
    const Color values[9] = {t.ink,       t.text,   t.control, t.controlActive, t.scrubTrack,
                             t.scrubFill, t.accent, t.rim,     t.light ? t.control : Color::rgb(0x1D1D1F)};
    for (int i = 0; i < 9; ++i) {
        m_saved[i] = *slots[i];
        *slots[i] = values[i];
    }
}

ThemeScope::~ThemeScope()
{
    Color *slots[9] = {&tok::ink,        &tok::text,       &tok::control,   &tok::controlActive, &tok::scrubTrack,
                       &tok::scrubFill,  &tok::selectBlue, &tok::rim,       &tok::pillTrack};
    for (int i = 0; i < 9; ++i)
        *slots[i] = m_saved[i];
}

} // namespace cutefish::shell::island
