// Copyright 2026 nexiloopOS
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_INPUT_TOUCHPAD_EDGE_SWIPE_H_
#define CUTEFISH_INPUT_TOUCHPAD_EDGE_SWIPE_H_

#include <vector>

#include "base/geometry.h"
#include "input/touchpad_click.h"

namespace cutefish::input {

// A two-finger swipe left from the touchpad's right edge, the way Notification Center opens on a
// Mac. libinput reports it as a horizontal scroll, so the scroll is held back until it is known
// to be one thing or the other: an edge swipe is the compositor's, anything else is replayed to
// the client in one piece.
class TouchpadEdgeSwipe
{
public:
    // The rightmost finger must come down this close to the edge, in millimetres.
    static constexpr double kEdgeZoneMm = 9;
    // The fingers moved far enough to tell the direction.
    static constexpr double kDecideMm = 3;
    // Leftward travel that opens the panel.
    static constexpr double kTriggerMm = 7;

    struct Result {
        // Scroll to send the client now; held-back scroll comes with the event that releases it.
        base::PointF forward;
        bool hasForward = false;
        // The edge swipe went through.
        bool triggered = false;
        // onLift(): the scroll's stop goes to the client too.
        bool forwardStop = true;
    };

    void setEnabled(bool enabled);

    // One finger-scroll event. `contacts` are the fingers down now, `padSize` the pad in millimetres.
    Result onScroll(const std::vector<TouchpadContact> &contacts, const base::SizeF &padSize,
                    const base::PointF &offset);

    // The fingers lifted. Returns what the client has not seen of the scroll, if any.
    Result onLift();

    bool isHolding() const { return m_state == State::Holding; }
    bool isSwallowing() const { return m_state == State::Swallowing; }

private:
    enum class State {
        // No scroll in progress.
        Idle,
        // Waiting to see where the fingers go.
        Holding,
        // Not an edge swipe: everything goes to the client.
        Passing,
        // An edge swipe: the client sees none of the scroll.
        Swallowing,
    };

    bool m_enabled = true;
    State m_state = State::Idle;
    base::PointF m_held;
};

} // namespace cutefish::input

#endif // CUTEFISH_INPUT_TOUCHPAD_EDGE_SWIPE_H_
