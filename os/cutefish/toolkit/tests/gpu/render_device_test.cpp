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
        devices = root + "/dev";
        fs::create_directory(devices);
    }
    ~FakeDrmClass() { fs::remove_all(root); }

    void node(const std::string& name, const std::string& driver, const std::string& features = {})
    {
        const fs::path device = fs::path(root) / name / "device";
        fs::create_directories(device);
        fs::create_symlink("../../../bus/drivers/" + driver, device / "driver");
        std::ofstream(devices + "/" + name).close();
        if (!features.empty())
            std::ofstream(device / "features") << features << "\n";
    }

    bool hardware() const { return hasHardwareRenderer(root, devices); }
    std::string root, devices;
};

} // namespace

TEST(RenderDeviceTest, NoRenderNodeIsSoftware)
{
    FakeDrmClass drm;
    fs::create_directories(fs::path(drm.root) / "card0");
    EXPECT_FALSE(drm.hardware());
    EXPECT_FALSE(hasHardwareRenderer(drm.root + "/missing"));
}

TEST(RenderDeviceTest, AGpuDriverIsHardware)
{
    FakeDrmClass drm;
    drm.node("renderD128", "i915");
    EXPECT_EQ(renderNodeDriver(drm.root + "/renderD128"), "i915");
    EXPECT_TRUE(drm.hardware());
}

TEST(RenderDeviceTest, SysfsAloneIsNotEnough)
{
    FakeDrmClass drm;
    drm.node("renderD128", "nvidia");
    fs::remove(drm.devices + "/renderD128");
    EXPECT_FALSE(drm.hardware());
    drm.node("renderD129", "i915");
    EXPECT_TRUE(drm.hardware());
}

TEST(RenderDeviceTest, VirtualDisplaysWithout3DAreSoftware)
{
    FakeDrmClass drm;
    drm.node("renderD128", "bochs-drm");
    drm.node("renderD129", "vkms");
    drm.node("renderD130", "qxl");
    EXPECT_FALSE(drm.hardware());
}

TEST(RenderDeviceTest, VirtioGpuNeedsVirglOrNativeContexts)
{
    {
        FakeDrmClass drm;
        drm.node("renderD128", "virtio_gpu", "0100000000000000000000000000000000000000000000000000000000000000");
        EXPECT_FALSE(drm.hardware());
    }
    {
        FakeDrmClass drm;
        drm.node("renderD128", "virtio_gpu", "1100000000000000000000000000000000000000000000000000000000000000");
        EXPECT_TRUE(drm.hardware());
    }
    {
        FakeDrmClass drm;
        drm.node("renderD128", "virtio_gpu", "0000100000000000000000000000000000000000000000000000000000000000");
        EXPECT_TRUE(drm.hardware());
    }
    {
        // Features unknown: taken as none.
        FakeDrmClass drm;
        drm.node("renderD128", "virtio_gpu");
        EXPECT_FALSE(drm.hardware());
    }
}

TEST(RenderDeviceTest, AnyHardwareNodeWins)
{
    FakeDrmClass drm;
    drm.node("renderD128", "simpledrm");
    drm.node("renderD129", "amdgpu");
    EXPECT_TRUE(drm.hardware());
}
