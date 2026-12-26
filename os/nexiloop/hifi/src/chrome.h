// Hi-Fi: what its own chrome is drawn with: the palette of the chosen theme and accent, the
// metrics of the chosen density, and text (the toolkit's Painter draws no text itself).
#pragma once
#include <string>

#include "config.h"
#include "ui/geometry.h"
#include "ui/painter.h"

namespace hifi {

struct Palette
{
    bool dark = false;
    cutefish::ui::Color window, sidebar, card, cardHover, line, text, dim, accent, onAccent, danger, good, warn;
};

struct Metrics
{
    double row = 34;      // a tab row
    double gap = 4;
    double font = 10;     // points
    double small = 8.5;
    double sidebar = 232;
};

Palette paletteFor(const Settings& settings);
Metrics metricsFor(const Settings& settings);
cutefish::ui::Color spaceColor(const std::string& name);

enum class Align { Left, Center, Right };
// One line, elided with … when wider than the rectangle, centred vertically in it.
// Returns the width drawn.
double drawText(cutefish::ui::Painter& painter, const std::string& text, const cutefish::ui::RectF& rect,
                double points, cutefish::ui::Color color, bool bold = false, Align align = Align::Left);
// Wrapped to the rectangle's width, at most `maxLines`; returns the height used.
double drawParagraph(cutefish::ui::Painter& painter, const std::string& text, const cutefish::ui::RectF& rect,
                     double points, cutefish::ui::Color color, bool bold = false, int maxLines = 100);
double paragraphHeight(const std::string& text, double width, double points, bool bold = false, int maxLines = 100);
double textWidth(const std::string& text, double points, bool bold = false);

} // namespace hifi

namespace hifi {
// Hi-Fi's own glyphs, drawn as strokes in the rectangle:
// sparkle | star | star-filled | clock | gear | bookmarks | back | forward | reload | plus | shield
void drawIcon(cutefish::ui::Painter& painter, const std::string& name, const cutefish::ui::RectF& rect,
              cutefish::ui::Color color);
// A faint dither over the rectangle.
void drawGrain(cutefish::ui::Painter& painter, const cutefish::ui::RectF& rect, bool dark);
} // namespace hifi
