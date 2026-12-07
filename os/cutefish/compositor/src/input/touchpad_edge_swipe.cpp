// Copyright 2026 nexiloopOS
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "input/touchpad_edge_swipe.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cutefish::input {

void TouchpadEdgeSwipe::setEnabled(bool enabled)
{
    m_enabled = enabled;
}

TouchpadEdgeSwipe::Result TouchpadEdgeSwipe::onScroll(const std::vector<TouchpadContact> &contacts,
                                                      const base::SizeF &padSize,
                                                      const base::PointF &offset)
{
    Result result;
    const auto release = [&](const base::PointF &scroll) {
        result.forward = scroll;
        result.hasForward = true;
    };
    switch (m_state) {
    case State::Passing:
        release(offset);
        return result;
    case State::Swallowing:
        return result;
    case State::Idle: {
        const bool candidate = m_enabled && contacts.size() == 2 && padSize.width() > 0
                && std::max(contacts[0].origin.x(), contacts[1].origin.x())
                        >= padSize.width() - kEdgeZoneMm;
        if (!candidate) {
            m_state = State::Passing;
            release(offset);
            return result;
        }
        m_state = State::Holding;
        m_held = {};
        break;
    }
    case State::Holding:
        break;
    }

    // Holding: how far the pair has come from where it touched down.
    m_held = base::PointF(m_held.x() + offset.x(), m_held.y() + offset.y());
    if (contacts.size() != 2) {
        m_state = State::Passing;
        release(std::exchange(m_held, {}));
        return result;
    }
    const double dx = ((contacts[0].position.x() - contacts[0].origin.x())
                       + (contacts[1].position.x() - contacts[1].origin.x()))
            / 2;
    const double dy = ((contacts[0].position.y() - contacts[0].origin.y())
                       + (contacts[1].position.y() - contacts[1].origin.y()))
            / 2;
    if (dx <= -kTriggerMm && -dx > std::abs(dy) * 1.5) {
        m_state = State::Swallowing;
        m_held = {};
        result.triggered = true;
        return result;
    }
    if (std::hypot(dx, dy) >= kDecideMm && (dx > 0 || std::abs(dy) * 1.5 >= std::abs(dx))) {
        m_state = State::Passing;
        release(std::exchange(m_held, {}));
    }
    return result;
}

TouchpadEdgeSwipe::Result TouchpadEdgeSwipe::onLift()
{
    Result result;
    result.forwardStop = m_state != State::Swallowing;
    if (m_state == State::Holding && (m_held.x() != 0 || m_held.y() != 0)) {
        result.forward = m_held;
        result.hasForward = true;
    }
    m_held = {};
    m_state = State::Idle;
    return result;
}

} // namespace cutefish::input
