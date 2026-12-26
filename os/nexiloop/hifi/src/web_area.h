// Hi-Fi: a WPE WebKit (cutefish-webkit) WKView shown in a toolkit view. The web process
// renders into buffers it shares with us; each frame is copied into an image the view paints.
#pragma once

#include <cstddef>
#include <WebKit/WKBase.h>
#include <WebKit/WKView.h>

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>

#include "ui/image.h"
#include "ui/view.h"

// Where a tab keeps its cookies and site data: the user's shared store when both are unset.
struct WebOptions
{
    std::string profileDir;  // a store of its own in this directory (an isolated agent Space)
    bool ephemeral = false;  // a store that is never written to disk
    // A tab restored from the last session starts asleep, with this address and title.
    bool asleep = false;
    std::string url, title;
};

class WebArea : public cutefish::ui::View
{
public:
    explicit WebArea(WebOptions options = {});
    ~WebArea() override;

    // Pages made from now on share one web process per store (less memory; one page that
    // crashes takes the others with it, and they reload).
    static void setSharedProcess(bool shared);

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
    // Runs the script in the page; its string result (or "") goes to `done` on the loop.
    void evaluate(const std::string& script, std::function<void(std::string)> done);
    // A sleeping tab has no web page behind it: its last frame, address, title and session
    // history are kept, and wake() brings the page back.
    void sleep();
    void wake();
    bool sleeping() const { return !m_view; }
    // A new tab nothing was opened in: no web process is started for it until an address is.
    bool blank() const { return !m_view && !m_session && (m_sleepUrl.empty() || m_sleepUrl == "about:blank"); }
    bool asleep() const { return !m_view && !blank(); }
    // Cuts the page to a rounded card.
    void setCornerRadius(double radius) { m_radius = radius; }
    bool loading() const;
    // A rectangle of the page (CSS pixels) outlined over it: where an agent is about to act.
    void setHighlight(std::optional<cutefish::ui::RectF> rect, std::string label = {});
    uint64_t framesShown() const { return m_frames; }
    // The last frame drawn, as a PNG.
    bool savePng(const std::string& path) const { return !m_image.isNull() && m_image.savePng(path); }

    std::function<void()> onFrame;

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
    void revive();
    double m_radius = 0;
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

    void createView();
    void destroyView();

    WebOptions m_options;
    WKTypeRef m_session = nullptr;        // the session history of a sleeping tab
    std::string m_sleepUrl, m_sleepTitle;
    std::optional<cutefish::ui::RectF> m_highlight;
    std::string m_highlightLabel;
    WKContextRef m_context = nullptr;
    WKViewRef m_view = nullptr;
    std::map<uint64_t, Buffer> m_buffers;
    cutefish::ui::Image m_image;
    int m_imageScale = 1;                 // 2 for a sleeping tab's half-size picture
    uint64_t m_frames = 0;
    uint16_t m_buttons = 0;
    // Where the pointer last was: wheel events are hit-tested there.
    WKPoint m_pointer {0, 0};
public:
    std::string lastTitle, lastUrl;  // what the tab bar and history last saw
    bool opened = false;              // an address was put to it (it is not a blank new tab)
    bool pinned = false;
    double lastShown = 0;             // monotonic seconds when it was last the current tab
};
