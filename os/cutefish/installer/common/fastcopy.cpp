// SPDX-FileCopyrightText: 2026 nexiloop
// SPDX-License-Identifier: BSD-3-Clause

#include "fastcopy.h"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace installer {

std::string copyImageFile(const std::string& source, const std::string& destination,
                          const std::function<void(double)>& progress)
{
    const int in = ::open(source.c_str(), O_RDONLY);
    if (in < 0)
        return "Cannot open " + source + ": " + std::strerror(errno);
    struct stat st {};
    if (fstat(in, &st) != 0) {
        const int error = errno;
        ::close(in);
        return std::string("Cannot stat image: ") + std::strerror(error);
    }
    const int out = ::open(destination.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out < 0) {
        const int error = errno;
        ::close(in);
        return "Cannot open " + destination + ": " + std::strerror(error);
    }
    const off_t total = st.st_size;
    off_t copied = 0;
    while (copied < total) {
        const size_t chunk = size_t(std::min<off_t>(8 * 1024 * 1024, total - copied));
        const ssize_t n = ::copy_file_range(in, nullptr, out, nullptr, chunk, 0);
        if (n < 0) {
            if (errno == EXDEV || errno == ENOSYS || errno == EINVAL) {
                std::vector<char> buffer(1024 * 1024);
                while (copied < total) {
                    const ssize_t got = ::read(in, buffer.data(), buffer.size());
                    if (got < 0) {
                        const int error = errno;
                        ::close(in);
                        ::close(out);
                        return std::string("Read failed: ") + std::strerror(error);
                    }
                    if (got == 0)
                        break;
                    ssize_t wrote = 0;
                    while (wrote < got) {
                        const ssize_t w = ::write(out, buffer.data() + wrote, size_t(got - wrote));
                        if (w < 0) {
                            const int error = errno;
                            ::close(in);
                            ::close(out);
                            return std::string("Write failed: ") + std::strerror(error);
                        }
                        wrote += w;
                    }
                    copied += got;
                    if (progress && total > 0)
                        progress(double(copied) / double(total));
                }
                break;
            }
            const int error = errno;
            ::close(in);
            ::close(out);
            return std::string("copy_file_range failed: ") + std::strerror(error);
        }
        if (n == 0)
            break;
        copied += n;
        if (progress && total > 0)
            progress(double(copied) / double(total));
    }
    ::close(in);
    if (::close(out) != 0)
        return std::string("Close failed: ") + std::strerror(errno);
    if (copied != total)
        return "Short copy";
    return {};
}

} // namespace installer
