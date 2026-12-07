// Copyright 2026 nexiloopOS
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_INPUT_SCROLL_INERTIA_H_
#define CUTEFISH_INPUT_SCROLL_INERTIA_H_

#include <deque>

#include "base/geometry.h"
#include "input/types.h"

namespace cutefish::input {

// Momentum for a two-finger scroll: the speed of the last 100 ms is carried on after the fingers
// lift and decays exponentially, like a trackpad on macOS. Pure: the caller supplies the clock and
// sends what advance() returns.
class ScrollInertia
{
public:
    // The speed falls to 1/e in this long; the glide covers speed * this much.
    static constexpr double kTimeConstantSeconds = 0.32;
    static constexpr double kSampleWindowSeconds = 0.1;
    // Fingers that rested this long before lifting leave no momentum.
    static constexpr double kStaleSeconds = 0.06;
    // In axis units per second.
    static constexpr double kMinimumSpeed = 25;
    static constexpr double kStopSpeed = 12;
    static constexpr double kMaximumSpeed = 9000;
    static constexpr double kMaximumSeconds = 2.5;

    struct Step {
        base::PointF offset;
        // Nothing more follows; the scroll ends.
        bool done = false;
    };

    // One finger-scroll event, in the axis units that were sent to the client.
    void addSample(Timestamp time, const base::PointF &offset);

    // Forgets the samples and stops a glide.
    void cancel();

    // The fingers lifted. Returns whether a glide starts.
    bool lift(Timestamp time);

    bool isCoasting() const { return m_coasting; }

    // The speed the glide started at, in axis units per second.
    base::PointF initialVelocity() const { return m_velocity; }

    // What to scroll by to reach `time`, from the previous call. Ends the glide when it is slow.
    Step advance(Timestamp time);

private:
    struct Sample {
        Timestamp time;
        base::PointF offset;
    };

    std::deque<Sample> m_samples;
    bool m_coasting = false;
    base::PointF m_velocity;
    Timestamp m_start;
    // The glide's distance so far, in axis units, along the velocity.
    double m_travelled = 0;
    bool m_finished = false;
};

} // namespace cutefish::input

#endif // CUTEFISH_INPUT_SCROLL_INERTIA_H_
