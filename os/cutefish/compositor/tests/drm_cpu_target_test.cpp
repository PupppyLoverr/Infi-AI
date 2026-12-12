// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <gtest/gtest.h>

#include <cstring>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <vector>

#include <drm_fourcc.h>

#include "backend/drm/drm_cpu_target.h"
#include "backend/drm/drm_device_api.h"
#include "render/cpu_renderer.h"

using namespace cutefish;
using namespace cutefish::backend;
using namespace cutefish::render;

namespace {

// A device that only makes dumb buffers, in memory.
class FakeDevice final : public DrmDeviceApi
{
public:
    int fd() const override { return -1; }
    gbm_device *gbmDevice() const override { return nullptr; }
    bool addFramebuffer(const FramebufferParams &params, uint32_t *id) override
    {
        if (failFramebuffers || !dumbs.contains(params.handles[0]))
            return false;
        *id = nextId++;
        framebuffers[*id] = params.handles[0];
        return true;
    }
    bool removeFramebuffer(uint32_t id) override { return framebuffers.erase(id) == 1; }
    bool exportCrtcFramebuffer(uint32_t, DmaBufAttributes *) override { return false; }
    bool primeFdToHandle(int, uint32_t *) override { return false; }
    bool closeHandle(uint32_t) override { return false; }
    bool createPropertyBlob(const void *, size_t, uint32_t *) override { return false; }
    void destroyPropertyBlob(uint32_t) override { }
    bool atomicCommit(const AtomicRequest &, uint32_t, void *) override { return false; }
    bool setCursor(uint32_t, uint32_t, const base::Size &, const base::Point &) override { return false; }
    bool moveCursor(uint32_t, const base::Point &) override { return false; }
    bool cursorWaitsForFlips() const override { return false; }
    bool flipTimesMarkRefresh() const override { return false; }
    base::Size maxCursorSize() const override { return {}; }

    bool createDumbBuffer(const base::Size &size, DumbBufferInfo *info) override
    {
        if (failDumbs)
            return false;
        info->handle = nextHandle++;
        // Rows padded the way real drivers do.
        info->stride = uint32_t(size.width()) * 4 + pad;
        info->size = uint64_t(info->stride) * size.height();
        dumbs[info->handle] = std::vector<uint8_t>(info->size, 0);
        return true;
    }
    bool destroyDumbBuffer(uint32_t handle) override { return dumbs.erase(handle) == 1; }
    void *mapDumbBuffer(uint32_t handle, uint64_t) override
    {
        const auto it = dumbs.find(handle);
        if (it == dumbs.end())
            return nullptr;
        ++mapped;
        return it->second.data();
    }
    void unmapDumbBuffer(void *, uint64_t) override { --mapped; }

    const std::vector<uint8_t> &memoryOf(uint32_t framebuffer) const { return dumbs.at(framebuffers.at(framebuffer)); }

    std::map<uint32_t, std::vector<uint8_t>> dumbs;
    std::map<uint32_t, uint32_t> framebuffers;
    uint32_t nextHandle = 1;
    uint32_t nextId = 100;
    uint32_t pad = 64;
    int mapped = 0;
    bool failDumbs = false;
    bool failFramebuffers = false;
};

// Draws a frame with `damage` repainted, in a colour no earlier frame had there.
void drawFrame(CpuRenderer &renderer, DrmCpuTarget &target, const base::Size &size, const base::Rect &damage, int serial)
{
    renderer.setOutputContext({"test", base::Rect(size), size, 1, 0, uint64_t(serial)});
    ASSERT_TRUE(renderer.beginFrame(&target));
    renderer.prepareDamage(base::Region(damage), {});
    const float r = float(serial % 7) / 7, g = float(serial % 5) / 5, b = float(serial % 3) / 3;
    renderer.fillRect(damage, {r, g, b, 1});
    ASSERT_TRUE(renderer.endFrame());
}

bool sameAsShadow(const FakeDevice &device, uint32_t framebuffer, const DrmCpuTarget &target, const base::Size &size)
{
    const auto &memory = device.memoryOf(framebuffer);
    const auto *shadow = target.front();
    const uint32_t stride = uint32_t(size.width()) * 4 + device.pad;
    for (int y = 0; y < size.height(); ++y) {
        if (std::memcmp(memory.data() + size_t(y) * stride, shadow->pixels + size_t(y) * shadow->stride,
                        size_t(size.width()) * 4)
            != 0)
            return false;
    }
    return true;
}

} // namespace

TEST(DrmCpuTarget, FirstFrameCopiesEverythingAndLaterOnesOnlyTheDamage)
{
    FakeDevice device;
    const base::Size size(64, 48);
    CpuRenderer renderer;
    DrmCpuTarget target(&device, size);
    drawFrame(renderer, target, size, base::Rect(size), 1);
    auto first = target.acquire();
    ASSERT_TRUE(first);
    EXPECT_EQ(first->format, uint32_t(DRM_FORMAT_XRGB8888));
    EXPECT_EQ(first->modifier, uint64_t(DRM_FORMAT_MOD_LINEAR));
    EXPECT_EQ(target.lastCopiedBytes(), uint64_t(64) * 48 * 4);
    EXPECT_TRUE(sameAsShadow(device, first->framebuffer, target, size));
    first->release();

    // The same dumb buffer, one frame old: only the damage differs.
    drawFrame(renderer, target, size, base::Rect(10, 8, 20, 6), 2);
    auto second = target.acquire();
    ASSERT_TRUE(second);
    EXPECT_EQ(target.lastCopiedBytes(), uint64_t(20) * 6 * 4);
    EXPECT_EQ(second->framebuffer, first->framebuffer) << "the free buffer drawn most recently is reused";
    EXPECT_TRUE(sameAsShadow(device, second->framebuffer, target, size));
    second->release();
}

TEST(DrmCpuTarget, EveryScanoutMatchesTheFrameWhateverTheDamageAndReleaseOrder)
{
    FakeDevice device;
    const base::Size size(80, 60);
    CpuRenderer renderer;
    DrmCpuTarget target(&device, size);
    std::mt19937 random(7);
    std::vector<DrmCpuTarget::Scanout> shown;
    for (int serial = 1; serial <= 200; ++serial) {
        const int w = 1 + int(random() % 80), h = 1 + int(random() % 60);
        const base::Rect damage(int(random() % (81 - w)), int(random() % (61 - h)), w, h);
        drawFrame(renderer, target, size, serial == 1 ? base::Rect(size) : damage, serial);
        auto scanout = target.acquire();
        if (!scanout) {
            // Every buffer is held: the display lets one go and the frame repeats.
            ASSERT_FALSE(shown.empty());
            shown.front().release();
            shown.erase(shown.begin());
            drawFrame(renderer, target, size, damage, serial);
            scanout = target.acquire();
        }
        ASSERT_TRUE(scanout) << serial;
        EXPECT_TRUE(sameAsShadow(device, scanout->framebuffer, target, size)) << "frame " << serial;
        shown.push_back(std::move(*scanout));
        // The display holds one or two, releasing the older when the next lands.
        if (shown.size() > 1 + random() % 2) {
            shown.front().release();
            shown.erase(shown.begin());
        }
    }
    EXPECT_LE(target.scanoutCount(), 3u);
}

TEST(DrmCpuTarget, WithEveryScanoutHeldNoFrameIsAcquired)
{
    FakeDevice device;
    const base::Size size(16, 16);
    CpuRenderer renderer;
    DrmCpuTarget target(&device, size, 2);
    std::vector<DrmCpuTarget::Scanout> held;
    for (int i = 0; i < 2; ++i) {
        drawFrame(renderer, target, size, base::Rect(size), i + 1);
        auto scanout = target.acquire();
        ASSERT_TRUE(scanout);
        held.push_back(std::move(*scanout));
    }
    drawFrame(renderer, target, size, base::Rect(size), 3);
    EXPECT_FALSE(target.acquire());
    // The shadow was let go regardless, so drawing goes on.
    drawFrame(renderer, target, size, base::Rect(size), 4);
    held.front().release();
    auto next = target.acquire();
    ASSERT_TRUE(next);
    EXPECT_TRUE(sameAsShadow(device, next->framebuffer, target, size));
}

TEST(DrmCpuTarget, ADeviceThatCannotMakeBuffersYieldsNoScanoutButDoesNotJamTheTarget)
{
    FakeDevice device;
    device.failDumbs = true;
    const base::Size size(16, 16);
    CpuRenderer renderer;
    DrmCpuTarget target(&device, size);
    drawFrame(renderer, target, size, base::Rect(size), 1);
    EXPECT_FALSE(target.acquire());
    device.failDumbs = false;
    drawFrame(renderer, target, size, base::Rect(size), 2);
    EXPECT_TRUE(target.acquire());

    FakeDevice noFramebuffers;
    noFramebuffers.failFramebuffers = true;
    DrmCpuTarget another(&noFramebuffers, size);
    drawFrame(renderer, another, size, base::Rect(size), 1);
    EXPECT_FALSE(another.acquire());
    EXPECT_TRUE(noFramebuffers.dumbs.empty()) << "a buffer whose framebuffer failed is destroyed";
    EXPECT_EQ(noFramebuffers.mapped, 0);
}

TEST(DrmCpuTarget, AScanoutOutlivesTheTargetUntilTheDisplayLetsGo)
{
    FakeDevice device;
    const base::Size size(32, 32);
    CpuRenderer renderer;
    std::vector<DrmCpuTarget::Scanout> held;
    {
        DrmCpuTarget target(&device, size);
        for (int i = 0; i < 3; ++i) {
            drawFrame(renderer, target, size, base::Rect(size), i + 1);
            auto scanout = target.acquire();
            ASSERT_TRUE(scanout);
            held.push_back(std::move(*scanout));
        }
        EXPECT_EQ(device.dumbs.size(), 3u);
        EXPECT_EQ(device.framebuffers.size(), 3u);
        EXPECT_EQ(device.mapped, 3);
        renderer.releaseTarget(&target);
    }
    // A mode change replaces the target while its last frame is still shown.
    EXPECT_EQ(device.dumbs.size(), 3u);
    EXPECT_EQ(device.framebuffers.size(), 3u);
    for (auto &scanout : held)
        scanout.release();
    held.clear();
    EXPECT_EQ(device.dumbs.size(), 0u);
    EXPECT_EQ(device.framebuffers.size(), 0u);
    EXPECT_EQ(device.mapped, 0);
}

TEST(DrmCpuTarget, AnUnusedTargetHoldsNoDeviceMemory)
{
    FakeDevice device;
    {
        DrmCpuTarget target(&device, {640, 480});
        EXPECT_EQ(target.scanoutCount(), 0u);
    }
    EXPECT_TRUE(device.dumbs.empty());
}
