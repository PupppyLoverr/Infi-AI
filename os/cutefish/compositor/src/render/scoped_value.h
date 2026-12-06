// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#pragma once

#include <utility>

namespace cutefish::render {

// Puts a value back as it was when the scope ends.
template <typename T> class ScopedValue
{
public:
    explicit ScopedValue(T &slot)
        : m_slot(slot)
        , m_saved(slot)
    {
    }

    ~ScopedValue() { m_slot = std::move(m_saved); }

    ScopedValue(const ScopedValue &) = delete;
    ScopedValue &operator=(const ScopedValue &) = delete;

private:
    T &m_slot;
    T m_saved;
};

} // namespace cutefish::render
