// Hi-Fi: drawing helpers for the browser's own views (sidebar, command bar, cards): text from a
// small cache of laid-out labels, Solar icons, and the palette taken from Settings.
#pragma once
#include <string>

#include "ui/geometry.h"
#include "ui/image.h"
#include "ui/painter.h"

namespace hifi::draw {

using cutefish::ui::Color;
using cutefish::ui::Painter;
using cutefish::ui::RectF;

enum class Align { Left, Center, Right };

struct Palette
{
    bool dark = false;
    Color window, sidebar, card, text, sub, line, hover, selected, accent, accentText, danger, shadow;
    double row = 32;      // a sidebar row
    double font = 13;     // the base type size
    std::string family = "Inter";
    bool dither = false;
    int grain = 0;        // percent
};

// From Settings (theme, accent, density, font, font_size, dither, grain) and the desktop's theme.
Palette palette();
// Refreshed when Settings change.
void setPalette(const Palette& p);
const Palette& current();

Color tint(const std::string& name);
Color mix(Color a, Color b, double t);

double text(Painter& p, const std::string& s, const RectF& box, double size, int weight, Color color,
            Align align = Align::Left);
double textWidth(const std::string& s, double size, int weight);
// A Solar icon by name ("pin-linear"); a small dot when the icon is not installed.
void icon(Painter& p, const std::string& name, const RectF& box, Color color);
bool hasIcon(const std::string& name);
// The first letter of the site in a rounded square of its own colour: a favicon without fetching one.
void siteBadge(Painter& p, const std::string& url, const RectF& box, double radius = 5);
// Ordered dither and grain over `box` (Appearance settings).
void texture(Painter& p, const RectF& box);
void releaseText();

} // namespace hifi::draw
