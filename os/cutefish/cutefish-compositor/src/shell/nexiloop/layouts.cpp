// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "shell/nexiloop/layouts.h"

#include <cmath>

#include "wm/window.h"
#include "wm/window_manager.h"
#include "wm/window_state.h"

namespace cutefish::shell::layouts {

const std::vector<Entry> &entries()
{
    static const std::vector<Entry> list = {
        {Layout::LeftHalf, "Left Half"},
        {Layout::RightHalf, "Right Half"},
        {Layout::Fill, "Fill"},
        {Layout::Centre, "Centre"},
        {Layout::LeftThird, "Left Third"},
        {Layout::MiddleThird, "Middle Third"},
        {Layout::RightThird, "Right Third"},
        {Layout::LeftTwoThirds, "Left Two Thirds"},
        {Layout::RightTwoThirds, "Right Two Thirds"},
        {Layout::TopLeft, "Top Left Quarter"},
        {Layout::TopRight, "Top Right Quarter"},
        {Layout::BottomLeft, "Bottom Left Quarter"},
        {Layout::BottomRight, "Bottom Right Quarter"},
    };
    return list;
}

base::Rect bounds(Layout layout, const base::Rect &area, int gap)
{
    const double x = area.x() + gap, y = area.y() + gap;
    const double w = area.width() - 2 * gap, h = area.height() - 2 * gap;
    const auto rect = [&](double fx, double fy, double fw, double fh) {
        // Fractions of the area; inner edges leave half a gap on each side.
        const double left = x + fx * w + (fx > 0 ? gap / 2.0 : 0);
        const double top = y + fy * h + (fy > 0 ? gap / 2.0 : 0);
        const double right = x + (fx + fw) * w - (fx + fw < 1 ? gap / 2.0 : 0);
        const double bottom = y + (fy + fh) * h - (fy + fh < 1 ? gap / 2.0 : 0);
        return base::Rect(int(std::lround(left)), int(std::lround(top)), int(std::lround(right - left)),
                          int(std::lround(bottom - top)));
    };
    switch (layout) {
    case Layout::LeftHalf:
        return rect(0, 0, 0.5, 1);
    case Layout::RightHalf:
        return rect(0.5, 0, 0.5, 1);
    case Layout::Fill:
        return rect(0, 0, 1, 1);
    case Layout::Centre:
        return rect(0.15, 0.1, 0.7, 0.8);
    case Layout::LeftThird:
        return rect(0, 0, 1.0 / 3, 1);
    case Layout::MiddleThird:
        return rect(1.0 / 3, 0, 1.0 / 3, 1);
    case Layout::RightThird:
        return rect(2.0 / 3, 0, 1.0 / 3, 1);
    case Layout::LeftTwoThirds:
        return rect(0, 0, 2.0 / 3, 1);
    case Layout::RightTwoThirds:
        return rect(1.0 / 3, 0, 2.0 / 3, 1);
    case Layout::TopLeft:
        return rect(0, 0, 0.5, 0.5);
    case Layout::TopRight:
        return rect(0.5, 0, 0.5, 0.5);
    case Layout::BottomLeft:
        return rect(0, 0.5, 0.5, 0.5);
    case Layout::BottomRight:
        return rect(0.5, 0.5, 0.5, 0.5);
    }
    return area;
}

wm::Window *activeWindow(const wm::WindowManager *manager)
{
    if (!manager)
        return nullptr;
    for (wm::Window *window : manager->windows()) {
        if (window->isActive() && window->role() == wm::WindowRole::Normal)
            return window;
    }
    return nullptr;
}

void apply(wm::Window *window, Layout layout, const base::Rect &workArea)
{
    if (!window)
        return;
    switch (layout) {
    case Layout::LeftHalf:
        window->snapPrimary();
        return;
    case Layout::RightHalf:
        window->snapSecondary();
        return;
    case Layout::Fill:
        window->maximize();
        return;
    default:
        break;
    }
    if (window->state()->isMaximized() || window->state()->isSnapped())
        window->restore();
    window->requestBounds(bounds(layout, workArea));
}

} // namespace cutefish::shell::layouts
