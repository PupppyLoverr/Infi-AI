// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_WM_WINDOW_DROP_TARGET_H_
#define CUTEFISH_WM_WINDOW_DROP_TARGET_H_

#include "base/geometry.h"

namespace cutefish::wm {

class Window;

// nexiloop: something outside the window manager that a window can be dropped on
// while its title bar is dragged (the notch's desktop shelf). Locations are in
// output coordinates, as the drag's.
class WindowDropTarget
{
public:
    virtual ~WindowDropTarget() = default;

    // On each move of a window drag. True while the pointer is over the target: the
    // drag then neither snaps nor maximizes at the top edge.
    virtual bool windowDragMoved(Window *window, const base::PointF &location) = 0;
    // On release. True takes the drop: the window goes back to where the drag began
    // and the target acts on it once the drag is over (from the main loop, never
    // from inside this call).
    virtual bool windowDropped(Window *window, const base::PointF &location) = 0;
    // The drag ended any other way (Escape, the window went away), or after a drop.
    virtual void windowDragEnded() = 0;
};

} // namespace cutefish::wm

#endif // CUTEFISH_WM_WINDOW_DROP_TARGET_H_
