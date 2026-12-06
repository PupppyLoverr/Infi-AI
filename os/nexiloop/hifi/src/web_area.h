// Hi-Fi: one page, a WPE WebKit (cutefish-webkit) WKView shown in a toolkit view. The web
// process renders into buffers it shares with us; each frame is copied into an image the view
// paints, and that image is also the tab's picture for hover previews and while it sleeps.
//
// A WebArea can sleep: its page is closed (so its web process can end) and its address, title
// and last picture stay; load() or wake() bring it back. Pages of one profile share cookies and
// storage: "default", "private" (nothing kept, the window is locked), and one per agent space.
// Tabs of the same site are created next to each other so they share one web process; with
// shared page processes (settings "page_processes") every tab of a profile shares one.
#pragma once

#include <cstddef>
#include <WebKit/WKBase.h>
#include <WebKit/WKView.h>

#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <sys/types.h>
#include <vector>

#include "ui/image.h"
#include "ui/view.h"

class WebArea : public cutefish::ui::View
{
public:
    struct Options {
        std::string profile = "default";
        // A page of the same site: the new page shares its web process.
        WebArea* related = nullptr;
    };
    WebArea() : WebArea(Options()) {}
    explicit WebArea(Options options);
    ~WebArea() override;

    // ---- the page
    void load(const std::string& url);
    void back();
    void forward();
    void reload();
    void stop();
    void reloadFromOrigin();
    // Page zoom, 1 is 100 %; kept while the tab sleeps.
    void setZoom(double zoom);
    double zoom() const { return m_zoom; }
    // Find on the page: the next match (or the previous), highlighted; empty text clears it.
    void find(const std::string& text, bool backwards = false);
    // The page's prefers-color-scheme.
    void setDark(bool dark);
    std::string title() const;
    std::string url() const;
    double progress() const;
    bool canGoBack() const;
    bool canGoForward() const;
    const std::string& profile() const { return m_options.profile; }

    // ---- sleeping
    bool isAwake() const { return m_view != nullptr; }
    void sleep();
    void wake();
    // The web process (0 while asleep or not started).
    pid_t processId() const;
    // A tab in the background stops drawing.
    void setShown(bool shown);
    bool isShown() const { return m_shown; }
    uint64_t framesShown() const { return m_frames; }
    const cutefish::ui::Image& picture() const { return m_image; }

    // ---- sound
    bool playingAudio() const;
    void setMuted(bool muted);
    bool muted() const { return m_muted; }

    // ---- scripts
    // The page's visible text (document.body.innerText), handed to `done` on the loop.
    void pageText(std::function<void(std::string)> done);
    // Runs `script` in the page; the value it ends with is handed over as JSON (JSON.stringify),
    // or `ok` is false with the error's text.
    void evaluate(const std::string& script, std::function<void(bool ok, std::string json)> done);
    // Runs at the start of every page of this tab, before the page's own scripts.
    void addStartScript(const std::string& source);
    // Replaces every start script (pages loaded from now on run the new ones).
    void setStartScripts(const std::vector<std::string>& sources);

    // ---- what the page asks of us
    std::function<void()> onFrame;
    std::function<void()> onAudioChanged;
    // A link opened in a new window or tab (target=_blank, window.open, a middle click).
    std::function<void(const std::string& url, bool background)> onNewTab;
    // The link under the pointer, empty when there is none.
    std::function<void(const std::string& url)> onHoverLink;
    // window.webkit.messageHandlers.hifi.postMessage(value) from the page, as JSON.
    std::function<void(const std::string& json)> onMessage;
    struct Permission {
        std::string kind;    // "location", "notifications", "camera", "microphone", "camera and microphone", "screen"
        std::string origin;  // "https://example.com"
        std::function<void(bool allow)> answer;
    };
    std::function<void(const Permission&)> onPermission;
    struct Dialog {
        std::string kind;  // "alert", "confirm", "prompt", "leave"
        std::string message;
        std::string value; // the prompt's default
        std::string origin;
        std::function<void(bool ok, const std::string& value)> answer;
    };
    std::function<void(const Dialog&)> onDialog;
    // Asked first for each key pressed on the page: true keeps it from the page (Hi-Fi's own
    // shortcuts, which the page would otherwise swallow).
    std::function<bool(const cutefish::ui::KeyEvent&)> onShortcut;

    // ---- shared by every tab
    // Downloads. A response the page cannot show (or one sent as an attachment, or a link with
    // the download attribute) becomes a download: `downloadPath` picks the file (URL, server's
    // suggested name) and returns the id it is recorded under with the path, `downloadProgress`
    // follows it, and `downloadFinished` ends it.
    struct DownloadTarget {
        int64_t id = 0;
        std::string path;
    };
    static inline std::function<DownloadTarget(const std::string& url, const std::string& suggested)> downloadPath;
    static inline std::function<void(int64_t id, int64_t written, int64_t expected)> downloadProgress;
    static inline std::function<void(int64_t id, bool ok)> downloadFinished;
    // hifi:// pages: fills the type and body for an address; false is "not found".
    static inline std::function<bool(const std::string& url, std::string& mime, std::string& body)> internalPage;
    // The content rules (blocker.h) every page uses; compiled once and kept, given again when
    // the settings change. Empty turns blocking off.
    static void setContentRules(const std::string& json);
    // Memory: "small" keeps the least in caches.
    static void setCacheModel(const std::string& model);
    // Whether the tabs of one profile share one web process (memory_policy.h,
    // sharesPageProcesses). Decided once, before the first page: the engine's process swapping
    // is set up with it.
    static void setSharedPageProcesses(bool shared);
    static bool sharedPageProcesses();
    // Empties a profile's caches, or with siteData its cookies and stored site data as well.
    static void clearData(const std::string& profile, bool siteData);
    // Every page there is, awake or asleep.
    static const std::set<WebArea*>& all();
    // Cookies of `site` (and below) from one profile to another: an agent space signed in as
    // the user, for that site only.
    static void shareLogins(const std::string& site, const std::string& fromProfile, const std::string& toProfile,
                            std::function<void(int copied)> done);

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

    // Input sent on an agent's behalf, in page coordinates.
    void clickAt(double x, double y);
    void typeText(const std::string& text);
    void pressKey(uint32_t keysym, uint32_t modifiers = 0);

    std::string lastTitle, lastUrl;  // what the sidebar and history last saw
    bool opened = false;             // an address was put to it (it is not a blank new tab)
    int64_t tabId = 0;               // the session's id for it

private:
    struct Buffer {
        WKViewBufferType type = kWKViewBufferTypeSharedMemory;
        uint32_t width = 0, height = 0, stride = 0, fourcc = 0;
        const uint8_t* data = nullptr;
        void* mapped = nullptr;
        size_t mappedSize = 0;
        int fd = -1;
    };
    void createView();
    void destroyView();
    void applyContentRules();
    static void bufferCreated(WKViewRef, const WKViewBuffer*, const void*);
    static void bufferDestroyed(WKViewRef, uint64_t, const void*);
    static void frame(WKViewRef, uint64_t, const WKRect*, size_t, int, const void*);
    void sendMouse(int type, const cutefish::ui::PointerEvent& event);
    static void watchDownload(WKDownloadRef download, const std::string& url);

    Options m_options;
    WKContextRef m_context = nullptr;
    WKViewRef m_view = nullptr;
    WKUserContentControllerRef m_content = nullptr;
    std::vector<std::string> m_startScripts;
    std::map<uint64_t, Buffer> m_buffers;
    cutefish::ui::Image m_image;
    // Pixels of m_image per pixel of the page: 1, or 0.5 for a sleeping tab's halved picture.
    double m_imageScale = 1;
    uint64_t m_frames = 0;
    uint16_t m_buttons = 0;
    bool m_shown = true;
    bool m_muted = false;
    bool m_filterApplied = false;
    bool m_dark = false;
    double m_zoom = 1;
    int64_t m_lastCrash = 0;
    std::string m_sleptUrl, m_sleptTitle;
    // Where the pointer last was: wheel events are hit-tested there.
    WKPoint m_pointer {0, 0};
};
