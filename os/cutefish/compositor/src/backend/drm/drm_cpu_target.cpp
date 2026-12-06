// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "backend/drm/drm_cpu_target.h"

#include <drm_fourcc.h>

#include <algorithm>
#include <atomic>
#include <cstring>

#include "backend/drm/drm_device_api.h"
#include "core/logging.h"

namespace cutefish::backend {

namespace {
std::atomic<size_t> g_dumbBuffers {0};
std::atomic<uint64_t> g_dumbBytes {0};
} // namespace

DrmCpuTarget::Usage DrmCpuTarget::usage()
{
    return {g_dumbBuffers.load(), g_dumbBytes.load()};
}

// A dumb buffer with its framebuffer and a mapping kept for its lifetime: the
// mapping is only ever written.
struct DrmCpuTarget::Dumb {
    DrmDeviceApi *device = nullptr;
    uint32_t handle = 0;
    uint32_t framebuffer = 0;
    uint32_t stride = 0;
    uint64_t bytes = 0;
    uint8_t *map = nullptr;
    // On screen or queued for it.
    bool held = false;
    // The ordinal of the frame it last received, 0 when none.
    uint64_t written = 0;

    ~Dumb()
    {
        if (map) {
            --g_dumbBuffers;
            g_dumbBytes -= bytes;
        }
        if (map)
            device->unmapDumbBuffer(map, bytes);
        // A plane still showing the framebuffer keeps showing it.
        if (framebuffer)
            device->removeFramebuffer(framebuffer);
        if (handle)
            device->destroyDumbBuffer(handle);
    }
};

DrmCpuTarget::DrmCpuTarget(DrmDeviceApi *device, const base::Size &size, size_t maxScanouts)
    : CpuRenderTarget(size, memoryBuffers(), 1, true)
    , m_device(device)
    , m_maxScanouts(std::max<size_t>(2, maxScanouts))
{
}

DrmCpuTarget::~DrmCpuTarget() = default;

std::shared_ptr<DrmCpuTarget::Dumb> DrmCpuTarget::createDumb()
{
    const base::Size extent = size();
    DumbBufferInfo info;
    if (extent.isEmpty() || !m_device->createDumbBuffer(extent, &info))
        return nullptr;
    auto dumb = std::make_shared<Dumb>();
    dumb->device = m_device;
    dumb->handle = info.handle;
    dumb->stride = info.stride;
    dumb->bytes = info.size;
    if (info.stride < uint64_t(extent.width()) * 4 || info.size < uint64_t(info.stride) * extent.height()) {
        CF_WARNING(cfDrm) << "A dumb buffer of" << extent << "came back too small";
        return nullptr;
    }
    FramebufferParams params;
    params.width = uint32_t(extent.width());
    params.height = uint32_t(extent.height());
    params.format = DRM_FORMAT_XRGB8888;
    params.modifier = DRM_FORMAT_MOD_LINEAR;
    params.planeCount = 1;
    params.handles[0] = info.handle;
    params.strides[0] = info.stride;
    if (!m_device->addFramebuffer(params, &dumb->framebuffer)) {
        dumb->framebuffer = 0;
        return nullptr;
    }
    dumb->map = static_cast<uint8_t *>(m_device->mapDumbBuffer(info.handle, info.size));
    if (!dumb->map)
        return nullptr;
    ++g_dumbBuffers;
    g_dumbBytes += info.size;
    return dumb;
}

std::optional<DrmCpuTarget::Scanout> DrmCpuTarget::acquire()
{
    const std::shared_ptr<Buffer> frame = takeFront();
    if (!frame || !frame->pixels)
        return std::nullopt;
    // The shadow holds the finished frame and nothing else reads it.
    struct Release {
        Buffer *buffer;
        ~Release() { buffer->held = false; }
    } release {frame.get()};

    // The free buffer written most recently needs the least copying.
    std::shared_ptr<Dumb> chosen;
    for (const auto &dumb : m_scanouts) {
        if (!dumb->held && (!chosen || dumb->written > chosen->written))
            chosen = dumb;
    }
    if (!chosen && m_scanouts.size() < m_maxScanouts) {
        chosen = createDumb();
        if (!chosen) {
            CF_WARNING(cfDrm) << "Cannot make a dumb scanout buffer of" << size();
            return std::nullopt;
        }
        m_scanouts.push_back(chosen);
    }
    if (!chosen)
        return std::nullopt;

    const base::Rect full(base::Point(), size());
    // As a buffer age: 1 when it holds the frame before this one.
    const int age = chosen->written ? int(m_copied + 1 - chosen->written) : 0;
    const base::Rect rect = m_history.repair(frameDamage(), age, full);
    const size_t rowBytes = size_t(rect.width()) * 4;
    m_lastCopiedBytes = 0;
    if (!rect.isEmpty()) {
        for (int y = rect.top(); y < rect.top() + rect.height(); ++y) {
            std::memcpy(chosen->map + size_t(y) * chosen->stride + size_t(rect.left()) * 4,
                        frame->pixels + size_t(y) * frame->stride + size_t(rect.left()), rowBytes);
        }
        m_lastCopiedBytes = rowBytes * size_t(rect.height());
    }
    ++m_copied;
    chosen->written = m_copied;
    chosen->held = true;
    m_history.presented(frameDamage());
    return Scanout {chosen->framebuffer, DRM_FORMAT_XRGB8888, DRM_FORMAT_MOD_LINEAR, [chosen] {
                        chosen->held = false;
                    }};
}

} // namespace cutefish::backend
