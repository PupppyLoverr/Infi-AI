// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_BACKEND_DRM_DRM_CPU_TARGET_H_
#define CUTEFISH_BACKEND_DRM_DRM_CPU_TARGET_H_

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "base/geometry.h"
#include "render/cpu_renderer.h"
#include "render/damage.h"

namespace cutefish::backend {

class DrmDeviceApi;

// Where the CPU renderer draws for a display: one buffer of plain memory it
// can read and write freely, and a few dumb buffers the display scans out.
// Each finished frame is copied across, only the rows that changed since that
// dumb buffer was last written. The renderer never reads a dumb buffer, which
// matters where they are write-combined or uncached video memory (simpledrm,
// most real hardware): reading those is orders of magnitude slower than
// writing them, and blending reads the destination.
class DrmCpuTarget final : public render::CpuRenderTarget
{
public:
    struct Scanout {
        uint32_t framebuffer = 0;
        uint32_t format = 0;
        uint64_t modifier = 0;
        // Clears the hold on the dumb buffer once the display has moved on.
        std::function<void()> release;
    };

    // A frame in flight, one on screen, one being copied.
    DrmCpuTarget(DrmDeviceApi *device, const base::Size &size, size_t maxScanouts = 3);
    ~DrmCpuTarget() override;

    // Copies the frame swapped last into a free dumb buffer; empty when the
    // device cannot make another or the display holds them all.
    std::optional<Scanout> acquire();

    size_t scanoutCount() const { return m_scanouts.size(); }

    // The dumb buffers alive across every target, for the memory report.
    struct Usage {
        size_t buffers = 0;
        uint64_t bytes = 0;
    };
    static Usage usage();

    // Bytes copied by the last acquire(), for tests and the stats line.
    uint64_t lastCopiedBytes() const { return m_lastCopiedBytes; }

private:
    struct Dumb;

    std::shared_ptr<Dumb> createDumb();

    DrmDeviceApi *m_device;
    size_t m_maxScanouts;
    std::vector<std::shared_ptr<Dumb>> m_scanouts;
    render::BufferDamageHistory m_history;
    uint64_t m_copied = 0;
    uint64_t m_lastCopiedBytes = 0;
};

} // namespace cutefish::backend

#endif // CUTEFISH_BACKEND_DRM_DRM_CPU_TARGET_H_
