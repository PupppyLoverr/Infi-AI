// Copyright 2026 nexiloopOS
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "input/scroll_inertia.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace cutefish::input {

namespace {

double seconds(Timestamp from, Timestamp to)
{
    return std::chrono::duration<double>(to - from).count();
}

} // namespace

void ScrollInertia::addSample(Timestamp time, const base::PointF &offset)
{
    // A scroll that follows a glide has already stopped it: the caller cancels.
    m_samples.push_back({time, offset});
    while (m_samples.size() > 1
           && seconds(m_samples.front().time, time) > kSampleWindowSeconds)
        m_samples.pop_front();
}

void ScrollInertia::cancel()
{
    m_samples.clear();
    m_coasting = false;
    m_finished = false;
    m_travelled = 0;
    m_velocity = {};
}

bool ScrollInertia::lift(Timestamp time)
{
    const auto samples = std::move(m_samples);
    m_samples.clear();
    m_coasting = false;
    if (samples.size() < 2)
        return false;
    if (seconds(samples.back().time, time) > kStaleSeconds)
        return false;
    // The first sample only says where the window starts: its offset happened before it.
    const double span = seconds(samples.front().time, samples.back().time);
    if (span <= 0)
        return false;
    double x = 0;
    double y = 0;
    for (size_t i = 1; i < samples.size(); ++i) {
        x += samples[i].offset.x();
        y += samples[i].offset.y();
    }
    base::PointF velocity(x / span, y / span);
    const double speed = std::hypot(velocity.x(), velocity.y());
    if (!std::isfinite(speed) || speed < kMinimumSpeed)
        return false;
    if (speed > kMaximumSpeed)
        velocity = base::PointF(velocity.x() * kMaximumSpeed / speed,
                                velocity.y() * kMaximumSpeed / speed);
    m_velocity = velocity;
    m_start = time;
    m_travelled = 0;
    m_finished = false;
    m_coasting = true;
    return true;
}

ScrollInertia::Step ScrollInertia::advance(Timestamp time)
{
    Step step;
    if (!m_coasting) {
        step.done = true;
        return step;
    }
    const double t = std::max(0.0, seconds(m_start, time));
    const double speed0 = std::hypot(m_velocity.x(), m_velocity.y());
    const double decay = std::exp(-t / kTimeConstantSeconds);
    // The integral of speed0 * e^(-t/tau), as a fraction of the velocity.
    const double travelled = kTimeConstantSeconds * (1 - decay);
    const double delta = travelled - m_travelled;
    m_travelled = travelled;
    step.offset = base::PointF(m_velocity.x() * delta, m_velocity.y() * delta);
    if (speed0 * decay < kStopSpeed || t > kMaximumSeconds) {
        step.done = true;
        m_coasting = false;
    }
    return step;
}

} // namespace cutefish::input
