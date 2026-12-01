// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#ifndef CUTEFISH_SHELL_NEXILOOP_LAYOUTS_H_
#define CUTEFISH_SHELL_NEXILOOP_LAYOUTS_H_

#include <string>
#include <vector>

#include "base/geometry.h"

namespace cutefish::wm {
class Window;
class WindowManager;
}

// nexiloop's Snap Layouts: the active window moved to a part of the screen.
// Halves and Fill use Cutefish's own snapped and maximized states, so its
// drag-to-restore and edge snapping keep working; the rest are plain bounds.
namespace cutefish::shell::layouts {

enum class Layout {
    LeftHalf,
    RightHalf,
    Fill,
    Centre,
    LeftThird,
    MiddleThird,
    RightThird,
    LeftTwoThirds,
    RightTwoThirds,
    TopLeft,
    TopRight,
    BottomLeft,
    BottomRight,
};

struct Entry
{
    Layout layout;
    const char *title;   // untranslated; the menu translates it
};

const std::vector<Entry> &entries();
// The bounds `layout` gives inside `workArea`, with `gap` logical pixels
// around and between windows.
base::Rect bounds(Layout layout, const base::Rect &workArea, int gap = 8);
wm::Window *activeWindow(const wm::WindowManager *manager);
void apply(wm::Window *window, Layout layout, const base::Rect &workArea);

} // namespace cutefish::shell::layouts

#endif // CUTEFISH_SHELL_NEXILOOP_LAYOUTS_H_
