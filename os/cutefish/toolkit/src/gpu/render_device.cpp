// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "gpu/render_device.h"

#include <algorithm>
#include <array>
#include <dirent.h>
#include <fstream>
#include <string_view>
#include <unistd.h>

namespace cutefish::ui::gpu {

namespace {

// Display devices of virtual machines and fallbacks that have no 3D of
// their own: Mesa draws for them with llvmpipe.
constexpr std::array<std::string_view, 11> kSoftwareOnly = {
    "bochs-drm", "bochs", "cirrus", "cirrus-qemu", "qxl", "simpledrm", "vkms",
    "vboxvideo", "hyperv_drm", "udl", "ast",
};

// virtio-gpu feature bits: VIRTIO_GPU_F_VIRGL (OpenGL through the host) and
// VIRTIO_GPU_F_CONTEXT_INIT (Venus and native contexts).
constexpr size_t kVirgl = 0;
constexpr size_t kContextInit = 4;

bool virtioHas3D(const std::string& nodeDirectory)
{
    // The virtio device's negotiated features, one '0' or '1' per bit.
    std::ifstream file(nodeDirectory + "/device/features");
    std::string bits;
    if (!file || !std::getline(file, bits))
        return false;
    const auto has = [&](size_t bit) { return bit < bits.size() && bits[bit] == '1'; };
    return has(kVirgl) || has(kContextInit);
}

} // namespace

std::string renderNodeDriver(const std::string& nodeDirectory)
{
    char target[512];
    const ssize_t n = readlink((nodeDirectory + "/device/driver").c_str(), target, sizeof target - 1);
    if (n <= 0)
        return {};
    const std::string_view path(target, size_t(n));
    const size_t slash = path.find_last_of('/');
    return std::string(slash == std::string_view::npos ? path : path.substr(slash + 1));
}

bool hasHardwareRenderer(const std::string& drmClass)
{
    return hasHardwareRenderer(drmClass, "/dev/dri");
}

bool hasHardwareRenderer(const std::string& drmClass, const std::string& deviceDir)
{
    DIR* directory = opendir(drmClass.c_str());
    if (!directory)
        return false;
    bool hardware = false;
    while (dirent* entry = readdir(directory)) {
        const std::string_view name(entry->d_name);
        if (!name.starts_with("renderD"))
            continue;
        // Containers and restricted sessions may see host sysfs but lack the device.
        if (access((deviceDir + "/" + entry->d_name).c_str(), R_OK | W_OK) != 0)
            continue;
        const std::string node = drmClass + "/" + std::string(name);
        const std::string driver = renderNodeDriver(node);
        if (driver.empty())
            continue;
        if (std::find(kSoftwareOnly.begin(), kSoftwareOnly.end(), driver) != kSoftwareOnly.end())
            continue;
        if (driver == "virtio_gpu" || driver == "virtio-gpu" || driver == "virtio-pci") {
            if (!virtioHas3D(node))
                continue;
        }
        hardware = true;
        break;
    }
    closedir(directory);
    return hardware;
}

} // namespace cutefish::ui::gpu
