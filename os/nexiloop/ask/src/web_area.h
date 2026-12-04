// nexiloop Ask: a WPE WebKit (cutefish-webkit) WKView shown in a toolkit view. The web process
// renders into buffers it shares with us; each frame is copied into an image the view paints.
#pragma once

#include <cstddef>
#include <WebKit/WKBase.h>
#include <WebKit/WKView.h>
#include <WebKit/WKDownloadRef.h>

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
    // A download finished; the file is in the download folder and listed in downloads.tsv.
    std::function<void(const std::string& path)> onDownloadFinished;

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
    void startDownload(WKDownloadRef download) const;

    WKContextRef m_context = nullptr;
    WKViewRef m_view = nullptr;
    std::map<uint64_t, Buffer> m_buffers;
    std::map<WKDownloadRef, std::pair<std::string, std::string>> m_downloads; // path, source
    cutefish::ui::Image m_image;
    uint64_t m_frames = 0;
    uint16_t m_buttons = 0;
    // Where the pointer last was: wheel events are hit-tested there.
    WKPoint m_pointer {0, 0};
public:
    std::string lastTitle, lastUrl;  // what the tab bar and history last saw
    bool opened = false;              // an address was put to it (it is not a blank new tab)
};
