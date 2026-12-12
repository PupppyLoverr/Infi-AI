// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <string>

namespace cutefish::ui::gpu {

// Whether the machine has a GPU that draws in hardware, read from the DRM
// render nodes in sysfs without loading any GL: none at all, or only a
// virtual display without 3D (virtio-gpu without virgl or native contexts,
// bochs, cirrus, qxl, simpledrm, vkms...), means GL would run in software
// on llvmpipe, which costs tens of megabytes in every process that loads it.
bool hasHardwareRenderer(const std::string& drmClass = "/sys/class/drm");
bool hasHardwareRenderer(const std::string& drmClass, const std::string& deviceDir);

// The kernel driver behind a render node, such as "i915" or "virtio_gpu";
// empty when unknown.
std::string renderNodeDriver(const std::string& nodeDirectory);

} // namespace cutefish::ui::gpu
