// SPDX-License-Identifier: BSD-3-Clause
// nexiloop: a file's colour tags drawn as Finder's overlapping dots.
#pragma once

#include "core/tags.h"

#include "ui/painter.h"

#include <string>
#include <vector>

namespace fm {

// Width the dots of `count` tags take at diameter d.
inline double tagDotsWidth(size_t count, double d)
{
    return count == 0 ? 0 : d + double(count - 1) * d * 0.55;
}

// Dots from x (left edge), centred on cy; each later dot sits over the one before,
// with a ring in the background colour so they read apart.
inline void paintTagDots(ui::Painter& painter, const std::vector<std::string>& tags, double x, double cy, double d,
                         ui::Color ring)
{
    for (size_t i = 0; i < tags.size(); ++i) {
        const tags::TagColor c = tags::colorOf(tags[i]);
        const double left = x + double(i) * d * 0.55;
        painter.drawRoundedRect({left, cy - d / 2, d, d}, {d / 2, 0, ui::Corners::Circular},
                                ui::Color {c.r, c.g, c.b, 255}, 1.2, ring);
    }
}

} // namespace fm
