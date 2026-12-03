// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/controlcenter/panel_style.h"

#include <cmath>

#include "shell/shell_data.h"
#include "ui/painter.h"
#include "ui/theme.h"

namespace cutefish::shell::panel {

static ui::Color rgba(double red, double green, double blue, double alpha)
{
    return {uint8_t(std::lround(red * 255)), uint8_t(std::lround(green * 255)),
            uint8_t(std::lround(blue * 255)), uint8_t(std::lround(alpha * 255))};
}

bool dark()
{
    return ui::Theme::current().darkMode;
}

ui::Color tileColor()
{
    // Floating Liquid Glass module body, letting desktop color refract through.
    return dark() ? rgba(0.08, 0.10, 0.14, 0.42) : rgba(1, 1, 1, 0.50);
}

ui::Color tileInkColor()
{
    return ui::Theme::current().secondBackground;
}

ui::Color secondaryTextColor()
{
    return dark() ? rgba(1, 1, 1, 0.62) : ui::Theme::current().disabledText;
}

render::GlassParams panelGlass()
{
    return dark() ? popupGlass(0.10, 0.10, 0.12, 0.55, nexiloop::Surface::ControlCenter)
                  : popupGlass(1, 1, 1, 0.6, nexiloop::Surface::ControlCenter);
}

render::GlassParams modulesPanelGlass()
{
    render::GlassParams glass = panelGlass();
    // Shaped multi-capsule Control Center lets each tile draw its own lens rim,
    // keeping wallpaper completely crisp in the gutters between capsules.
    glass.rim = 0;
    glass.displacement = 0;
    glass.specularIntensity = 0;
    glass.sheen = 0;
    glass.tintAlpha = dark() ? 0.12f : 0.16f;
    return glass;
}

ui::Color statusSurfaceColor()
{
    return dark() ? ui::Color::rgb(0x242529) : ui::Color::rgb(0xFAFAFC);
}

ui::Color textColor(double opacity)
{
    const ui::Color text = ui::Theme::current().text;
    return text.withAlpha(text.a / 255.0 * opacity);
}

static double srgbToLinear(double value)
{
    return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
}

double relativeLuminance(double red, double green, double blue)
{
    return 0.2126 * srgbToLinear(red / 255.0) + 0.7152 * srgbToLinear(green / 255.0)
            + 0.0722 * srgbToLinear(blue / 255.0);
}

bool prefersWhite(double luminance)
{
    return 1.05 / (luminance + 0.05) >= 3.0;
}

bool isDark(ui::Color background)
{
    return prefersWhite(relativeLuminance(background.r, background.g, background.b));
}

ui::Color on(ui::Color background, double alpha)
{
    return isDark(background) ? rgba(1, 1, 1, alpha) : rgba(0, 0, 0, alpha);
}

ui::Color shade(ui::Color base, double amount)
{
    const double target = isDark(base) ? 1.0 : 0.0;
    const auto towards = [amount, target](uint8_t channel) {
        const double value = channel / 255.0;
        return uint8_t(std::lround((value + (target - value) * amount) * 255));
    };
    return {towards(base.r), towards(base.g), towards(base.b), base.a};
}

ui::RectF parityPlate(const ui::RectF &slot, double glyph, double scale)
{
    const int slotPixels = int(std::lround(slot.width * scale));
    const int pixels = slotPixels - ((slotPixels - int(std::lround(glyph * scale))) % 2);
    const double size = pixels / scale;
    return {slot.x + (slot.width - size) / 2, slot.y + (slot.height - size) / 2, size, size};
}

void paintGlassModule(ui::Painter &painter, const ui::RectF &rect, double radius,
                      bool active, std::optional<ui::Color> activeTint)
{
    const double r = std::min(radius, std::min(rect.width, rect.height) / 2);
    painter.drawOuterShadow(rect, r, ui::Corners::Continuous, kTileShadowSigma,
                            dark() ? rgba(0, 0, 0, 0.28) : rgba(0, 0, 0, 0.10), {0, kTileShadowOffset});
    const ui::Color base = activeTint.value_or(tileColor());
    const ui::LinearGradient body = ui::LinearGradient::vertical(
            rect,
            dark() ? shade(base, active ? 0.12 : 0.08) : shade(base, 0.12),
            base);
    painter.fillRoundedRect(rect, r, body, ui::Corners::Continuous);

    const ui::Color rim = dark()
            ? rgba(1, 1, 1, active ? 0.40 : 0.28)
            : rgba(1, 1, 1, active ? 0.72 : 0.62);
    const int rimPx = std::max(1, int(std::lround(1.25 * painter.scale())));
    painter.strokeRoundedRect(rect, r, rim, rimPx, ui::Corners::Continuous);
}

void paintTile(ui::Painter &painter, const ui::RectF &rect)
{
    paintGlassModule(painter, rect, kTileRadius);
}

std::string artwork(std::string_view name, bool white)
{
    return shellDataFile(std::string("controlcenter/") + (white ? "dark/" : "light/") + std::string(name)
                         + ".svg");
}

std::string artwork(std::string_view name)
{
    return shellDataFile(std::string("controlcenter/") + std::string(name) + ".svg");
}

double cubicBezier(double x1, double y1, double x2, double y2, double t)
{
    const auto sample = [](double a, double b, double s) {
        return 3 * a * s * (1 - s) * (1 - s) + 3 * b * s * s * (1 - s) + s * s * s;
    };
    double low = 0;
    double high = 1;
    double s = t;
    for (int i = 0; i < 40; ++i) {
        const double x = sample(x1, x2, s);
        if (std::abs(x - t) < 1e-7)
            break;
        if (x < t)
            low = s;
        else
            high = s;
        s = (low + high) / 2;
    }
    return sample(y1, y2, s);
}

double glide(double t)
{
    return cubicBezier(0.25, 1, 0.5, 1, t);
}

} // namespace cutefish::shell::panel
