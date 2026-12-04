// nexiloop Ask: a WPE WebKit (cutefish-webkit) WKView shown in a toolkit view. The web process
// renders into buffers it shares with us; each frame is copied into an image the view paints.
#pragma once

#include <cstddef>
#include <WebKit/WKBase.h>
#include <WebKit/WKView.h>

#include <cstdint>
#include <functional>
#include <map>
#include <string>

#include "ui/image.h"
#include "ui/view.h"

class WebArea : public cutefish::ui::View
{
public:
    WebArea();
    ~WebArea() override;

    void load(const std::string& url);
    void back();
    void forward();
    void reload();
    std::string title() const;
    std::string url() const;
    double progress() const;
    bool canGoBack() const;
    bool canGoForward() const;
    // The page's visible text (document.body.innerText), handed to `done` on the loop.
    void pageText(std::function<void(std::string)> done);
    // A tab in the background stops drawing.
    void setShown(bool shown);
    uint64_t framesShown() const { return m_frames; }

    std::function<void()> onFrame;
    // Asked first for each key pressed on the page: true keeps it from the page (Ask's own
    // shortcuts, which the page would otherwise swallow).
    std::function<bool(const cutefish::ui::KeyEvent&)> onShortcut;

    // Downloads, shared by every tab. A response the page cannot show (or one sent as an
    // attachment, or a link with the download attribute) becomes a download: `downloadPath`
    // picks the file (URL, server's suggested name) and returns the id it is recorded under
    // with the path, `downloadProgress` follows it, and `downloadFinished` ends it.
    struct DownloadTarget {
        int64_t id = 0;
        std::string path;
    };
    static inline std::function<DownloadTarget(const std::string& url, const std::string& suggested)> downloadPath;
    static inline std::function<void(int64_t id, int64_t written, int64_t expected)> downloadProgress;
    static inline std::function<void(int64_t id, bool ok)> downloadFinished;

    bool acceptsPointer() const override { return true; }
    bool acceptsFocus() const override { return true; }
    void pointerPress(const cutefish::ui::PointerEvent& event) override;
    void pointerMove(const cutefish::ui::PointerEvent& event) override;
    void pointerRelease(const cutefish::ui::PointerEvent& event) override;
    void hoverMove(const cutefish::ui::PointerEvent& event) override;
    bool scroll(const cutefish::ui::ScrollEvent& event) override;
    bool keyPress(const cutefish::ui::KeyEvent& event) override;
    bool keyRelease(const cutefish::ui::KeyEvent& event) override;
    void focusIn(cutefish::ui::FocusReason) override;
    void focusOut() override;
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;

private:
    struct Buffer {
        WKViewBufferType type = kWKViewBufferTypeSharedMemory;
        uint32_t width = 0, height = 0, stride = 0, fourcc = 0;
        const uint8_t* data = nullptr;
        void* mapped = nullptr;
        size_t mappedSize = 0;
        int fd = -1;
    };
    static void bufferCreated(WKViewRef, const WKViewBuffer*, const void*);
    static void bufferDestroyed(WKViewRef, uint64_t, const void*);
    static void frame(WKViewRef, uint64_t, const WKRect*, size_t, int, const void*);
    void sendMouse(int type, const cutefish::ui::PointerEvent& event);
    static void watchDownload(WKDownloadRef download, const std::string& url);

    WKContextRef m_context = nullptr;
    WKViewRef m_view = nullptr;
    std::map<uint64_t, Buffer> m_buffers;
    cutefish::ui::Image m_image;
    uint64_t m_frames = 0;
    uint16_t m_buttons = 0;
    // Where the pointer last was: wheel events are hit-tested there.
    WKPoint m_pointer {0, 0};
public:
    std::string lastTitle, lastUrl;  // what the tab bar and history last saw
    bool opened = false;              // an address was put to it (it is not a blank new tab)
};
