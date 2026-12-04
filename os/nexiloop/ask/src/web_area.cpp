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
#include <WebKit/WKDownloadClient.h>
#include <WebKit/WKDownloadRef.h>
#include <WebKit/WKFramePolicyListener.h>
#include <WebKit/WKNavigationActionRef.h>
#include <WebKit/WKNavigationResponseRef.h>
#include <WebKit/WKPageNavigationClient.h>
#include <WebKit/WKURLRequest.h>
#include <WebKit/WKURLResponse.h>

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

// One web context for every tab: one network process, shared cookies and cache.
static WKContextRef sharedContext()
{
    static WKContextRef context = [] {
        WKContextConfigurationRef configuration = WKContextConfigurationCreate();
        WKContextRef c = WKContextCreateWithConfiguration(configuration);
        WKRelease(configuration);
        return c;
    }();
    return context;
}

WebArea::WebArea()
{
    setName("ask-web-area");
    m_context = sharedContext();
    WKPageConfigurationRef page = WKPageConfigurationCreate();
    WKPageConfigurationSetContext(page, m_context);
    // Without a GPU (a VM's virtio-gpu, llvmpipe) GBM cannot allocate: draw with the CPU.
    if (const char* software = getenv("ASK_SOFTWARE"); software && *software == '1') {
        WKPreferencesRef preferences = WKPreferencesCreate();
        WKPreferencesSetAcceleratedCompositingEnabled(preferences, false);
        WKPreferencesSetAcceleratedDrawingEnabled(preferences, false);
        WKPreferencesSetCanvasUsesAcceleratedDrawing(preferences, false);
        WKPreferencesSetAccelerated2DCanvasEnabled(preferences, false);
        WKPreferencesSetWebGLEnabled(preferences, false);
        WKPageConfigurationSetPreferences(page, preferences);
        WKRelease(preferences);
    }
    m_view = WKViewCreate(page, WKSize {800, 600});
    WKRelease(page);

    static WKViewClientV0 client {};
    client.base.version = 0;
    client.bufferCreated = &WebArea::bufferCreated;
    client.bufferDestroyed = &WebArea::bufferDestroyed;
    client.frame = &WebArea::frame;
    client.base.clientInfo = this;
    WKViewSetViewClient(m_view, &client.base);

    // What to show and what to save: pages the engine can display are shown; anything else,
    // attachments and <a download> links are saved to the Downloads folder.
    static WKPageNavigationClientV3 navigation {};
    navigation.base.version = 3;
    navigation.base.clientInfo = nullptr;
    navigation.decidePolicyForNavigationAction = [](WKPageRef, WKNavigationActionRef action, WKFramePolicyListenerRef listener,
                                                    WKTypeRef, const void*) {
        if (WKNavigationActionShouldPerformDownload(action))
            WKFramePolicyListenerDownload(listener);
        else
            WKFramePolicyListenerUse(listener);
    };
    navigation.decidePolicyForNavigationResponse = [](WKPageRef, WKNavigationResponseRef response,
                                                      WKFramePolicyListenerRef listener, WKTypeRef, const void*) {
        bool attachment = false;
        if (WKURLResponseRef r = WKNavigationResponseCopyResponse(response)) {
            attachment = WKURLResponseIsAttachment(r);
            WKRelease(r);
        }
        if (WKNavigationResponseCanShowMIMEType(response) && !attachment)
            WKFramePolicyListenerUse(listener);
        else
            WKFramePolicyListenerDownload(listener);
    };
    navigation.navigationActionDidBecomeDownload = [](WKPageRef, WKNavigationActionRef action, WKDownloadRef download,
                                                      const void*) {
        std::string url;
        if (WKURLRequestRef request = WKNavigationActionCopyRequest(action)) {
            if (WKURLRef u = WKURLRequestCopyURL(request)) {
                url = toString(WKURLCopyString(u));
                WKRelease(u);
            }
            WKRelease(request);
        }
        watchDownload(download, url);
    };
    navigation.navigationResponseDidBecomeDownload = [](WKPageRef, WKNavigationResponseRef response, WKDownloadRef download,
                                                        const void*) {
        std::string url;
        if (WKURLResponseRef r = WKNavigationResponseCopyResponse(response)) {
            if (WKURLRef u = WKURLResponseCopyURL(r)) {
                url = toString(WKURLCopyString(u));
                WKRelease(u);
            }
            WKRelease(r);
        }
        watchDownload(download, url);
    };
    navigation.contextMenuDidCreateDownload = [](WKPageRef, WKDownloadRef download, const void*) {
        watchDownload(download, {});
    };
    WKPageSetPageNavigationClient(WKViewGetPage(m_view), &navigation.base);
    WKViewSetInWindow(m_view, true);
    WKViewSetVisible(m_view, true);
    WKViewSetActive(m_view, true);
}

WebArea::~WebArea()
{
    for (auto& [id, buffer] : m_buffers) {
        if (buffer.mapped)
            munmap(buffer.mapped, buffer.mappedSize);
        if (buffer.fd >= 0)
            close(buffer.fd);
    }
    if (m_view)
        WKRelease(m_view);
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
        ++self->m_frames;
        self->requestPaint();
        if (self->onFrame)
            self->onFrame();
    }
    WKViewFrameDisplayed(view);
    WKViewReleaseBuffer(view, id, -1);
}

namespace {
// One download in flight: where it came from and what it is recorded as.
struct Transfer {
    WKDownloadRef download = nullptr;
    std::string url;
    WebArea::DownloadTarget target;
    bool decided = false;
};

void endTransfer(Transfer* t, bool ok)
{
    if (t->decided && WebArea::downloadFinished)
        WebArea::downloadFinished(t->target.id, ok);
    // The client stays set (it is called from inside it); WebKit sends nothing after the end.
    WKRelease(t->download);
    delete t;
}
} // namespace

void WebArea::watchDownload(WKDownloadRef download, const std::string& url)
{
    auto* transfer = new Transfer;
    transfer->download = download;
    WKRetain(download);
    transfer->url = url;
    if (transfer->url.empty()) {
        if (WKURLRequestRef request = WKDownloadCopyRequest(download)) {
            if (WKURLRef u = WKURLRequestCopyURL(request)) {
                transfer->url = toString(WKURLCopyString(u));
                WKRelease(u);
            }
            WKRelease(request);
        }
    }

    WKDownloadClientV0 client {};
    client.base.version = 0;
    client.base.clientInfo = transfer;
    client.decideDestinationWithResponse = [](WKDownloadRef, WKURLResponseRef response, WKStringRef suggested,
                                              const void* info) -> WKStringRef {
        auto* t = const_cast<Transfer*>(static_cast<const Transfer*>(info));
        std::string name;
        if (suggested) {
            WKRetain(suggested);  // toString releases what it is given
            name = toString(suggested);
        }
        if (name.empty() && response)
            name = toString(WKURLResponseCopySuggestedFilename(response));
        if (!WebArea::downloadPath)
            return nullptr;  // no destination: WebKit cancels the download
        t->target = WebArea::downloadPath(t->url, name);
        t->decided = !t->target.path.empty();
        return t->decided ? WKStringCreateWithUTF8CString(t->target.path.c_str()) : nullptr;
    };
    client.didWriteData = [](WKDownloadRef, long long, long long written, long long expected, const void* info) {
        auto* t = static_cast<const Transfer*>(info);
        if (t->decided && WebArea::downloadProgress)
            WebArea::downloadProgress(t->target.id, written, expected > 0 ? expected : 0);
    };
    client.didFinish = [](WKDownloadRef, const void* info) {
        endTransfer(const_cast<Transfer*>(static_cast<const Transfer*>(info)), true);
    };
    client.didFailWithError = [](WKDownloadRef, WKErrorRef, WKDataRef, const void* info) {
        endTransfer(const_cast<Transfer*>(static_cast<const Transfer*>(info)), false);
    };
    // WebKit copies the client structure.
    WKDownloadSetClient(download, &client.base);
}

void WebArea::load(const std::string& url)
{
    WKURLRef u = WKURLCreateWithUTF8CString(url.c_str());
    WKPageLoadURL(WKViewGetPage(m_view), u);
    WKRelease(u);
}

void WebArea::back() { WKPageGoBack(WKViewGetPage(m_view)); }
void WebArea::forward() { WKPageGoForward(WKViewGetPage(m_view)); }
void WebArea::reload() { WKPageReload(WKViewGetPage(m_view)); }
double WebArea::progress() const { return WKPageGetEstimatedProgress(WKViewGetPage(m_view)); }
bool WebArea::canGoBack() const { return WKPageCanGoBack(WKViewGetPage(m_view)); }
bool WebArea::canGoForward() const { return WKPageCanGoForward(WKViewGetPage(m_view)); }

void WebArea::setShown(bool shown)
{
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
    WKStringRef script = WKStringCreateWithUTF8CString("document.body ? document.body.innerText : ''");
    WKPageEvaluateJavaScriptInMainFrame(WKViewGetPage(m_view), script, new std::function<void(std::string)>(std::move(done)),
                                        scriptDone);
    WKRelease(script);
}

std::string WebArea::title() const
{
    return toString(WKPageCopyTitle(WKViewGetPage(m_view)));
}

std::string WebArea::url() const
{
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
    if (ui::Window* w = window())
        WKViewSetDeviceScaleFactor(m_view, w->scale());
    WKViewSetSize(m_view, WKSize {r.width, r.height});
}

void WebArea::paint(ui::Painter& painter)
{
    const ui::RectF r = localRect();
    painter.fillRect(r, ui::Color::rgb(0xFFFFFF));
    if (!m_image.isNull()) {
        const double scale = window() ? window()->scale() : 1.0;
        painter.save();
        painter.clip(r);  // a frame drawn for a wider area can still arrive after a resize
        painter.drawImage(m_image, {0, 0, m_image.width() / scale, m_image.height() / scale});
        painter.restore();
    }
}

void WebArea::sendMouse(int type, const ui::PointerEvent& event)
{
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
    if (onShortcut && onShortcut(event))
        return true;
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
    WKKeyboardEvent e {};
    e.type = kWKEventKeyUp;
    e.keysym = event.key;
    e.keycode = event.keycode + 8;
    e.modifiers = modifiersOf(event.modifiers);
    e.timestamp = now();
    WKViewSendKeyboardEvent(m_view, &e);
    return true;
}

void WebArea::focusIn(ui::FocusReason) { WKViewSetFocused(m_view, true); }
void WebArea::focusOut() { WKViewSetFocused(m_view, false); }
