// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include <gtest/gtest.h>

#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

#include <wayland-client.h>
#include <wayland-server.h>

#include "include/core/SkCanvas.h"
#include "include/core/SkColor.h"
#include "include/core/SkSurface.h"
#include "include/core/SkSurfaceProps.h"

#include "wayland/shm_buffers.h"

using cutefish::ui::wayland::ShmBuffers;

namespace {

// wl_shm (libwayland-server's own) and surfaces that write down each
// committed buffer: its size, format and first pixel. Buffers are let go
// at once, when the previous one is replaced, or never, as asked.
class ShmCompositor
{
public:
    enum class Release {
        AtOnce,
        PreviousOnCommit,
        Never,
    };

    struct Commit
    {
        int width = 0;
        int height = 0;
        int stride = 0;
        uint32_t format = 0;
        uint32_t firstPixel = 0;
        std::vector<int32_t> damage;
    };

    ShmCompositor()
    {
        int fds[2];
        socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, fds);
        clientFd = fds[1];
        m_display = wl_display_create();
        wl_display_init_shm(m_display);
        wl_global_create(m_display, &wl_compositor_interface, 4, this, bindCompositor);
        m_client = wl_client_create(m_display, fds[0]);
        m_thread = std::thread([this] {
            wl_event_loop* loop = wl_display_get_event_loop(m_display);
            while (!m_stop) {
                wl_event_loop_dispatch(loop, 10);
                wl_display_flush_clients(m_display);
            }
        });
    }

    ~ShmCompositor()
    {
        m_stop = true;
        m_thread.join();
        wl_display_destroy_clients(m_display);
        wl_display_destroy(m_display);
    }

    std::vector<Commit> commits()
    {
        std::lock_guard lock(m_mutex);
        return m_commits;
    }

    int clientFd = -1;
    std::atomic<Release> release {Release::AtOnce};

    struct Surface
    {
        ShmCompositor* compositor = nullptr;
        wl_resource* pending = nullptr;
        wl_resource* current = nullptr;
        std::vector<int32_t> damage;
    };

private:

    static void bindCompositor(wl_client* client, void* data, uint32_t version, uint32_t id)
    {
        static const struct wl_compositor_interface implementation = {createSurface, createRegion};
        wl_resource* resource = wl_resource_create(client, &wl_compositor_interface, int(version), id);
        wl_resource_set_implementation(resource, &implementation, data, nullptr);
    }

    static void createRegion(wl_client* client, wl_resource* resource, uint32_t id)
    {
        static const struct wl_region_interface implementation = {
            [](wl_client*, wl_resource* r) { wl_resource_destroy(r); },
            [](wl_client*, wl_resource*, int32_t, int32_t, int32_t, int32_t) {},
            [](wl_client*, wl_resource*, int32_t, int32_t, int32_t, int32_t) {},
        };
        wl_resource* region = wl_resource_create(client, &wl_region_interface, wl_resource_get_version(resource), id);
        wl_resource_set_implementation(region, &implementation, nullptr, nullptr);
    }

    static void createSurface(wl_client* client, wl_resource* resource, uint32_t id)
    {
        static const struct wl_surface_interface implementation = {
            [](wl_client*, wl_resource* r) { wl_resource_destroy(r); },
            [](wl_client*, wl_resource* r, wl_resource* buffer, int32_t, int32_t) {
                static_cast<Surface*>(wl_resource_get_user_data(r))->pending = buffer;
            },
            [](wl_client*, wl_resource*, int32_t, int32_t, int32_t, int32_t) {},
            [](wl_client*, wl_resource*, uint32_t) {},
            [](wl_client*, wl_resource*, wl_resource*) {},
            [](wl_client*, wl_resource*, wl_resource*) {},
            [](wl_client*, wl_resource* r) {
                auto* surface = static_cast<Surface*>(wl_resource_get_user_data(r));
                surface->compositor->committed(surface);
            },
            [](wl_client*, wl_resource*, int32_t) {},
            [](wl_client*, wl_resource*, int32_t) {},
            [](wl_client*, wl_resource* r, int32_t x, int32_t y, int32_t width, int32_t height) {
                auto* surface = static_cast<Surface*>(wl_resource_get_user_data(r));
                surface->damage.insert(surface->damage.end(), {x, y, width, height});
            },
        };
        auto* surface = new Surface;
        surface->compositor = static_cast<ShmCompositor*>(wl_resource_get_user_data(resource));
        wl_resource* r = wl_resource_create(client, &wl_surface_interface, wl_resource_get_version(resource), id);
        wl_resource_set_implementation(r, &implementation, surface,
                                       [](wl_resource* r) { delete static_cast<Surface*>(wl_resource_get_user_data(r)); });
    }

public:
    void committed(Surface* surface)
    {
        wl_resource* buffer = surface->pending;
        surface->pending = nullptr;
        if (!buffer)
            return;
        Commit commit;
        commit.damage = std::move(surface->damage);
        surface->damage.clear();
        if (wl_shm_buffer* shm = wl_shm_buffer_get(buffer)) {
            wl_shm_buffer_begin_access(shm);
            commit.width = wl_shm_buffer_get_width(shm);
            commit.height = wl_shm_buffer_get_height(shm);
            commit.stride = wl_shm_buffer_get_stride(shm);
            commit.format = wl_shm_buffer_get_format(shm);
            std::memcpy(&commit.firstPixel, wl_shm_buffer_get_data(shm), sizeof(uint32_t));
            wl_shm_buffer_end_access(shm);
        }
        {
            std::lock_guard lock(m_mutex);
            m_commits.push_back(std::move(commit));
        }
        switch (release.load()) {
        case Release::AtOnce:
            // A copy is made of every buffer, so none is kept, the one held
            // before included.
            if (surface->current && surface->current != buffer)
                wl_buffer_send_release(surface->current);
            surface->current = nullptr;
            wl_buffer_send_release(buffer);
            break;
        case Release::PreviousOnCommit:
            if (surface->current && surface->current != buffer)
                wl_buffer_send_release(surface->current);
            surface->current = buffer;
            break;
        case Release::Never:
            break;
        }
    }

private:
    wl_display* m_display = nullptr;
    wl_client* m_client = nullptr;
    std::thread m_thread;
    std::atomic<bool> m_stop {false};
    std::mutex m_mutex;
    std::vector<Commit> m_commits;
};

} // namespace

namespace {

// The client side: wl_shm, a surface, and the frames presented on it.
class ShmClient
{
public:
    explicit ShmClient(int fd)
    {
        m_display = wl_display_connect_to_fd(fd);
        wl_registry* registry = wl_display_get_registry(m_display);
        static const wl_registry_listener listener = {
            [](void* data, wl_registry* registry, uint32_t name, const char* interface, uint32_t) {
                auto* self = static_cast<ShmClient*>(data);
                if (std::strcmp(interface, wl_shm_interface.name) == 0)
                    self->shm = static_cast<wl_shm*>(wl_registry_bind(registry, name, &wl_shm_interface, 1));
                else if (std::strcmp(interface, wl_compositor_interface.name) == 0)
                    self->compositor = static_cast<wl_compositor*>(wl_registry_bind(registry, name, &wl_compositor_interface, 4));
            },
            [](void*, wl_registry*, uint32_t) {},
        };
        wl_registry_add_listener(registry, &listener, this);
        wl_display_roundtrip(m_display);
        wl_registry_destroy(registry);
        surface = wl_compositor_create_surface(compositor);
        buffers = std::make_unique<ShmBuffers>(shm);
    }

    ~ShmClient()
    {
        buffers.reset();
        wl_surface_destroy(surface);
        wl_compositor_destroy(compositor);
        wl_shm_destroy(shm);
        wl_display_disconnect(m_display);
    }

    // Draws the colour over the frame, presents it and waits for the
    // compositor to have taken it; the frame's age, -1 when none was had.
    int present(int width, int height, SkColor color, std::vector<int32_t> damage = {})
    {
        const ShmBuffers::Frame frame = buffers->acquire(width, height, SkSurfaceProps());
        if (!frame.surface)
            return -1;
        frame.surface->getCanvas()->clear(color);
        wl_surface_attach(surface, frame.buffer, 0, 0);
        if (damage.empty())
            wl_surface_damage_buffer(surface, 0, 0, width, height);
        else
            wl_surface_damage_buffer(surface, damage[0], damage[1], damage[2], damage[3]);
        wl_surface_commit(surface);
        buffers->presented();
        wl_display_roundtrip(m_display);
        return frame.age;
    }

    wl_shm* shm = nullptr;
    wl_compositor* compositor = nullptr;
    wl_surface* surface = nullptr;
    std::unique_ptr<ShmBuffers> buffers;

private:
    wl_display* m_display = nullptr;
};

} // namespace

TEST(ShmBuffersTest, CompositorReadsPremultipliedArgbInItsByteOrder)
{
    ShmCompositor server;
    ShmClient client(server.clientFd);
    EXPECT_EQ(client.present(40, 30, SkColorSetARGB(0xFF, 0x11, 0x22, 0x33)), 0);

    const std::vector<ShmCompositor::Commit> commits = server.commits();
    ASSERT_EQ(commits.size(), 1u);
    EXPECT_EQ(commits[0].width, 40);
    EXPECT_EQ(commits[0].height, 30);
    EXPECT_EQ(commits[0].stride, 160);
    EXPECT_EQ(commits[0].format, uint32_t(WL_SHM_FORMAT_ARGB8888));
    // ARGB8888 is a 32-bit value in the machine's order: alpha in the top byte.
    EXPECT_EQ(commits[0].firstPixel, 0xFF112233u);
}

TEST(ShmBuffersTest, OneBufferWhileTheCompositorCopiesEachFrame)
{
    ShmCompositor server;
    ShmClient client(server.clientFd);
    EXPECT_EQ(client.present(64, 48, SK_ColorRED), 0);
    // The buffer back holds the frame just shown.
    EXPECT_EQ(client.present(64, 48, SK_ColorGREEN), 1);
    EXPECT_EQ(client.present(64, 48, SK_ColorBLUE), 1);
    EXPECT_EQ(client.buffers->count(), 1u);
    EXPECT_EQ(client.buffers->bytes(), size_t(64 * 48 * 4));
    EXPECT_EQ(server.commits().back().firstPixel, 0xFF0000FFu);
}

TEST(ShmBuffersTest, TwoBuffersWhileTheCompositorHoldsTheOneShown)
{
    ShmCompositor server;
    server.release = ShmCompositor::Release::PreviousOnCommit;
    ShmClient client(server.clientFd);
    EXPECT_EQ(client.present(32, 32, SK_ColorRED), 0);
    EXPECT_EQ(client.present(32, 32, SK_ColorGREEN), 0);
    // From here on the two take turns, each two frames old.
    EXPECT_EQ(client.present(32, 32, SK_ColorBLUE), 2);
    EXPECT_EQ(client.present(32, 32, SK_ColorWHITE), 2);
    EXPECT_EQ(client.buffers->count(), 2u);
}

TEST(ShmBuffersTest, NoFrameOnceTheCompositorHoldsTheMost)
{
    ShmCompositor server;
    server.release = ShmCompositor::Release::Never;
    ShmClient client(server.clientFd);
    for (size_t i = 0; i < ShmBuffers::kMaxBuffers; ++i)
        EXPECT_EQ(client.present(16, 16, SK_ColorRED), 0);
    EXPECT_EQ(client.present(16, 16, SK_ColorRED), -1);
    EXPECT_EQ(client.buffers->count(), ShmBuffers::kMaxBuffers);
}

TEST(ShmBuffersTest, ANewSizeReplacesTheBuffersOnceLetGo)
{
    ShmCompositor server;
    ShmClient client(server.clientFd);
    EXPECT_EQ(client.present(20, 10, SK_ColorRED), 0);
    EXPECT_EQ(client.present(30, 10, SK_ColorRED), 0);
    EXPECT_EQ(client.buffers->count(), 1u);
    EXPECT_EQ(client.buffers->bytes(), size_t(30 * 10 * 4));
    EXPECT_EQ(server.commits().back().width, 30);
}

TEST(ShmBuffersTest, SpareBuffersGoAfterAWhile)
{
    ShmCompositor server;
    server.release = ShmCompositor::Release::Never;
    ShmClient client(server.clientFd);
    for (int i = 0; i < 3; ++i)
        client.present(16, 16, SK_ColorRED);
    EXPECT_EQ(client.buffers->count(), 3u);
    // The compositor lets go of them all and copies every frame from now on.
    client.buffers->releaseAllForTesting();
    server.release = ShmCompositor::Release::AtOnce;
    for (uint64_t i = 0; i < ShmBuffers::kSpareFrames + 2; ++i)
        client.present(16, 16, SK_ColorRED);
    EXPECT_EQ(client.buffers->count(), 1u);
}

TEST(ShmBuffersTest, UnusedBuffersGoWhileTheHeldOneStays)
{
    ShmCompositor server;
    server.release = ShmCompositor::Release::PreviousOnCommit;
    ShmClient client(server.clientFd);
    client.present(16, 16, SK_ColorRED);
    client.present(16, 16, SK_ColorGREEN);
    EXPECT_EQ(client.buffers->count(), 2u);
    client.buffers->dropUnused();
    // The one on screen is the compositor's until it lets go.
    EXPECT_EQ(client.buffers->count(), 1u);
    server.release = ShmCompositor::Release::AtOnce;
    EXPECT_EQ(client.present(16, 16, SK_ColorBLUE), 0);
    client.buffers->dropUnused();
    EXPECT_EQ(client.buffers->count(), 0u);
    EXPECT_EQ(client.buffers->bytes(), 0u);
}

TEST(ShmBuffersTest, NothingWithoutShmOrSize)
{
    ShmBuffers none(nullptr);
    EXPECT_EQ(none.acquire(10, 10, SkSurfaceProps()).surface, nullptr);
    ShmCompositor server;
    ShmClient client(server.clientFd);
    EXPECT_EQ(client.buffers->acquire(0, 10, SkSurfaceProps()).surface, nullptr);
    EXPECT_EQ(client.buffers->acquire(INT32_MAX, 1, SkSurfaceProps()).surface, nullptr);
    EXPECT_EQ(client.buffers->acquire(32768, 32768, SkSurfaceProps()).surface, nullptr);
    EXPECT_EQ(client.buffers->count(), 0u);
}
