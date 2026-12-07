// Copyright 2026 nexiloopOS
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_INPUT_GESTURE_OPTIONS_H_
#define CUTEFISH_INPUT_GESTURE_OPTIONS_H_

#include <cstdint>

namespace cutefish::input {

// Which trackpad gestures the compositor itself takes. The rest, and every gesture of fewer
// fingers, go to the client under the pointer. Exported with the touchpad settings.
struct GestureOptions {
    // Scrolling coasts on after the fingers lift, for clients that do not fling themselves.
    bool scrollInertia = true;
    // Swipe left or right between desktops.
    bool desktopSwipe = true;
    // Swipe up for the overview (Mission Control).
    bool missionControl = true;
    // Swipe down for the windows of the app in front (App Exposé).
    bool appExpose = true;
    // Pinch thumb and three fingers together for Launchpad.
    bool launchpadPinch = true;
    // Spread thumb and three fingers to show the desktop.
    bool showDesktopSpread = true;
    // Swipe left from the right edge with two fingers for Notification Center.
    bool notificationEdgeSwipe = true;
    // 0: three or four fingers, 3 or 4: exactly that many.
    int swipeFingers = 0;
    // Three fingers move a window or selection (libinput then takes the three-finger swipe).
    bool threeFingerDrag = false;

    // Whether a swipe of `fingers` is the compositor's.
    constexpr bool takesSwipe(uint32_t fingers) const
    {
        if (fingers == 3 && threeFingerDrag)
            return false;
        if (swipeFingers == 3 || swipeFingers == 4)
            return fingers == uint32_t(swipeFingers);
        return fingers == 3 || fingers == 4;
    }

    // A pinch with a thumb and three fingers is four contacts; three are accepted too, for pads
    // that cannot tell a thumb from a finger.
    static constexpr bool takesPinch(uint32_t fingers) { return fingers == 3 || fingers == 4; }

    bool operator==(const GestureOptions &) const = default;
};

} // namespace cutefish::input

#endif // CUTEFISH_INPUT_GESTURE_OPTIONS_H_
