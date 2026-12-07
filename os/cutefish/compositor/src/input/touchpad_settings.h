// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#pragma once

#include <memory>
#include <string>

#include "base/settings.h"
#include "base/signal.h"
#include "input/gesture_options.h"

namespace cutefish::input {

class DBusExport;

// Exported as org.cutefish.Touchpad1.
class TouchpadSettings
{
public:
    // libinput scrolls about 10.5 units per millimetre; the default half puts content under the
    // fingers on a 150% panel.
    static constexpr double kDefaultScrollSpeed = 0.5;
    static constexpr double kMinimumScrollSpeed = 0.1;
    static constexpr double kMaximumScrollSpeed = 2.0;

    explicit TouchpadSettings(const std::string &settingsFile = {});
    ~TouchpadSettings();
    bool registerService();

    bool available() const { return m_available; }

    bool enabled() const { return m_enabled; }

    bool disableWithMouse() const { return m_disableWithMouse; }

    bool disableWhileTyping() const { return m_disableWhileTyping; }

    bool tapToClick() const { return m_tapToClick; }

    bool tapDragging() const { return m_tapDragging; }

    bool naturalScroll() const { return m_naturalScroll; }

    bool scrollInertia() const { return m_scrollInertia; }

    bool desktopSwipe() const { return m_desktopSwipe; }

    bool missionControl() const { return m_missionControl; }

    bool appExpose() const { return m_appExpose; }

    bool launchpadPinch() const { return m_launchpadPinch; }

    bool showDesktopSpread() const { return m_showDesktopSpread; }

    bool notificationEdgeSwipe() const { return m_notificationEdgeSwipe; }

    bool threeFingerDrag() const { return m_threeFingerDrag; }

    // 0 lets three or four fingers swipe; 3 or 4 take exactly that many.
    int swipeFingers() const { return m_swipeFingers; }

    // Whether three-finger drag can work on this pad.
    bool threeFingerDragAvailable() const { return m_threeFingerDragAvailable; }

    GestureOptions gestureOptions() const;

    double pointerAcceleration() const { return m_pointerAcceleration; }

    double scrollSpeed() const { return m_scrollSpeed; }

    // A touchpad offers both two-finger press and bottom-right corner press.
    bool secondaryClickConfigurable() const { return m_secondaryClickConfigurable; }

    bool twoFingerSecondaryClick() const { return m_twoFingerSecondaryClick; }

    void setAvailable(bool available);
    void setSecondaryClickConfigurable(bool configurable);

    void setEnabled(bool enabled);
    void setDisableWithMouse(bool enabled);
    void setDisableWhileTyping(bool enabled);
    void setTapToClick(bool enabled);
    void setTapDragging(bool enabled);
    void setNaturalScroll(bool enabled);
    void setPointerAcceleration(double value);
    void setScrollSpeed(double value);
    void setTwoFingerSecondaryClick(bool enabled);
    void setScrollInertia(bool enabled);
    void setDesktopSwipe(bool enabled);
    void setMissionControl(bool enabled);
    void setAppExpose(bool enabled);
    void setLaunchpadPinch(bool enabled);
    void setShowDesktopSpread(bool enabled);
    void setNotificationEdgeSwipe(bool enabled);
    void setThreeFingerDrag(bool enabled);
    void setSwipeFingers(int fingers);
    void setThreeFingerDragAvailable(bool available);

    base::Signal<> availableChanged;
    base::Signal<> enabledChanged;
    base::Signal<> disableWithMouseChanged;
    base::Signal<> disableWhileTypingChanged;
    base::Signal<> tapToClickChanged;
    base::Signal<> tapDraggingChanged;
    base::Signal<> naturalScrollChanged;
    base::Signal<> pointerAccelerationChanged;
    base::Signal<> scrollSpeedChanged;
    base::Signal<> secondaryClickConfigurableChanged;
    base::Signal<> twoFingerSecondaryClickChanged;
    base::Signal<> scrollInertiaChanged;
    base::Signal<> desktopSwipeChanged;
    base::Signal<> missionControlChanged;
    base::Signal<> appExposeChanged;
    base::Signal<> launchpadPinchChanged;
    base::Signal<> showDesktopSpreadChanged;
    base::Signal<> notificationEdgeSwipeChanged;
    base::Signal<> threeFingerDragChanged;
    base::Signal<> swipeFingersChanged;
    base::Signal<> threeFingerDragAvailableChanged;
    base::Signal<> settingsChanged;

private:
    template<typename T>
    void save(const std::string &key, T value);
    void notify(const base::Signal<> &signal, const char *member);

    base::Settings m_settings;
    bool m_available = false;
    bool m_enabled = true;
    bool m_disableWithMouse = false;
    bool m_disableWhileTyping = true;
    bool m_tapToClick = false;
    bool m_tapDragging = false;
    bool m_naturalScroll = true;
    double m_pointerAcceleration = 0;
    double m_scrollSpeed = kDefaultScrollSpeed;
    bool m_secondaryClickConfigurable = false;
    bool m_twoFingerSecondaryClick = true;
    bool m_scrollInertia = true;
    bool m_desktopSwipe = true;
    bool m_missionControl = true;
    bool m_appExpose = true;
    bool m_launchpadPinch = true;
    bool m_showDesktopSpread = true;
    bool m_notificationEdgeSwipe = true;
    bool m_threeFingerDrag = false;
    int m_swipeFingers = 0;
    bool m_threeFingerDragAvailable = false;
    std::unique_ptr<DBusExport> m_object;
};

} // namespace cutefish::input
