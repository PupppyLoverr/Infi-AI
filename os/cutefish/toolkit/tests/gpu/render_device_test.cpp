// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include "gpu/render_device.h"

namespace fs = std::filesystem;
using cutefish::ui::gpu::hasHardwareRenderer;
using cutefish::ui::gpu::renderNodeDriver;

namespace {

// A /sys/class/drm of render nodes whose drivers and virtio features are
// made up for the test.
class FakeDrmClass
{
public:
    FakeDrmClass()
    {
        char path[] = "/tmp/render-device-XXXXXX";
        root = mkdtemp(path);
    }
    ~FakeDrmClass() { fs::remove_all(root); }

    void node(const std::string& name, const std::string& driver, const std::string& features = {})
    {
        const fs::path device = fs::path(root) / name / "device";
        fs::create_directories(device);
        fs::create_symlink("../../../bus/drivers/" + driver, device / "driver");
        if (!features.empty())
            std::ofstream(device / "features") << features << "\n";
    }

    std::string root;
};

} // namespace

TEST(RenderDeviceTest, NoRenderNodeIsSoftware)
{
    FakeDrmClass drm;
    fs::create_directories(fs::path(drm.root) / "card0");
    EXPECT_FALSE(hasHardwareRenderer(drm.root));
    EXPECT_FALSE(hasHardwareRenderer(drm.root + "/missing"));
}

TEST(RenderDeviceTest, AGpuDriverIsHardware)
{
    FakeDrmClass drm;
    drm.node("renderD128", "i915");
    EXPECT_EQ(renderNodeDriver(drm.root + "/renderD128"), "i915");
    EXPECT_TRUE(hasHardwareRenderer(drm.root));
}

TEST(RenderDeviceTest, VirtualDisplaysWithout3DAreSoftware)
{
    FakeDrmClass drm;
    drm.node("renderD128", "bochs-drm");
    drm.node("renderD129", "vkms");
    drm.node("renderD130", "qxl");
    EXPECT_FALSE(hasHardwareRenderer(drm.root));
}

TEST(RenderDeviceTest, VirtioGpuNeedsVirglOrNativeContexts)
{
    {
        FakeDrmClass drm;
        drm.node("renderD128", "virtio_gpu", "0100000000000000000000000000000000000000000000000000000000000000");
        EXPECT_FALSE(hasHardwareRenderer(drm.root));
    }
    {
        FakeDrmClass drm;
        drm.node("renderD128", "virtio_gpu", "1100000000000000000000000000000000000000000000000000000000000000");
        EXPECT_TRUE(hasHardwareRenderer(drm.root));
    }
    {
        FakeDrmClass drm;
        drm.node("renderD128", "virtio_gpu", "0000100000000000000000000000000000000000000000000000000000000000");
        EXPECT_TRUE(hasHardwareRenderer(drm.root));
    }
    {
        // Features unknown: taken as none.
        FakeDrmClass drm;
        drm.node("renderD128", "virtio_gpu");
        EXPECT_FALSE(hasHardwareRenderer(drm.root));
    }
}

TEST(RenderDeviceTest, AnyHardwareNodeWins)
{
    FakeDrmClass drm;
    drm.node("renderD128", "simpledrm");
    drm.node("renderD129", "amdgpu");
    EXPECT_TRUE(hasHardwareRenderer(drm.root));
}
