// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "include/core/SkRefCnt.h"

class SkSurface;
class SkSurfaceProps;
struct wl_buffer;
struct wl_shm;

namespace cutefish::ui::wayland {

// The buffers a window's frames are drawn into with the CPU, in shared memory
// the compositor reads, for a machine without a GPU: no GL driver is loaded,
// where a software one (llvmpipe) costs tens of megabytes in every process.
// One buffer is enough while the compositor copies each as it arrives; more
// are made while it holds them, and the spare ones go again. Once no window
// has drawn for a few seconds, every buffer the compositor let go of is
// freed, with what the allocator kept from drawing: the compositor shows its
// own copy.
class ShmBuffers
{
public:
    explicit ShmBuffers(wl_shm* shm);
    ~ShmBuffers();

    ShmBuffers(const ShmBuffers&) = delete;
    ShmBuffers& operator=(const ShmBuffers&) = delete;

    struct Frame
    {
        SkSurface* surface = nullptr;
        wl_buffer* buffer = nullptr;
        // As EGL's buffer age: how many frames ago the buffer was presented,
        // 0 when what it holds is unknown.
        int age = 0;
    };

    // A buffer of the size the compositor does not hold; an empty frame when
    // no memory could be had.
    Frame acquire(int width, int height, const SkSurfaceProps& properties);
    // The buffer acquire() returned last was attached and committed.
    void presented();
    // Shared memory held, in bytes.
    size_t bytes() const;
    size_t count() const { return m_buffers.size(); }
    // Frees the buffers the compositor does not hold.
    void dropUnused();

    // For tests: the compositor let go of every buffer.
    void releaseAllForTesting();

    // Frames a spare buffer may go unused before it is freed.
    static constexpr uint64_t kSpareFrames = 8;
    // Buffers held at most; a compositor holding them all gets no new frame.
    static constexpr size_t kMaxBuffers = 4;
    // How long no window draws before the unused buffers go.
    static constexpr int kIdleSeconds = 5;

private:
    struct Buffer;
    static void released(void* data, wl_buffer* buffer);
    // Every window's buffers go after kIdleSeconds without a frame.
    static void armIdle();

    wl_shm* m_shm;
    std::vector<std::unique_ptr<Buffer>> m_buffers;
    Buffer* m_current = nullptr;
    uint64_t m_frame = 0;
};

} // namespace cutefish::ui::wayland
