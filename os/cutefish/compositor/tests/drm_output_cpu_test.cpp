// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// DrmOutput drawing with the CPU: the dumb buffers it scans out hold the
// pixels the renderer drew, across frames, mode changes and teardown.

#include <gtest/gtest.h>

#include <drm_fourcc.h>

#include <memory>
#include <vector>

#include "backend/drm/drm_output.h"
#include "fake_drm_device.h"
#include "loop_test_util.h"
#include "render/cpu_renderer.h"

using namespace cutefish;
using Output = backend::DrmOutput;

namespace {

constexpr uint32_t kPlane = 10;
// FB_ID is the first of the plane properties the fixture numbers from 1.
constexpr uint32_t kFbIdProperty = 1;

class DrmOutputCpuTest : public ::testing::Test
{
protected:
    cutefish::testing::FakeDrmDevice device;
    render::CpuRenderer renderer;
    std::unique_ptr<Output> drm;
    std::vector<Output::FlipEvent> events;
    render::Color color {0, 0, 0, 1};
    int frames = 0;

    void SetUp() override
    {
        Output::Config config;
        config.name = "injected-kms";
        config.connectorId = 3;
        config.crtcId = 7;
        config.crtcIndex = 0;
        config.planeId = kPlane;
        config.mode.hdisplay = 16;
        config.mode.vdisplay = 12;
        config.mode.htotal = config.mode.vtotal = 20;
        config.mode.clock = 30;
        config.crtcProperties.insert("MODE_ID", 20, 0);
        config.crtcProperties.insert("ACTIVE", 21, 0);
        config.crtcProperties.insert("OUT_FENCE_PTR", 23, 0);
        config.connectorProperties.insert("CRTC_ID", 22, 0);
        backend::DrmPlane primary;
        primary.id = kPlane;
        primary.type = DRM_PLANE_TYPE_PRIMARY;
        primary.possibleCrtcs = 1;
        uint32_t property = 1;
        for (const auto &name : Output::requiredPlaneProperties())
            primary.properties.insert(name, property++, 0);
        primary.formats[DRM_FORMAT_XRGB8888] = {DRM_FORMAT_MOD_LINEAR};
        config.planes.push_back(primary);
        device.maxCursor = {};
        device.commitFilter = [this](const auto &commit) {
            if (commit.userData) {
                EXPECT_FALSE(commit.flags & DRM_MODE_ATOMIC_TEST_ONLY);
                events.push_back(*static_cast<Output::FlipEvent *>(commit.userData));
            }
            return true;
        };
        drm = std::make_unique<Output>(&device, config, [] { return true; }, true);
        ASSERT_TRUE(drm->init(&renderer));
        drm->setRenderCallback([this](render::Renderer &target, uint64_t) {
            ++frames;
            target.clear(color);
        });
    }

    void TearDown() override { drm.reset(); }

    bool waitEvents(size_t count)
    {
        return test::runUntil([&] { return events.size() >= count; }, std::chrono::milliseconds(3000));
    }

    void flip(size_t index)
    {
        ASSERT_LT(index, events.size());
        Output::dispatchPageFlip(events[index], 123, 456789, 42);
    }

    // The framebuffer the newest real commit put on the primary plane.
    uint32_t scannedOut() const
    {
        for (auto it = device.commits.rbegin(); it != device.commits.rend(); ++it) {
            if (it->flags & DRM_MODE_ATOMIC_TEST_ONLY)
                continue;
            for (const auto &property : it->request.properties) {
                if (property.objectId == kPlane && property.propertyId == kFbIdProperty && property.value)
                    return uint32_t(property.value);
            }
        }
        return 0;
    }

    // The pixels of a framebuffer made by the output, and its width.
    const uint32_t *pixelsOf(uint32_t framebuffer, int *width = nullptr) const
    {
        const size_t index = framebuffer - 100;
        if (index >= device.addFramebufferCalls.size())
            return nullptr;
        const auto &call = device.addFramebufferCalls[index];
        if (width)
            *width = int(call.width);
        const auto it = device.dumbMappings.find(call.handles[0]);
        return it == device.dumbMappings.end() ? nullptr : static_cast<const uint32_t *>(it->second);
    }

    void drawFrame()
    {
        const size_t next = events.size() + 1;
        drm->scheduleFrame(Output::Reason::Scene);
        ASSERT_TRUE(waitEvents(next));
    }
};

} // namespace

TEST_F(DrmOutputCpuTest, ScansOutDumbBuffersHoldingWhatTheRendererDrew)
{
    ASSERT_TRUE(drm->enable());
    ASSERT_TRUE(waitEvents(1));
    flip(0);
    int width = 0;
    const uint32_t *modeset = pixelsOf(scannedOut(), &width);
    ASSERT_TRUE(modeset);
    EXPECT_EQ(width, 16);
    // Enabling draws a first frame, here black.
    EXPECT_EQ(modeset[0] & 0xffffff, 0u);
    EXPECT_EQ(frames, 1);

    color = {1, 0, 0, 1};
    drawFrame();
    flip(1);
    const uint32_t *red = pixelsOf(scannedOut());
    ASSERT_TRUE(red);
    for (const size_t i : {size_t(0), size_t(5 * 16 + 7), size_t(16 * 12 - 1)})
        EXPECT_EQ(red[i] & 0xffffff, 0xff0000u) << i;

    color = {0, 1, 0, 1};
    drawFrame();
    flip(2);
    const uint32_t *green = pixelsOf(scannedOut());
    ASSERT_TRUE(green);
    EXPECT_NE(green, red) << "a frame still on screen is not drawn over";
    for (const size_t i : {size_t(0), size_t(5 * 16 + 7), size_t(16 * 12 - 1)})
        EXPECT_EQ(green[i] & 0xffffff, 0x00ff00u) << i;
    EXPECT_EQ(frames, 3);
}

TEST_F(DrmOutputCpuTest, UsesNoMoreThanThreeDumbBuffers)
{
    ASSERT_TRUE(drm->enable());
    ASSERT_TRUE(waitEvents(1));
    flip(0);
    for (int i = 0; i < 12; ++i) {
        color = {float(i % 2), float((i + 1) % 2), 0, 1};
        drawFrame();
        flip(events.size() - 1);
    }
    EXPECT_LE(device.liveDumbBuffers, 3);
    EXPECT_EQ(device.liveMappings, device.liveDumbBuffers);
    EXPECT_EQ(device.liveFramebuffers.size(), size_t(device.liveDumbBuffers));
}

TEST_F(DrmOutputCpuTest, AModeChangeDrawsIntoNewlySizedBuffers)
{
    ASSERT_TRUE(drm->enable());
    ASSERT_TRUE(waitEvents(1));
    flip(0);
    auto mode = drm->mode();
    mode.hdisplay = 12;
    ASSERT_TRUE(Output::configure({{drm.get(), mode, true}}, false));
    EXPECT_EQ(drm->size(), base::Size(12, 12));
    int width = 0;
    ASSERT_TRUE(pixelsOf(scannedOut(), &width));
    EXPECT_EQ(width, 12);

    // The commit is a modeset, so its flip is the first event after the change.
    const size_t before = events.size();
    if (before)
        flip(before - 1);
    color = {0, 0, 1, 1};
    drawFrame();
    flip(events.size() - 1);
    const uint32_t *blue = pixelsOf(scannedOut(), &width);
    ASSERT_TRUE(blue);
    EXPECT_EQ(width, 12);
    EXPECT_EQ(blue[12 * 12 - 1] & 0xffffff, 0x0000ffu);
}

TEST_F(DrmOutputCpuTest, ReleasesEveryDeviceResourceWithTheOutput)
{
    ASSERT_TRUE(drm->enable());
    ASSERT_TRUE(waitEvents(1));
    flip(0);
    drawFrame();
    flip(1);
    EXPECT_GT(device.liveDumbBuffers, 0);
    drm.reset();
    EXPECT_EQ(device.liveDumbBuffers, 0);
    EXPECT_EQ(device.liveMappings, 0);
    EXPECT_TRUE(device.liveFramebuffers.empty());
}

TEST_F(DrmOutputCpuTest, ADeviceWithoutDumbBuffersRefusesToEnable)
{
    device.dumbBufferFails = true;
    EXPECT_FALSE(drm->enable());
    EXPECT_FALSE(drm->isEnabled());
}
