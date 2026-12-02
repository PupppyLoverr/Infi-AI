// SPDX-FileCopyrightText: 2026 nexiloop
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <functional>
#include <string>

namespace installer {

// Copies a disk image onto a file or block device with copy_file_range,
// falling back to read/write. `progress` is called with 0..1.
// Empty string on success, otherwise the reason.
std::string copyImageFile(const std::string& source, const std::string& destination,
                          const std::function<void(double)>& progress = {});

} // namespace installer
