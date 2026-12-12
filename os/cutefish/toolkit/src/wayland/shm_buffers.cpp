// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "wayland/shm_buffers.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <malloc.h>
#include <sys/mman.h>
#include <unistd.h>
#include <wayland-client.h>

#include "include/core/SkImageInfo.h"
#include "include/core/SkSurface.h"
#include "include/core/SkSurfaceProps.h"

#include "base/event_loop.h"

namespace cutefish::ui::wayland {

namespace {

// The UI thread's: windows draw there.
std::vector<ShmBuffers*>& instances()
{
    static std::vector<ShmBuffers*> list;
    return list;
}
base::EventLoop* s_idleLoop = nullptr;
int s_idleTimer = 0;

} // namespace

struct ShmBuffers::Buffer
{
    ShmBuffers* owner = nullptr;
    wl_buffer* buffer = nullptr;
    void* data = MAP_FAILED;
    size_t size = 0;
    int width = 0;
    int height = 0;
    // Held by the compositor from the commit until it lets go.
    bool busy = false;
    // The frame it was presented in, 0 before the first.
    uint64_t presentedFrame = 0;
    sk_sp<SkSurface> surface;

    ~Buffer()
    {
        surface.reset();
        if (buffer)
            wl_buffer_destroy(buffer);
        if (data != MAP_FAILED)
            munmap(data, size);
    }
};

ShmBuffers::ShmBuffers(wl_shm* shm)
    : m_shm(shm)
{
    instances().push_back(this);
}

ShmBuffers::~ShmBuffers()
{
    std::erase(instances(), this);
}

void ShmBuffers::dropUnused()
{
    std::erase_if(m_buffers, [](const std::unique_ptr<Buffer>& b) { return !b->busy; });
}

void ShmBuffers::armIdle()
{
    base::EventLoop* loop = base::EventLoop::current();
    if (!loop)
        return;
    constexpr auto delay = std::chrono::seconds(kIdleSeconds);
    // Moved on with every frame, which costs no system call.
    if (s_idleTimer && s_idleLoop == loop && loop->restartTimer(s_idleTimer, delay))
        return;
    if (s_idleLoop != loop) {
        s_idleLoop = loop;
        loop->addDestroyHook([loop] {
            if (s_idleLoop == loop) {
                s_idleLoop = nullptr;
                s_idleTimer = 0;
            }
        });
    }
    s_idleTimer = loop->startTimer(delay, false, [] {
        s_idleTimer = 0;
        for (ShmBuffers* buffers : instances())
            buffers->dropUnused();
        // Drawing frees most of what it allocates, and the allocator keeps
        // those pages until it is asked.
        malloc_trim(0);
    });
}

void ShmBuffers::released(void* data, wl_buffer*)
{
    static_cast<Buffer*>(data)->busy = false;
}

ShmBuffers::Frame ShmBuffers::acquire(int width, int height, const SkSurfaceProps& properties)
{
    m_current = nullptr;
    if (!m_shm || width <= 0 || height <= 0 || width > INT32_MAX / 4 / height)
        return {};

    // Buffers of another size, and spares unused for a while, go once the
    // compositor has let go of them.
    std::erase_if(m_buffers, [&](const std::unique_ptr<Buffer>& b) {
        if (b->busy)
            return false;
        if (b->width != width || b->height != height)
            return true;
        return b->presentedFrame + kSpareFrames < m_frame;
    });

    Buffer* chosen = nullptr;
    for (const std::unique_ptr<Buffer>& b : m_buffers) {
        // The one presented last holds the most of what is drawn next.
        if (!b->busy && b->width == width && b->height == height
            && (!chosen || b->presentedFrame > chosen->presentedFrame))
            chosen = b.get();
    }

    if (!chosen) {
        if (m_buffers.size() >= kMaxBuffers)
            return {};
        auto b = std::make_unique<Buffer>();
        b->owner = this;
        b->width = width;
        b->height = height;
        const int stride = width * 4;
        b->size = size_t(stride) * size_t(height);
        const int fd = memfd_create("cutefish-frame", MFD_CLOEXEC);
        if (fd < 0)
            return {};
        if (ftruncate(fd, off_t(b->size)) < 0) {
            close(fd);
            return {};
        }
        b->data = mmap(nullptr, b->size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        if (b->data == MAP_FAILED) {
            close(fd);
            return {};
        }
        wl_shm_pool* pool = wl_shm_create_pool(m_shm, fd, int32_t(b->size));
        close(fd);
        if (!pool)
            return {};
        // Premultiplied, little-endian ARGB: B, G, R, A in memory, which every
        // compositor takes.
        b->buffer = wl_shm_pool_create_buffer(pool, 0, width, height, stride, WL_SHM_FORMAT_ARGB8888);
        wl_shm_pool_destroy(pool);
        if (!b->buffer)
            return {};
        static const wl_buffer_listener listener = {released};
        wl_buffer_add_listener(b->buffer, &listener, b.get());
        const SkImageInfo info = SkImageInfo::Make(width, height, kBGRA_8888_SkColorType, kPremul_SkAlphaType);
        b->surface = SkSurfaces::WrapPixels(info, b->data, size_t(stride), &properties);
        if (!b->surface)
            return {};
        chosen = b.get();
        m_buffers.push_back(std::move(b));
    }

    m_current = chosen;
    Frame frame;
    frame.surface = chosen->surface.get();
    frame.buffer = chosen->buffer;
    frame.age = chosen->presentedFrame ? int(m_frame + 1 - chosen->presentedFrame) : 0;
    return frame;
}

void ShmBuffers::presented()
{
    if (!m_current)
        return;
    ++m_frame;
    m_current->presentedFrame = m_frame;
    m_current->busy = true;
    m_current = nullptr;
    armIdle();
}

size_t ShmBuffers::bytes() const
{
    size_t total = 0;
    for (const std::unique_ptr<Buffer>& b : m_buffers)
        total += b->size;
    return total;
}

void ShmBuffers::releaseAllForTesting()
{
    for (const std::unique_ptr<Buffer>& b : m_buffers)
        b->busy = false;
}

} // namespace cutefish::ui::wayland
