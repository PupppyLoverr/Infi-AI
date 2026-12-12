#include "web_area.h"

#include <WebKit/WKType.h>
#include <WebKit/WKContext.h>
#include <WebKit/WKContextConfigurationRef.h>
#include <WebKit/WKPage.h>
#include <WebKit/WKPreferencesRef.h>
#include <WebKit/WKPreferencesRefPrivate.h>
#include <WebKit/WKPageConfigurationRef.h>
#include <WebKit/WKString.h>
#include <WebKit/WKURL.h>
#include <WebKit/WKWebsiteDataStoreConfigurationRef.h>
#include <WebKit/WKWebsiteDataStoreRef.h>

#include <poll.h>
#include <sys/mman.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <memory>

#include "ui/event.h"
#include "ui/painter.h"
#include "ui/text_layout.h"
#include "ui/theme.h"
#include "ui/window.h"

using namespace cutefish;

namespace {
double now()
{
    timespec ts {};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return double(ts.tv_sec) + double(ts.tv_nsec) / 1e9;
}

uint32_t modifiersOf(uint32_t m)
{
    uint32_t out = 0;
    if (m & ui::ShiftModifier)
        out |= kWKEventModifiersShiftKey;
    if (m & ui::ControlModifier)
        out |= kWKEventModifiersControlKey;
    if (m & ui::AltModifier)
        out |= kWKEventModifiersAltKey;
    if (m & ui::SuperModifier)
        out |= kWKEventModifiersMetaKey;
    return out;
}

std::string toString(WKStringRef s)
{
    if (!s)
        return {};
    std::string out(WKStringGetMaximumUTF8CStringSize(s), '\0');
    const size_t n = WKStringGetUTF8CString(s, out.data(), out.size());
    out.resize(n > 0 ? n - 1 : 0);
    WKRelease(s);
    return out;
}

// DRM fourcc for XRGB8888 / ARGB8888 (B, G, R, X/A bytes in memory).
constexpr uint32_t kXrgb8888 = 0x34325258;
constexpr uint32_t kArgb8888 = 0x34325241;
} // namespace

// One web context for every tab that shares a store: one network process and one cache; a small
// memory cache, no spare processes kept warm, since memory is what Hi-Fi is careful with. With
// `shared` the context's tabs also share one web process (the Memory Saver setting): a store of
// its own (an isolated agent Space) still gets a context, and so processes, of its own.
static bool s_sharedProcess = false;
static WKContextRef contextFor(const std::string& key)
{
    static std::map<std::string, WKContextRef> contexts;
    const std::string id = (s_sharedProcess ? "s:" : "m:") + key;
    if (const auto it = contexts.find(id); it != contexts.end())
        return it->second;
    WKContextConfigurationRef configuration = WKContextConfigurationCreate();
    WKContextConfigurationSetPrewarmsProcessesAutomatically(configuration, false);
    WKContextConfigurationSetUsesWebProcessCache(configuration, false);
    WKContextRef c = WKContextCreateWithConfiguration(configuration);
    WKRelease(configuration);
    WKContextSetCacheModel(c, kWKCacheModelDocumentViewer);
    if (s_sharedProcess)
        WKContextSetUsesSingleWebProcess(c, true);
    contexts[id] = c;
    return c;
}

void WebArea::setSharedProcess(bool shared) { s_sharedProcess = shared; }

// The data store of an isolated profile; made once per directory.
static WKWebsiteDataStoreRef storeFor(const WebOptions& options)
{
    static std::map<std::string, WKWebsiteDataStoreRef> stores;
    const std::string key = options.ephemeral ? "\1ephemeral:" + options.profileDir : options.profileDir;
    if (const auto it = stores.find(key); it != stores.end())
        return it->second;
    WKWebsiteDataStoreRef store = nullptr;
    if (options.ephemeral) {
        store = WKWebsiteDataStoreCreateNonPersistentDataStore();
    } else {
        WKWebsiteDataStoreConfigurationRef configuration = WKWebsiteDataStoreConfigurationCreate();
        const auto set = [&](void (*setter)(WKWebsiteDataStoreConfigurationRef, WKStringRef), const char* leaf) {
            WKStringRef path = WKStringCreateWithUTF8CString((options.profileDir + "/" + leaf).c_str());
            setter(configuration, path);
            WKRelease(path);
        };
        set(WKWebsiteDataStoreConfigurationSetCookieStorageFile, "cookies.sqlite");
        set(WKWebsiteDataStoreConfigurationSetLocalStorageDirectory, "localstorage");
        set(WKWebsiteDataStoreConfigurationSetIndexedDBDatabaseDirectory, "indexeddb");
        set(WKWebsiteDataStoreConfigurationSetNetworkCacheDirectory, "cache");
        set(WKWebsiteDataStoreConfigurationSetCacheStorageDirectory, "cachestorage");
        set(WKWebsiteDataStoreConfigurationSetGeneralStorageDirectory, "storage");
        set(WKWebsiteDataStoreConfigurationSetServiceWorkerRegistrationDirectory, "serviceworkers");
        set(WKWebsiteDataStoreConfigurationSetResourceLoadStatisticsDirectory, "itp");
        store = WKWebsiteDataStoreCreateWithConfiguration(configuration);
        WKRelease(configuration);
    }
    stores[key] = store;
    return store;
}

WebArea::WebArea(WebOptions options)
    : m_options(std::move(options))
{
    setName("hifi-web-area");
    if (m_options.asleep) {
        m_sleepUrl = m_options.url;
        m_sleepTitle = m_options.title;
        opened = !m_sleepUrl.empty();
    } else {
        createView();
    }
}

void WebArea::createView()
{
    WKPageConfigurationRef page = WKPageConfigurationCreate();
    // The context is made with the first page: a window of blank tabs never starts WebKit.
    m_context = contextFor(m_options.ephemeral ? "\1ephemeral:" + m_options.profileDir : m_options.profileDir);
    WKPageConfigurationSetContext(page, m_context);
    if (m_options.ephemeral || !m_options.profileDir.empty())
        WKPageConfigurationSetWebsiteDataStore(page, storeFor(m_options));
    // Without a GPU (a VM's virtio-gpu, llvmpipe) GBM cannot allocate: draw with the CPU.
    const char* software = getenv("HIFI_SOFTWARE") ? getenv("HIFI_SOFTWARE") : getenv("ASK_SOFTWARE");
    if (software && *software == '1') {
        WKPreferencesRef preferences = WKPreferencesCreate();
        WKPreferencesSetAcceleratedCompositingEnabled(preferences, false);
        WKPreferencesSetAcceleratedDrawingEnabled(preferences, false);
        WKPreferencesSetCanvasUsesAcceleratedDrawing(preferences, false);
        WKPreferencesSetAccelerated2DCanvasEnabled(preferences, false);
        WKPreferencesSetWebGLEnabled(preferences, false);
        // Avoid creating a GL context and a shader compiler per software-rendered page.
        WKStringRef hardware = WKStringCreateWithUTF8CString("HardwareAccelerationEnabled");
        WKPreferencesSetInternalDebugFeatureForKey(preferences, false, hardware);
        WKRelease(hardware);
        WKPageConfigurationSetPreferences(page, preferences);
        WKRelease(preferences);
    }
    const ui::RectF r = localRect();
    m_view = WKViewCreate(page, WKSize {r.width > 0 ? r.width : 800, r.height > 0 ? r.height : 600});
    WKRelease(page);

    static WKViewClientV0 client {};
    client.base.version = 0;
    client.bufferCreated = &WebArea::bufferCreated;
    client.bufferDestroyed = &WebArea::bufferDestroyed;
    client.frame = &WebArea::frame;
    client.base.clientInfo = this;
    WKViewSetViewClient(m_view, &client.base);
    if (ui::Window* w = window())
        WKViewSetDeviceScaleFactor(m_view, w->scale());
    WKViewSetInWindow(m_view, true);
    WKViewSetVisible(m_view, true);
    WKViewSetActive(m_view, true);
}

void WebArea::destroyView()
{
    for (auto& [id, buffer] : m_buffers) {
        if (buffer.mapped)
            munmap(buffer.mapped, buffer.mappedSize);
        if (buffer.fd >= 0)
            close(buffer.fd);
    }
    m_buffers.clear();
    if (m_view) {
        WKViewSetViewClient(m_view, nullptr);
        WKPageClose(WKViewGetPage(m_view));
        WKRelease(m_view);
    }
    m_view = nullptr;
}

void WebArea::sleep()
{
    if (!m_view)
        return;
    m_sleepUrl = url();
    m_sleepTitle = title();
    if (m_session)
        WKRelease(m_session);
    m_session = WKPageCopySessionState(WKViewGetPage(m_view), nullptr, nullptr);
    destroyView();
    // The last frame stays as the tab's picture, at half size: it is only looked at.
    if (!m_image.isNull() && m_image.width() > 400) {
        const int w = m_image.width() / 2, h = m_image.height() / 2;
        ui::Image half(w, h);
        for (int y = 0; y < h; ++y) {
            const uint32_t* in = m_image.bits() + size_t(y) * 2 * size_t(m_image.width());
            uint32_t* out = half.bits() + size_t(y) * size_t(w);
            for (int x = 0; x < w; ++x)
                out[x] = in[x * 2];
        }
        m_image = std::move(half);
        m_imageScale = 2;
    }
    m_highlight.reset();
    requestPaint();
}

void WebArea::wake()
{
    if (!m_view && !blank())
        revive();
}

void WebArea::revive()
{
    if (m_view)
        return;
    createView();
    if (m_session) {
        WKPageRestoreFromSessionState(WKViewGetPage(m_view), m_session);
        WKRelease(m_session);
        m_session = nullptr;
    } else if (!m_sleepUrl.empty() && m_sleepUrl != "about:blank") {
        load(m_sleepUrl);
    }
    if (hasFocus())
        WKViewSetFocused(m_view, true);
    requestLayout();
}

bool WebArea::loading() const
{
    if (!m_view)
        return false;
    const double p = WKPageGetEstimatedProgress(WKViewGetPage(m_view));
    return p > 0 && p < 1;
}

void WebArea::setHighlight(std::optional<ui::RectF> rect, std::string label)
{
    m_highlight = rect;
    m_highlightLabel = std::move(label);
    requestPaint();
}

WebArea::~WebArea()
{
    destroyView();
    if (m_session)
        WKRelease(m_session);
}

void WebArea::bufferCreated(WKViewRef, const WKViewBuffer* b, const void* info)
{
    auto* self = const_cast<WebArea*>(static_cast<const WebArea*>(info));
    Buffer buffer;
    buffer.type = b->type;
    buffer.width = b->width;
    buffer.height = b->height;
    buffer.fourcc = b->fourcc;
    buffer.stride = b->strides[0] ? b->strides[0] : b->width * 4;
    if (b->type == kWKViewBufferTypeSharedMemory) {
        buffer.data = static_cast<const uint8_t*>(b->data);
    } else {
        // DMA-BUF: the client owns the descriptors; a linear one can be read through mmap.
        buffer.fd = b->fds[0];
        for (uint32_t i = 1; i < b->planeCount && i < 4; ++i)
            if (b->fds[i] >= 0 && b->fds[i] != b->fds[0])
                close(b->fds[i]);
        buffer.mappedSize = size_t(b->offsets[0]) + size_t(buffer.stride) * b->height;
        void* p = mmap(nullptr, buffer.mappedSize, PROT_READ, MAP_SHARED, buffer.fd, 0);
        if (p == MAP_FAILED) {
            std::fprintf(stderr, "ask: cannot map DMA-BUF %llu (modifier 0x%llx)\n",
                         (unsigned long long)b->identifier, (unsigned long long)b->modifier);
        } else {
            buffer.mapped = p;
            buffer.data = static_cast<const uint8_t*>(p) + b->offsets[0];
        }
    }
    std::fprintf(stderr, "ask: buffer %llu %s %ux%u fourcc %08x\n", (unsigned long long)b->identifier,
                 b->type == kWKViewBufferTypeSharedMemory ? "shm" : "dmabuf", b->width, b->height, b->fourcc);
    self->m_buffers[b->identifier] = buffer;
}

void WebArea::bufferDestroyed(WKViewRef, uint64_t id, const void* info)
{
    auto* self = const_cast<WebArea*>(static_cast<const WebArea*>(info));
    auto it = self->m_buffers.find(id);
    if (it == self->m_buffers.end())
        return;
    if (it->second.mapped)
        munmap(it->second.mapped, it->second.mappedSize);
    if (it->second.fd >= 0)
        close(it->second.fd);
    self->m_buffers.erase(it);
}

void WebArea::frame(WKViewRef view, uint64_t id, const WKRect*, size_t, int fence, const void* info)
{
    auto* self = const_cast<WebArea*>(static_cast<const WebArea*>(info));
    if (fence >= 0) {
        pollfd p {fence, POLLIN, 0};
        poll(&p, 1, 1000);
        close(fence);
    }
    auto it = self->m_buffers.find(id);
    if (it != self->m_buffers.end() && it->second.data) {
        const Buffer& b = it->second;
        if (self->m_image.width() != int(b.width) || self->m_image.height() != int(b.height))
            self->m_image = ui::Image(int(b.width), int(b.height));
        const bool opaque = b.fourcc == kXrgb8888;
        for (uint32_t y = 0; y < b.height; ++y) {
            const uint32_t* in = reinterpret_cast<const uint32_t*>(b.data + size_t(y) * b.stride);
            uint32_t* out = self->m_image.bits() + size_t(y) * b.width;
            if (opaque || b.fourcc != kArgb8888) {
                for (uint32_t x = 0; x < b.width; ++x)
                    out[x] = in[x] | 0xFF000000u;
            } else {
                // Premultiplied to the unpremultiplied pixels ui::Image holds.
                for (uint32_t x = 0; x < b.width; ++x) {
                    const uint32_t p = in[x];
                    const uint32_t a = p >> 24;
                    if (a == 0xFF || a == 0) {
                        out[x] = p;
                        continue;
                    }
                    const auto un = [a](uint32_t c) { return std::min<uint32_t>(255, (c * 255 + a / 2) / a); };
                    out[x] = a << 24 | un((p >> 16) & 0xFF) << 16 | un((p >> 8) & 0xFF) << 8 | un(p & 0xFF);
                }
            }
        }
        self->m_imageScale = 1;
        ++self->m_frames;
        self->requestPaint();
        if (self->onFrame)
            self->onFrame();
    }
    WKViewFrameDisplayed(view);
    WKViewReleaseBuffer(view, id, -1);
}

void WebArea::load(const std::string& url)
{
    if (!m_view) {
        if (m_session)
            WKRelease(m_session);
        m_session = nullptr;
        m_sleepUrl.clear();
        revive();
    }
    WKURLRef u = WKURLCreateWithUTF8CString(url.c_str());
    WKPageLoadURL(WKViewGetPage(m_view), u);
    WKRelease(u);
}

void WebArea::back()
{
    wake();
    if (!m_view)
        return;
    WKPageGoBack(WKViewGetPage(m_view));
}
void WebArea::forward()
{
    wake();
    if (!m_view)
        return;
    WKPageGoForward(WKViewGetPage(m_view));
}
void WebArea::reload()
{
    wake();
    if (!m_view)
        return;
    WKPageReload(WKViewGetPage(m_view));
}
double WebArea::progress() const { return m_view ? WKPageGetEstimatedProgress(WKViewGetPage(m_view)) : 1; }
bool WebArea::canGoBack() const { return m_view && WKPageCanGoBack(WKViewGetPage(m_view)); }
bool WebArea::canGoForward() const { return m_view && WKPageCanGoForward(WKViewGetPage(m_view)); }

void WebArea::setShown(bool shown)
{
    if (shown)
        lastShown = now();
    if (!m_view)
        return;
    WKViewSetVisible(m_view, shown);
    WKViewSetActive(m_view, shown);
}

namespace {
void scriptDone(WKTypeRef result, WKErrorRef, void* context)
{
    std::unique_ptr<std::function<void(std::string)>> done(static_cast<std::function<void(std::string)>*>(context));
    std::string text;
    if (result && WKGetTypeID(result) == WKStringGetTypeID()) {
        WKStringRef s = static_cast<WKStringRef>(result);
        text.assign(WKStringGetMaximumUTF8CStringSize(s), '\0');
        const size_t n = WKStringGetUTF8CString(s, text.data(), text.size());
        text.resize(n > 0 ? n - 1 : 0);
    }
    (*done)(text);
}
} // namespace

void WebArea::pageText(std::function<void(std::string)> done)
{
    evaluate("document.body ? document.body.innerText : ''", std::move(done));
}

void WebArea::evaluate(const std::string& source, std::function<void(std::string)> done)
{
    revive();
    WKStringRef script = WKStringCreateWithUTF8CString(source.c_str());
    WKPageEvaluateJavaScriptInMainFrame(WKViewGetPage(m_view), script, new std::function<void(std::string)>(std::move(done)),
                                        scriptDone);
    WKRelease(script);
}

std::string WebArea::title() const
{
    if (!m_view)
        return m_sleepTitle;
    return toString(WKPageCopyTitle(WKViewGetPage(m_view)));
}

std::string WebArea::url() const
{
    if (!m_view)
        return m_sleepUrl;
    WKURLRef u = WKPageCopyActiveURL(WKViewGetPage(m_view));
    if (!u)
        return {};
    std::string s = toString(WKURLCopyString(u));
    WKRelease(u);
    return s;
}

void WebArea::layout()
{
    const ui::RectF r = localRect();
    if (!m_view)
        return;
    if (ui::Window* w = window())
        WKViewSetDeviceScaleFactor(m_view, w->scale());
    WKViewSetSize(m_view, WKSize {r.width, r.height});
}

void WebArea::paint(ui::Painter& painter)
{
    const ui::RectF r = localRect();
    painter.save();
    if (m_radius > 0)
        painter.clipRoundedRect(r, m_radius);
    if (blank()) {
        // Root draws the new tab page under a blank tab.
        painter.restore();
        return;
    }
    painter.fillRect(r, ui::Color::rgb(0xFFFFFF));
    if (!m_image.isNull()) {
        const double scale = (window() ? window()->scale() : 1.0) / m_imageScale;
        painter.save();
        painter.clip(r);  // a frame drawn for a wider area can still arrive after a resize
        painter.drawImage(m_image, {0, 0, m_image.width() / scale, m_image.height() / scale});
        painter.restore();
    }
    if (!m_view) {
        // Asleep: the picture dimmed, and a word on how to wake it.
        painter.fillRect(r, ui::Color {20, 22, 28, 150});
        ui::TextLayout text("Sleeping to save memory \xE2\x80\x94 click to wake",
                            ui::FontSpec {ui::Theme::current().fontFamily, 10.5, true}, painter.scale());
        text.setDefaultColor(ui::Color::rgb(0xFFFFFF));
        text.beginLayout();
        text.createLine(1e6, {0, 0});
        text.endLayout();
        const double w = text.lineAt(0).naturalTextWidth;
        const ui::RectF pill {(r.width - w) / 2 - 16, r.height / 2 - 18, w + 32, 36};
        painter.fillRoundedRect(pill, 18, ui::Color {0, 0, 0, 170});
        text.draw(painter, {pill.x + 16, pill.y + 9});
    }
    if (m_highlight) {
        ui::RectF h = *m_highlight;
        h = {h.x - 4, h.y - 4, h.width + 8, h.height + 8};
        const ui::Color ring = ui::Color::rgb(0xFF9F0A);
        painter.save();
        painter.clip(r);
        painter.fillRoundedRect(h, 8, ring.withAlpha(0.18));
        painter.strokeRoundedRect(h, 8, ring, 3);
        if (!m_highlightLabel.empty()) {
            ui::TextLayout text(m_highlightLabel, ui::FontSpec {ui::Theme::current().fontFamily, 9, true}, painter.scale());
            text.setDefaultColor(ui::Color::rgb(0x1C1C1E));
            text.beginLayout();
            text.createLine(1e6, {0, 0});
            text.endLayout();
            const double w = text.lineAt(0).naturalTextWidth;
            const double y = h.y > 30 ? h.y - 26 : h.y + h.height + 4;
            painter.fillRoundedRect({h.x, y, w + 16, 22}, 11, ring);
            text.draw(painter, {h.x + 8, y + 4});
        }
        painter.restore();
    }
    painter.restore();
}

void WebArea::sendMouse(int type, const ui::PointerEvent& event)
{
    if (!m_view)
        return;
    WKMouseEvent e {};
    e.type = type;
    e.button = event.button == ui::MouseButton::Right ? kWKEventMouseButtonRightButton
            : event.button == ui::MouseButton::Middle ? kWKEventMouseButtonMiddleButton
                                                      : kWKEventMouseButtonLeftButton;
    if (type == kWKEventMouseMove && !m_buttons)
        e.button = kWKEventMouseButtonNoButton;
    e.buttons = m_buttons;
    e.position = WKPoint {event.position.x, event.position.y};
    e.globalPosition = e.position;
    m_pointer = e.position;
    e.clickCount = event.clickCount;
    e.modifiers = modifiersOf(event.modifiers);
    e.timestamp = now();
    WKViewSendMouseEvent(m_view, &e);
}

void WebArea::pointerPress(const ui::PointerEvent& event)
{
    setFocus();
    if (!m_view) {
        wake();
        return;
    }
    m_buttons |= event.button == ui::MouseButton::Right ? kWKEventMouseButtonsRight : kWKEventMouseButtonsLeft;
    sendMouse(kWKEventMouseDown, event);
}

void WebArea::pointerMove(const ui::PointerEvent& event) { sendMouse(kWKEventMouseMove, event); }
void WebArea::hoverMove(const ui::PointerEvent& event) { sendMouse(kWKEventMouseMove, event); }

void WebArea::pointerRelease(const ui::PointerEvent& event)
{
    m_buttons &= ~(event.button == ui::MouseButton::Right ? kWKEventMouseButtonsRight : kWKEventMouseButtonsLeft);
    sendMouse(kWKEventMouseUp, event);
}

bool WebArea::scroll(const ui::ScrollEvent& event)
{
    if (!m_view)
        return true;
    WKWheelEvent e {};
    // Both run as the toolkit's do: positive towards the end of the content (WKEventCutefish.h).
    e.delta = WKSize {event.deltaX, event.deltaY};
    e.wheelTicks = WKSize {event.value120X / 120.0, event.value120Y / 120.0};
    // WebKit scrolls what is under this point; without it, the page's top-left corner.
    e.position = m_pointer;
    e.globalPosition = m_pointer;
    e.hasPreciseDeltas = event.precise;
    e.modifiers = modifiersOf(event.modifiers);
    e.timestamp = now();
    WKViewSendWheelEvent(m_view, &e);
    return true;
}

bool WebArea::keyPress(const ui::KeyEvent& event)
{
    if (!m_view)
        return false;
    WKKeyboardEvent e {};
    e.type = kWKEventKeyDown;
    e.keysym = event.key;
    e.keycode = event.keycode + 8;
    e.text = event.text.empty() ? nullptr : event.text.c_str();
    e.isAutoRepeat = event.repeat;
    e.modifiers = modifiersOf(event.modifiers);
    e.timestamp = now();
    WKViewSendKeyboardEvent(m_view, &e);
    return true;
}

bool WebArea::keyRelease(const ui::KeyEvent& event)
{
    if (!m_view)
        return false;
    WKKeyboardEvent e {};
    e.type = kWKEventKeyUp;
    e.keysym = event.key;
    e.keycode = event.keycode + 8;
    e.modifiers = modifiersOf(event.modifiers);
    e.timestamp = now();
    WKViewSendKeyboardEvent(m_view, &e);
    return true;
}

void WebArea::focusIn(ui::FocusReason)
{
    if (m_view)
        WKViewSetFocused(m_view, true);
}
void WebArea::focusOut()
{
    if (m_view)
        WKViewSetFocused(m_view, false);
}
