// Copyright 2013 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE.chromium file.
//
// Upstream: chromium/src/ash/wm/gestures/wm_gesture_handler.cc
// Revision: 8abbac30b9cf2fe976422c58c000c94685648b65

#include "wm/gestures/wm_gesture_handler.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

#include "base/geometry.h"
#include "wm/desks/desks_controller.h"
#include "wm/overview/overview_controller.h"
#include "wm/show_desktop_controller.h"

namespace cutefish::wm {

namespace {

double milliseconds(input::Timestamp timestamp)
{
    return std::chrono::duration<double, std::milli>(timestamp.time_since_epoch()).count();
}

} // namespace

WmGestureHandler::WmGestureHandler(DesksController *desks, std::function<bool()> dragging,
                                   OverviewController *overview)
    : m_desks(desks)
    , m_dragging(std::move(dragging))
    , m_overview(overview)
{
}

bool WmGestureHandler::claimGesture(input::Timestamp timestamp, input::GestureType type,
                                    uint32_t fingers)
{
    m_current = m_options ? m_options() : input::GestureOptions();
    m_type = type;
    m_pinchFired = false;
    if (type == input::GestureType::Pinch) {
        if (!input::GestureOptions::takesPinch(fingers)
            || !(m_current.launchpadPinch || m_current.showDesktopSpread))
            return false;
        m_scroll = {};
        m_scroll.ignored = m_dragging && m_dragging();
        return true;
    }
    if (type != input::GestureType::Swipe || !m_current.takesSwipe(fingers))
        return false;
    if (!(m_current.desktopSwipe || m_current.missionControl || m_current.appExpose))
        return false;
    m_scroll = {};
    m_scroll.timeMs = milliseconds(timestamp);
    // Still claimed, so the client under the pointer does not get it either.
    m_scroll.ignored = m_dragging && m_dragging();
    if (!m_scroll.ignored && m_warmUp)
        m_warmUp();
    return true;
}

void WmGestureHandler::updatePinch(const input::GestureUpdate &update)
{
    if (m_scroll.ignored || m_pinchFired)
        return;
    const bool in = update.scale <= kPinchInScale;
    const bool out = update.scale >= kSpreadScale;
    if (!in && !out)
        return;
    const bool launchpad = m_actions.launchpadVisible && m_actions.launchpadVisible();
    if (in) {
        m_pinchFired = true;
        // Pinching back in brings the windows home before it opens Launchpad.
        if (m_showDesktop && m_showDesktop->isActive()) {
            m_showDesktop->exit();
        } else if (m_current.launchpadPinch && !launchpad && m_actions.toggleLaunchpad) {
            if (m_overview && m_overview->isActive())
                m_overview->exit();
            m_actions.toggleLaunchpad();
        }
        return;
    }
    m_pinchFired = true;
    if (launchpad) {
        if (m_actions.hideLaunchpad)
            m_actions.hideLaunchpad();
    } else if (m_current.showDesktopSpread && m_showDesktop && !m_showDesktop->isActive()) {
        if (m_overview && m_overview->isActive())
            m_overview->exitImmediately();
        m_showDesktop->enter();
    }
}

void WmGestureHandler::onGestureUpdate(input::Timestamp timestamp,
                                       const input::GestureUpdate &update)
{
    if (m_type == input::GestureType::Pinch) {
        updatePinch(update);
        return;
    }
    if (m_scroll.ignored)
        return;
    const double previousTimeMs = std::exchange(m_scroll.timeMs, milliseconds(timestamp));
    const base::PointF delta = update.unacceleratedDelta * kMmPerUnacceleratedUnit;
    m_scroll.scrollX += delta.x();
    m_scroll.scrollY += delta.y();

    if (m_scroll.horizontalContinuousGestureStarted) {
        m_desks->updateSwipeAnimation(catchUp(delta.x()) / kSwipeLengthPerDeskMm,
                                      milliseconds(timestamp));
        return;
    }
    if (m_scroll.verticalContinuousGestureStarted) {
        // Up opens the overview and down opens App Exposé; each follows the fingers its way.
        const double toward = m_scroll.appExpose ? catchUp(delta.y()) : -catchUp(delta.y());
        m_overview->updateSwipe(toward / kOverviewSwipeLengthMm, milliseconds(timestamp));
        return;
    }
    const double x = std::abs(m_scroll.scrollX);
    const double y = std::abs(m_scroll.scrollY);
    if (std::max(x, y) <= kContinuousGestureMoveThresholdMm)
        return;
    if (m_dragging && m_dragging()) {
        m_scroll.ignored = true;
        return;
    }
    if (y > x) {
        const bool upward = m_scroll.scrollY < 0;
        // A swipe down with the overview open pulls a window out, as upstream; with it closed it
        // is App Exposé.
        const bool overviewOpen = m_overview && m_overview->isActive();
        bool started = false;
        if (m_overview) {
            if (upward || overviewOpen)
                started = (m_current.missionControl || m_current.appExpose)
                        && m_overview->startSwipe(upward);
            else if (m_current.appExpose)
                started = m_overview->startAppSwipe();
        }
        if (!started) {
            m_scroll.ignored = true;
            return;
        }
        m_scroll.appExpose = !upward && !overviewOpen;
        m_scroll.verticalContinuousGestureStarted = true;
        m_scroll.owed = m_scroll.scrollY - delta.y();
        const double owedToward = m_scroll.appExpose ? 1.0 : -1.0;
        m_overview->updateSwipe(0, previousTimeMs);
        m_overview->updateSwipe(owedToward * catchUp(delta.y()) / kOverviewSwipeLengthMm,
                                milliseconds(timestamp));
        return;
    }
    if (!m_current.desktopSwipe) {
        m_scroll.ignored = true;
        return;
    }
    if (m_overview && m_overview->isTransitioning())
        m_overview->completeTransition();
    if (!m_desks->startSwipeAnimation(/*moveLeft=*/m_scroll.scrollX > 0)) {
        m_scroll.ignored = true;
        return;
    }
    m_scroll.horizontalContinuousGestureStarted = true;
    m_scroll.owed = m_scroll.scrollX - delta.x();
    m_desks->updateSwipeAnimation(0, previousTimeMs);
    m_desks->updateSwipeAnimation(catchUp(delta.x()) / kSwipeLengthPerDeskMm,
                                  milliseconds(timestamp));
}

double WmGestureHandler::catchUp(double delta)
{
    const double owed = m_scroll.owed;
    if (owed == 0 || delta * owed <= 0)
        return delta;
    const double length = kCatchUpTravelRatio * std::abs(owed);
    const auto madeUp = [&](double travel) {
        const double left = 1 - std::min(travel, length) / length;
        return owed * (1 - left * left);
    };
    const double before = madeUp(m_scroll.owedTravel);
    m_scroll.owedTravel += std::abs(delta);
    return delta + madeUp(m_scroll.owedTravel) - before;
}

void WmGestureHandler::onGestureEnd(input::Timestamp timestamp, bool)
{
    if (m_type == input::GestureType::Pinch) {
        m_scroll = {};
        m_pinchFired = false;
        return;
    }
    const bool horizontal = m_scroll.horizontalContinuousGestureStarted;
    const bool vertical = m_scroll.verticalContinuousGestureStarted;
    m_scroll = {};
    if (horizontal)
        m_desks->endSwipeAnimation(milliseconds(timestamp));
    if (vertical)
        m_overview->endSwipe(milliseconds(timestamp));
}

} // namespace cutefish::wm
