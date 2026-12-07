// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "input/touchpad_settings.h"
#include "core/logging.h"

#include <algorithm>
#include <cmath>

#include "core/preferences.h"
#include "input/dbus_export.h"

namespace cutefish::input {

static constexpr auto service = "org.cutefish.Touchpad1";
static constexpr auto path = "/org/cutefish/Touchpad1";
static constexpr auto group = "Touchpad/";

TouchpadSettings::TouchpadSettings(const std::string &settingsFile)
    : m_settings(settingsFile.empty() ? preferencesFile("compositor") : settingsFile)
{
    const auto flag = [this](const char *key, bool fallback) {
        return m_settings.boolValue(group + std::string(key), fallback);
    };
    m_enabled = flag("enabled", m_enabled);
    m_disableWithMouse = flag("disableWithMouse", m_disableWithMouse);
    m_disableWhileTyping = flag("disableWhileTyping", m_disableWhileTyping);
    m_tapToClick = flag("tapToClick", m_tapToClick);
    m_tapDragging = flag("tapDragging", m_tapDragging);
    m_naturalScroll = flag("naturalScroll", m_naturalScroll);
    m_twoFingerSecondaryClick = flag("twoFingerSecondaryClick", m_twoFingerSecondaryClick);
    m_scrollInertia = flag("scrollInertia", m_scrollInertia);
    m_desktopSwipe = flag("desktopSwipe", m_desktopSwipe);
    m_missionControl = flag("missionControl", m_missionControl);
    m_appExpose = flag("appExpose", m_appExpose);
    m_launchpadPinch = flag("launchpadPinch", m_launchpadPinch);
    m_showDesktopSpread = flag("showDesktopSpread", m_showDesktopSpread);
    m_notificationEdgeSwipe = flag("notificationEdgeSwipe", m_notificationEdgeSwipe);
    m_threeFingerDrag = flag("threeFingerDrag", m_threeFingerDrag);
    const int64_t fingers = m_settings.intValue("Touchpad/swipeFingers", 0);
    m_swipeFingers = (fingers == 3 || fingers == 4) ? int(fingers) : 0;
    const double speed = m_settings.doubleValue("Touchpad/pointerAcceleration", NAN);
    if (std::isfinite(speed))
        m_pointerAcceleration = std::clamp(speed, -1.0, 1.0);
    const double scroll = m_settings.doubleValue("Touchpad/scrollSpeed", kDefaultScrollSpeed);
    if (std::isfinite(scroll))
        m_scrollSpeed = std::clamp(scroll, kMinimumScrollSpeed, kMaximumScrollSpeed);
}

TouchpadSettings::~TouchpadSettings() = default;

bool TouchpadSettings::registerService()
{
    if (m_object)
        return true;
    auto exported = DBusExport::create(service, path, service);
    if (!exported) {
        CF_WARNING(cfInput) << "Cannot export touchpad settings: no session bus";
        return false;
    }
    base::dbus::Object &object = exported->object();
    object.addProperty("available", [this] { return m_available; });
    object.addProperty("enabled", [this] { return m_enabled; });
    object.addProperty("disableWithMouse", [this] { return m_disableWithMouse; });
    object.addProperty("disableWhileTyping", [this] { return m_disableWhileTyping; });
    object.addProperty("tapToClick", [this] { return m_tapToClick; });
    object.addProperty("tapDragging", [this] { return m_tapDragging; });
    object.addProperty("naturalScroll", [this] { return m_naturalScroll; });
    object.addProperty("pointerAcceleration", [this] { return m_pointerAcceleration; });
    object.addProperty("scrollSpeed", [this] { return m_scrollSpeed; });
    object.addProperty("secondaryClickConfigurable",
                       [this] { return m_secondaryClickConfigurable; });
    object.addProperty("twoFingerSecondaryClick", [this] { return m_twoFingerSecondaryClick; });
    object.addProperty("scrollInertia", [this] { return m_scrollInertia; });
    object.addProperty("desktopSwipe", [this] { return m_desktopSwipe; });
    object.addProperty("missionControl", [this] { return m_missionControl; });
    object.addProperty("appExpose", [this] { return m_appExpose; });
    object.addProperty("launchpadPinch", [this] { return m_launchpadPinch; });
    object.addProperty("showDesktopSpread", [this] { return m_showDesktopSpread; });
    object.addProperty("notificationEdgeSwipe", [this] { return m_notificationEdgeSwipe; });
    object.addProperty("threeFingerDrag", [this] { return m_threeFingerDrag; });
    object.addProperty("swipeFingers", [this] { return int32_t(m_swipeFingers); });
    object.addProperty("threeFingerDragAvailable", [this] { return m_threeFingerDragAvailable; });
    object.addMethod("setEnabled", [this](bool enabled) { setEnabled(enabled); },
                     base::dbus::ArgumentNames{{"enabled"}, {}});
    object.addMethod("setDisableWithMouse", [this](bool enabled) { setDisableWithMouse(enabled); },
                     base::dbus::ArgumentNames{{"enabled"}, {}});
    object.addMethod("setDisableWhileTyping",
                     [this](bool enabled) { setDisableWhileTyping(enabled); },
                     base::dbus::ArgumentNames{{"enabled"}, {}});
    object.addMethod("setTapToClick", [this](bool enabled) { setTapToClick(enabled); },
                     base::dbus::ArgumentNames{{"enabled"}, {}});
    object.addMethod("setTapDragging", [this](bool enabled) { setTapDragging(enabled); },
                     base::dbus::ArgumentNames{{"enabled"}, {}});
    object.addMethod("setNaturalScroll", [this](bool enabled) { setNaturalScroll(enabled); },
                     base::dbus::ArgumentNames{{"enabled"}, {}});
    object.addMethod("setPointerAcceleration",
                     [this](double value) { setPointerAcceleration(value); },
                     base::dbus::ArgumentNames{{"value"}, {}});
    object.addMethod("setScrollSpeed", [this](double value) { setScrollSpeed(value); },
                     base::dbus::ArgumentNames{{"value"}, {}});
    object.addMethod("setTwoFingerSecondaryClick",
                     [this](bool enabled) { setTwoFingerSecondaryClick(enabled); },
                     base::dbus::ArgumentNames{{"enabled"}, {}});
    object.addMethod("setScrollInertia", [this](bool enabled) { setScrollInertia(enabled); },
                     base::dbus::ArgumentNames{{"enabled"}, {}});
    object.addMethod("setDesktopSwipe", [this](bool enabled) { setDesktopSwipe(enabled); },
                     base::dbus::ArgumentNames{{"enabled"}, {}});
    object.addMethod("setMissionControl", [this](bool enabled) { setMissionControl(enabled); },
                     base::dbus::ArgumentNames{{"enabled"}, {}});
    object.addMethod("setAppExpose", [this](bool enabled) { setAppExpose(enabled); },
                     base::dbus::ArgumentNames{{"enabled"}, {}});
    object.addMethod("setLaunchpadPinch", [this](bool enabled) { setLaunchpadPinch(enabled); },
                     base::dbus::ArgumentNames{{"enabled"}, {}});
    object.addMethod("setShowDesktopSpread", [this](bool enabled) { setShowDesktopSpread(enabled); },
                     base::dbus::ArgumentNames{{"enabled"}, {}});
    object.addMethod("setNotificationEdgeSwipe", [this](bool enabled) { setNotificationEdgeSwipe(enabled); },
                     base::dbus::ArgumentNames{{"enabled"}, {}});
    object.addMethod("setThreeFingerDrag", [this](bool enabled) { setThreeFingerDrag(enabled); },
                     base::dbus::ArgumentNames{{"enabled"}, {}});
    object.addMethod("setSwipeFingers", [this](int32_t fingers) { setSwipeFingers(fingers); },
                     base::dbus::ArgumentNames{{"fingers"}, {}});
    for (const char *member :
         {"availableChanged", "enabledChanged", "disableWithMouseChanged",
          "disableWhileTypingChanged", "tapToClickChanged", "tapDraggingChanged",
          "naturalScrollChanged", "pointerAccelerationChanged", "scrollSpeedChanged",
          "secondaryClickConfigurableChanged", "twoFingerSecondaryClickChanged",
          "settingsChanged", "scrollInertiaChanged", "desktopSwipeChanged", "missionControlChanged", "appExposeChanged", "launchpadPinchChanged", "showDesktopSpreadChanged", "notificationEdgeSwipeChanged", "threeFingerDragChanged", "swipeFingersChanged", "threeFingerDragAvailableChanged"})
        object.addSignal(member, "");
    if (!exported->publish("touchpad settings"))
        return false;
    m_object = std::move(exported);
    return true;
}

template<typename T>
void TouchpadSettings::save(const std::string &key, T value)
{
    m_settings.setValue(group + key, value);
    if (!m_settings.sync())
        CF_WARNING(cfInput) << "Cannot persist touchpad settings to" << m_settings.path();
    notify(settingsChanged, "settingsChanged");
}

void TouchpadSettings::notify(const base::Signal<> &signal, const char *member)
{
    signal();
    if (m_object)
        m_object->emitSignal(member);
}

void TouchpadSettings::setAvailable(bool available)
{
    if (m_available == available)
        return;
    m_available = available;
    notify(availableChanged, "availableChanged");
}

void TouchpadSettings::setSecondaryClickConfigurable(bool configurable)
{
    if (m_secondaryClickConfigurable == configurable)
        return;
    m_secondaryClickConfigurable = configurable;
    notify(secondaryClickConfigurableChanged, "secondaryClickConfigurableChanged");
}

void TouchpadSettings::setEnabled(bool enabled)
{
    if (m_enabled == enabled)
        return;
    m_enabled = enabled;
    save("enabled", enabled);
    notify(enabledChanged, "enabledChanged");
}

void TouchpadSettings::setDisableWithMouse(bool enabled)
{
    if (m_disableWithMouse == enabled)
        return;
    m_disableWithMouse = enabled;
    save("disableWithMouse", enabled);
    notify(disableWithMouseChanged, "disableWithMouseChanged");
}

void TouchpadSettings::setDisableWhileTyping(bool enabled)
{
    if (m_disableWhileTyping == enabled)
        return;
    m_disableWhileTyping = enabled;
    save("disableWhileTyping", enabled);
    notify(disableWhileTypingChanged, "disableWhileTypingChanged");
}

void TouchpadSettings::setTapToClick(bool enabled)
{
    if (m_tapToClick == enabled)
        return;
    m_tapToClick = enabled;
    save("tapToClick", enabled);
    notify(tapToClickChanged, "tapToClickChanged");
}

void TouchpadSettings::setTapDragging(bool enabled)
{
    if (m_tapDragging == enabled)
        return;
    m_tapDragging = enabled;
    save("tapDragging", enabled);
    notify(tapDraggingChanged, "tapDraggingChanged");
}

void TouchpadSettings::setNaturalScroll(bool enabled)
{
    if (m_naturalScroll == enabled)
        return;
    m_naturalScroll = enabled;
    save("naturalScroll", enabled);
    notify(naturalScrollChanged, "naturalScrollChanged");
}

void TouchpadSettings::setPointerAcceleration(double value)
{
    if (!std::isfinite(value))
        return;
    value = std::clamp(value, -1.0, 1.0);
    if (m_pointerAcceleration == value)
        return;
    m_pointerAcceleration = value;
    save("pointerAcceleration", value);
    notify(pointerAccelerationChanged, "pointerAccelerationChanged");
}

void TouchpadSettings::setScrollSpeed(double value)
{
    if (!std::isfinite(value))
        return;
    value = std::clamp(value, kMinimumScrollSpeed, kMaximumScrollSpeed);
    if (m_scrollSpeed == value)
        return;
    m_scrollSpeed = value;
    save("scrollSpeed", value);
    notify(scrollSpeedChanged, "scrollSpeedChanged");
}

void TouchpadSettings::setTwoFingerSecondaryClick(bool enabled)
{
    if (m_twoFingerSecondaryClick == enabled)
        return;
    m_twoFingerSecondaryClick = enabled;
    save("twoFingerSecondaryClick", enabled);
    notify(twoFingerSecondaryClickChanged, "twoFingerSecondaryClickChanged");
}

GestureOptions TouchpadSettings::gestureOptions() const
{
    GestureOptions options;
    options.scrollInertia = m_scrollInertia;
    options.desktopSwipe = m_desktopSwipe;
    options.missionControl = m_missionControl;
    options.appExpose = m_appExpose;
    options.launchpadPinch = m_launchpadPinch;
    options.showDesktopSpread = m_showDesktopSpread;
    options.notificationEdgeSwipe = m_notificationEdgeSwipe;
    options.threeFingerDrag = m_threeFingerDrag;
    options.swipeFingers = m_swipeFingers;
    return options;
}

void TouchpadSettings::setScrollInertia(bool enabled)
{
    if (m_scrollInertia == enabled)
        return;
    m_scrollInertia = enabled;
    save("scrollInertia", enabled);
    notify(scrollInertiaChanged, "scrollInertiaChanged");
}

void TouchpadSettings::setDesktopSwipe(bool enabled)
{
    if (m_desktopSwipe == enabled)
        return;
    m_desktopSwipe = enabled;
    save("desktopSwipe", enabled);
    notify(desktopSwipeChanged, "desktopSwipeChanged");
}

void TouchpadSettings::setMissionControl(bool enabled)
{
    if (m_missionControl == enabled)
        return;
    m_missionControl = enabled;
    save("missionControl", enabled);
    notify(missionControlChanged, "missionControlChanged");
}

void TouchpadSettings::setAppExpose(bool enabled)
{
    if (m_appExpose == enabled)
        return;
    m_appExpose = enabled;
    save("appExpose", enabled);
    notify(appExposeChanged, "appExposeChanged");
}

void TouchpadSettings::setLaunchpadPinch(bool enabled)
{
    if (m_launchpadPinch == enabled)
        return;
    m_launchpadPinch = enabled;
    save("launchpadPinch", enabled);
    notify(launchpadPinchChanged, "launchpadPinchChanged");
}

void TouchpadSettings::setShowDesktopSpread(bool enabled)
{
    if (m_showDesktopSpread == enabled)
        return;
    m_showDesktopSpread = enabled;
    save("showDesktopSpread", enabled);
    notify(showDesktopSpreadChanged, "showDesktopSpreadChanged");
}

void TouchpadSettings::setNotificationEdgeSwipe(bool enabled)
{
    if (m_notificationEdgeSwipe == enabled)
        return;
    m_notificationEdgeSwipe = enabled;
    save("notificationEdgeSwipe", enabled);
    notify(notificationEdgeSwipeChanged, "notificationEdgeSwipeChanged");
}

void TouchpadSettings::setThreeFingerDrag(bool enabled)
{
    if (m_threeFingerDrag == enabled)
        return;
    m_threeFingerDrag = enabled;
    save("threeFingerDrag", enabled);
    notify(threeFingerDragChanged, "threeFingerDragChanged");
}

void TouchpadSettings::setSwipeFingers(int fingers)
{
    if (fingers != 3 && fingers != 4)
        fingers = 0;
    if (m_swipeFingers == fingers)
        return;
    m_swipeFingers = fingers;
    save("swipeFingers", int64_t(fingers));
    notify(swipeFingersChanged, "swipeFingersChanged");
}

void TouchpadSettings::setThreeFingerDragAvailable(bool available)
{
    if (m_threeFingerDragAvailable == available)
        return;
    m_threeFingerDragAvailable = available;
    notify(threeFingerDragAvailableChanged, "threeFingerDragAvailableChanged");
}
} // namespace cutefish::input
