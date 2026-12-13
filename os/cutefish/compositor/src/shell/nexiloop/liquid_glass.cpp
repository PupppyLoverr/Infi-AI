// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/nexiloop/liquid_glass.h"

#include <algorithm>
#include <cmath>

#include "shell/nexiloop/nexiloop_config.h"
#include "shell/shell_data.h"
#include "ui/glyph_run.h"
#include "ui/painter.h"
#include "ui/text_layout.h"

namespace cutefish::shell::nexiloop {

static Material parse(const std::string &name, Material fallback)
{
    if (name == "normal")
        return Material::Normal;
    if (name == "acrylic")
        return Material::Acrylic;
    if (name == "glass")
        return Material::Glass;
    return fallback;
}

Material material(const std::string &surface)
{
    Config &config = Config::instance();
    const Material global = parse(config.value("Appearance/Material", "glass"), Material::Glass);
    if (surface.empty())
        return global;
    return parse(config.value("Appearance/" + surface + "Material"), global);
}

std::string materialName(Material material)
{
    switch (material) {
    case Material::Normal:
        return "normal";
    case Material::Acrylic:
        return "acrylic";
    case Material::Glass:
        break;
    }
    return "glass";
}

double glassLevel()
{
    return std::clamp(Config::instance().number("Appearance/GlassLevel", GlassTokens::kDefaultLevel), 0.0, 1.0);
}

Look look()
{
    Config &config = Config::instance();
    Look l;
    l.rim = std::clamp(config.number("Appearance/Rim", l.rim), 0.0, 1.0);
    l.vibrancy = std::clamp(config.number("Appearance/Vibrancy", l.vibrancy), 0.0, 1.0);
    l.specular = std::clamp(config.number("Appearance/Specular", l.specular), 0.0, 1.0);
    l.glassStrength = std::clamp(config.number("Appearance/GlassStrength", 50), 0.0, 100.0) / 100.0;
    l.frostStrength = std::clamp(config.number("Appearance/FrostStrength", 50), 0.0, 100.0) / 100.0;
    l.avatarMenu = config.value("MenuBar/Logo", "nexiloop") == "avatar";
    return l;
}

double glassBodyAlpha(double requestedAlpha, double level)
{
    // Level 0.5 leaves a requested 0.72 body at 0.50: half the backdrop shows
    // through, the audited target. Lower levels approach the request, higher
    // ones clear the body down to a 0.12 film.
    const double clear = 0.12;
    const double atHalf = 0.5;
    if (level <= 0.5)
        return std::clamp(requestedAlpha + (atHalf - requestedAlpha) * (level / 0.5), 0.0, 1.0);
    return std::clamp(atHalf + (clear - atHalf) * ((level - 0.5) / 0.5), 0.0, 1.0);
}

render::GlassParams applyMaterial(render::GlassParams glass, const std::string &surface)
{
    return applyMaterial(glass, material(surface));
}

render::GlassParams applyMaterial(render::GlassParams glass, Material material)
{
    const Look knobs = look();
    switch (material) {
    case Material::Normal:
        return glass;
    case Material::Acrylic:
        glass.displacement = 0;
        glass.chroma = 0;
    {
        // 0.5 is the designed frost; below it the blur narrows and the body thins, above both grow.
        const double f = knobs.frostStrength * 2;
        glass.blurSigma = glassFixed(18.0 * (0.35 + 0.65 * f));
        glass.plainSigma = glassFixed(40.0 * (0.35 + 0.65 * f));
        glass.saturation = glassFixed(1.0 + 0.5 * knobs.vibrancy);
        glass.tintAlpha = glassFixed(std::clamp(glass.tintAlpha + 0.12 * f, 0.0, 0.92));
        glass.rim = 0;
        return glass;
    }
    case Material::Glass:
        break;
    }
    const double level = glassLevel();
    const double luminance = 0.2126 * glass.tintRed + 0.7152 * glass.tintGreen + 0.0722 * glass.tintBlue;
    // Light bodies: dark tints lift a little, light tints go to near white.
    const double lift = luminance > 0.5 ? 0.6 : 0.15;
    glass.tintRed = glassFixed(glass.tintRed + (1 - glass.tintRed) * lift);
    glass.tintGreen = glassFixed(glass.tintGreen + (1 - glass.tintGreen) * lift);
    glass.tintBlue = glassFixed(glass.tintBlue + (1 - glass.tintBlue) * lift);
    glass.tintAlpha = glassFixed(glassBodyAlpha(glass.tintAlpha, level));
    glass.rim = glassFixed(GlassTokens::kRimWidth * knobs.rim);
    glass.saturation = glassFixed(1.0 + 0.9 * knobs.vibrancy);
    // 0.5 is the designed glass; the strength scales what makes it read as glass: the highlight,
    // the sheen, the rim, the lens edge and how much the backdrop's colour comes through.
    const double g = knobs.glassStrength * 2;
    glass.rim = glassFixed(GlassTokens::kRimWidth * knobs.rim * (0.4 + 0.6 * g));
    glass.saturation = glassFixed(1.0 + 0.9 * knobs.vibrancy * (0.5 + 0.5 * g));
    glass.specularIntensity = glassFixed(std::min(1.0, knobs.specular * g));
    glass.sheen = glassFixed(std::min(0.3, GlassTokens::kSheen * knobs.specular / GlassTokens::kSpecular * g));
    glass.bevel = glassFixed(std::max<double>(glass.bevel, 16) * (0.5 + 0.5 * g));
    // Stronger glass bends the backdrop more and carries a thinner body.
    glass.displacement = glassFixed(glass.displacement * (0.4 + 0.6 * g));
    glass.tintAlpha = glassFixed(std::clamp(glass.tintAlpha * (1.3 - 0.3 * g), 0.0, 1.0));
    glass.ior = glassFixed(1.6);
    return glass;
}

static ui::TextLayout makeLayout(const std::string &text, double pointSize, bool bold, double scale,
                                 ui::Color color = ui::Color::rgb(0))
{
    ui::FontSpec font;
    font.family = Config::instance().value("Appearance/Font", "Inter");
    font.pointSize = pointSize;
    font.bold = bold;
    ui::TextLayout layout(text, font, scale);
    layout.setDefaultColor(color);
    layout.beginLayout();
    layout.createLine(100000, {0, 0});
    layout.endLayout();
    return layout;
}

double TextDrawer::width(const std::string &text, double pointSize, bool bold, double scale)
{
    if (text.empty())
        return 0;
    ui::TextLayout layout = makeLayout(text, pointSize, bold, scale);
    return layout.lineCount() ? layout.lineAt(0).naturalTextWidth : 0;
}

double TextDrawer::draw(ui::Painter &painter, const std::string &text, const ui::RectF &box, double pointSize,
                        bool bold, ui::Color color, Align align)
{
    if (text.empty())
        return 0;
    ui::TextLayout layout = makeLayout(text, pointSize, bold, painter.scale(), color);
    if (!layout.lineCount())
        return 0;
    const ui::TextLayout::Line &line = layout.lineAt(0);
    const double w = std::min(line.naturalTextWidth, box.width);
    double x = box.x;
    if (align == Align::Center)
        x = box.x + (box.width - w) / 2;
    else if (align == Align::Right)
        x = box.x + box.width - w;
    const double h = line.ascent + line.descent;
    const double y = box.y + (box.height - h) / 2;
    painter.save();
    painter.clip(box);
    layout.draw(painter, {std::round(x * painter.scale()) / painter.scale(), std::round(y * painter.scale()) / painter.scale()});
    painter.restore();
    return line.naturalTextWidth;
}

} // namespace cutefish::shell::nexiloop
