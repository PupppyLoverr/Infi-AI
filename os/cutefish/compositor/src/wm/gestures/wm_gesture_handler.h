// Copyright 2013 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE.chromium file.
//
// Upstream: chromium/src/ash/wm/gestures/wm_gesture_handler.h
// Revision: 8abbac30b9cf2fe976422c58c000c94685648b65
//
// nexiloopOS: Mac-style trackpad gestures on top of the upstream desk and overview swipes.

#ifndef CUTEFISH_WM_GESTURES_WM_GESTURE_HANDLER_H_
#define CUTEFISH_WM_GESTURES_WM_GESTURE_HANDLER_H_

#include <functional>

#include "input/gesture_filter.h"
#include "input/gesture_options.h"

namespace cutefish::wm {

class DesksController;
class OverviewController;
class ShowDesktopController;

// What the trackpad does, by the number of fingers:
//   three or four, left/right: switch desktops, the desktops following the fingers 1:1;
//   three or four, up: the overview (Mission Control); down: the windows of the front app;
//   thumb and three fingers, pinch in: Launchpad; spread: show the desktop.
// Two fingers, and a pinch of two, are the client's. Which of these are on is the user's choice
// (input::GestureOptions); three-finger drag takes the three-finger swipe away in libinput.
class WmGestureHandler : public input::GestureFilter
{
public:
    static constexpr uint32_t kDeskSwitchFingers = 3;
    // nexiloop: four fingers too, as Windows trackpads do (macOS uses three, or four with
    // three-finger drag on), so both habits switch desktops and open the overview.
    static constexpr uint32_t kDeskSwitchFingersAlt = 4;

    static constexpr double kContinuousGestureMoveThresholdMm = 2;

    static constexpr double kCatchUpTravelRatio = 2;

    static constexpr double kSwipeLengthPerDeskMm = 80;

    static constexpr double kOverviewSwipeLengthMm = 50;

    // The pinch scale at which Launchpad opens, and the desktop shows.
    static constexpr double kPinchInScale = 0.8;
    static constexpr double kSpreadScale = 1.25;

    // libinput's unaccelerated touchpad unit is a thousandth of an inch scaled by 0.9 * 0.2968.
    static constexpr double kMmPerUnacceleratedUnit = 25.4 / 1000 / (0.9 * 0.2968);

    // Where the gestures go besides the desktops and overview. Each may be empty: that gesture
    // then does nothing.
    struct Actions {
        std::function<void()> toggleLaunchpad;
        std::function<bool()> launchpadVisible;
        std::function<void()> hideLaunchpad;
    };

    // An empty `dragging` means never. Without `overview`, vertical swipes do nothing.
    explicit WmGestureHandler(DesksController *desks, std::function<bool()> dragging = {},
                              OverviewController *overview = nullptr);

    // Runs before the swipe moves anything, so its first frame does not meet an idle GPU.
    void setWarmUp(std::function<void()> warmUp) { m_warmUp = std::move(warmUp); }

    void setShowDesktop(ShowDesktopController *showDesktop) { m_showDesktop = showDesktop; }
    void setActions(Actions actions) { m_actions = std::move(actions); }
    // Read at the start of every gesture; the defaults when unset.
    void setOptions(std::function<input::GestureOptions()> options)
    {
        m_options = std::move(options);
    }

    bool claimGesture(input::Timestamp timestamp, input::GestureType type,
                      uint32_t fingers) override;
    void onGestureUpdate(input::Timestamp timestamp, const input::GestureUpdate &update) override;
    void onGestureEnd(input::Timestamp timestamp, bool cancelled) override;

private:
    double catchUp(double delta);
    void updatePinch(const input::GestureUpdate &update);

    struct ScrollData {
        // In millimetres.
        double scrollX = 0;
        double scrollY = 0;
        bool horizontalContinuousGestureStarted = false;
        bool verticalContinuousGestureStarted = false;
        // The vertical swipe is App Exposé, which spreads on a swipe down.
        bool appExpose = false;
        double owed = 0;
        double owedTravel = 0;
        double timeMs = 0;
        bool ignored = false;
    };

    DesksController *m_desks = nullptr;
    std::function<bool()> m_dragging;
    OverviewController *m_overview = nullptr;
    ShowDesktopController *m_showDesktop = nullptr;
    std::function<void()> m_warmUp;
    std::function<input::GestureOptions()> m_options;
    Actions m_actions;
    input::GestureOptions m_current;
    input::GestureType m_type = input::GestureType::Swipe;
    // A pinch acts once.
    bool m_pinchFired = false;
    ScrollData m_scroll;
};

} // namespace cutefish::wm

#endif // CUTEFISH_WM_GESTURES_WM_GESTURE_HANDLER_H_
