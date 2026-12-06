#include "web_area.h"

#include <WebKit/WKContext.h>
#include <WebKit/WKContextConfigurationRef.h>
#include <WebKit/WKDownloadClient.h>
#include <WebKit/WKDownloadRef.h>
#include <WebKit/WKFrameInfoRef.h>
#include <WebKit/WKFramePolicyListener.h>
#include <WebKit/WKGeolocationPermissionRequest.h>
#include <WebKit/WKHTTPCookieStoreRef.h>
#include <WebKit/WKHitTestResult.h>
#include <WebKit/WKNavigationActionRef.h>
#include <WebKit/WKNavigationResponseRef.h>
#include <WebKit/WKNotificationPermissionRequest.h>
#include <WebKit/WKArray.h>
#include <WebKit/WKPage.h>
#include <WebKit/WKPageConfigurationRef.h>
#include <WebKit/WKPageNavigationClient.h>
#include <WebKit/WKPagePrivate.h>
#include <WebKit/WKPageUIClient.h>
#include <WebKit/WKPreferencesRef.h>
#include <WebKit/WKPreferencesRefPrivate.h>
#include <WebKit/WKScriptMessageRef.h>
#include <WebKit/WKSecurityOriginRef.h>
#include <WebKit/WKString.h>
#include <WebKit/WKType.h>
#include <WebKit/WKURL.h>
#include <WebKit/WKURLRequest.h>
#include <WebKit/WKURLResponse.h>
#include <WebKit/WKURLSchemeHandler.h>
#include <WebKit/WKUserContentControllerRef.h>
#include <WebKit/WKUserContentExtensionStoreRef.h>
#include <WebKit/WKUserMediaPermissionRequest.h>
#include <WebKit/WKUserScriptRef.h>
#include <WebKit/WKWebsiteDataStoreConfigurationRef.h>
#include <WebKit/WKWebsiteDataStoreRef.h>

#include <poll.h>
#include <sys/mman.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <memory>
#include <vector>

#include "base/event_loop.h"
#include "base/json.h"
#include "blocker.h"
#include "memory_policy.h"
#include "paths.h"
#include "ui/event.h"
#include "ui/painter.h"
#include "ui/window.h"

using namespace cutefish;
namespace json = cutefish::base::json;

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

// Takes ownership of `s`.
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

// Does not take ownership.
std::string peekString(WKStringRef s)
{
    if (!s)
        return {};
    WKRetain(s);
    return toString(s);
}

std::string urlString(WKURLRef u)
{
    if (!u)
        return {};
    std::string s = toString(WKURLCopyString(u));
    WKRelease(u);
    return s;
}

std::string originString(WKSecurityOriginRef origin)
{
    return origin ? toString(WKSecurityOriginCopyToString(origin)) : std::string();
}

// DRM fourcc for XRGB8888 / ARGB8888 (B, G, R, X/A bytes in memory).
constexpr uint32_t kXrgb8888 = 0x34325258;
constexpr uint32_t kArgb8888 = 0x34325241;

std::set<WebArea*>& registry()
{
    static std::set<WebArea*> s;
    return s;
}

std::string g_cacheModel = "small";
bool g_sharedPageProcesses = false;
bool g_contextCreated = false;

// One web context for every tab: one network process per profile, and one web process per site
// group, or with shared page processes one per profile. Small caches unless asked otherwise
// (settings "cache").
WKContextRef sharedContext()
{
    static WKContextRef context = [] {
        g_contextCreated = true;
        WKContextConfigurationRef configuration = WKContextConfigurationCreate();
        // No spare web processes: one started ahead for the next page (prewarming) and ones kept
        // after their pages closed (the process cache) each cost a whole web process.
        WKContextConfigurationSetPrewarmsProcessesAutomatically(configuration, false);
        WKContextConfigurationSetUsesWebProcessCache(configuration, false);
        // Shared: a page stays in its process when it goes to another site, and a new tab joins
        // a page of its profile (createView), so one process serves every tab of the profile.
        if (g_sharedPageProcesses)
            WKContextConfigurationSetProcessSwapsOnNavigation(configuration, false);
        WKContextRef c = WKContextCreateWithConfiguration(configuration);
        WKRelease(configuration);
        WKContextSetProcessModel(c, kWKProcessModelMultipleSecondaryProcesses);
        return c;
    }();
    return context;
}

void applyCacheModel()
{
    WKContextSetCacheModel(sharedContext(), g_cacheModel == "large"    ? kWKCacheModelPrimaryWebBrowser
                                            : g_cacheModel == "normal" ? kWKCacheModelDocumentBrowser
                                                                       : kWKCacheModelDocumentViewer);
}

WKStringRef wk(const std::string& s) { return WKStringCreateWithUTF8CString(s.c_str()); }

// Each profile keeps its cookies and storage in a folder of its own under
// ~/.local/share/hi-fi/profiles; "default" is WebKit's own default store (where Ask kept the
// user's logins), "private" keeps nothing.
WKWebsiteDataStoreRef dataStore(const std::string& profile)
{
    static std::map<std::string, WKWebsiteDataStoreRef> stores;
    if (auto it = stores.find(profile); it != stores.end())
        return it->second;
    WKWebsiteDataStoreRef store = nullptr;
    if (profile == "default") {
        store = WKWebsiteDataStoreGetDefaultDataStore();
        WKRetain(store);
    } else if (profile == "private" || profile.rfind("private-", 0) == 0) {
        store = WKWebsiteDataStoreCreateNonPersistentDataStore();
    } else {
        std::string safe;
        for (char c : profile)
            safe += std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' ? c : '_';
        const std::string dir = hifi::dataDir() + "/profiles/" + safe;
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        WKWebsiteDataStoreConfigurationRef c = WKWebsiteDataStoreConfigurationCreate();
        const auto set = [&](void (*f)(WKWebsiteDataStoreConfigurationRef, WKStringRef), const char* sub) {
            WKStringRef s = wk(dir + "/" + sub);
            f(c, s);
            WKRelease(s);
        };
        set(WKWebsiteDataStoreConfigurationSetNetworkCacheDirectory, "cache");
        set(WKWebsiteDataStoreConfigurationSetIndexedDBDatabaseDirectory, "indexeddb");
        set(WKWebsiteDataStoreConfigurationSetLocalStorageDirectory, "localstorage");
        set(WKWebsiteDataStoreConfigurationSetCacheStorageDirectory, "cachestorage");
        set(WKWebsiteDataStoreConfigurationSetGeneralStorageDirectory, "storage");
        set(WKWebsiteDataStoreConfigurationSetMediaKeysStorageDirectory, "mediakeys");
        set(WKWebsiteDataStoreConfigurationSetResourceLoadStatisticsDirectory, "itp");
        set(WKWebsiteDataStoreConfigurationSetServiceWorkerRegistrationDirectory, "serviceworkers");
        set(WKWebsiteDataStoreConfigurationSetCookieStorageFile, "cookies.sqlite");
        store = WKWebsiteDataStoreCreateWithConfiguration(c);
        WKRelease(c);
    }
    stores[profile] = store;
    return store;
}

// The compiled content rules every page's controller gets.
WKUserContentFilterRef g_filter = nullptr;
std::string g_rulesId;

// hifi:// pages.
void startInternal(WKURLSchemeTaskRef task, const void*)
{
    std::string url;
    if (WKURLRequestRef r = WKURLSchemeTaskCopyRequest(task)) {
        url = urlString(WKURLRequestCopyURL(r));
        WKRelease(r);
    }
    std::string mime = "text/html", body;
    const bool found = WebArea::internalPage && WebArea::internalPage(url, mime, body);
    if (!found) {
        mime = "text/html";
        body = "<!doctype html><meta charset=utf-8><title>Not found</title><body style='font:15px system-ui;"
               "padding:48px;color:#666'>Hi-Fi has no page at this address.</body>";
    }
    WKURLSchemeTaskDidReceiveResponse(task, mime.c_str(), int64_t(body.size()), "utf-8", found ? 200 : 404);
    WKURLSchemeTaskDidReceiveData(task, body.data(), body.size());
    WKURLSchemeTaskDidFinish(task);
}
void stopInternal(WKURLSchemeTaskRef, const void*) {}
} // namespace

const std::set<WebArea*>& WebArea::all() { return registry(); }

void WebArea::setCacheModel(const std::string& model)
{
    g_cacheModel = model;
    applyCacheModel();
}

void WebArea::setSharedPageProcesses(bool shared)
{
    // The engine's process swapping is set when the context is made: later changes wait for a
    // restart.
    if (!g_contextCreated)
        g_sharedPageProcesses = shared;
}

bool WebArea::sharedPageProcesses() { return g_sharedPageProcesses; }

void WebArea::setContentRules(const std::string& rules)
{
    if (rules.empty()) {
        g_rulesId.clear();
        if (g_filter)
            WKRelease(g_filter);
        g_filter = nullptr;
        for (WebArea* w : registry())
            w->applyContentRules();
        return;
    }
    const std::string id = hifi::rulesIdentifier(rules);
    if (id == g_rulesId)
        return;
    g_rulesId = id;
    const std::string dir = std::string(getenv("XDG_CACHE_HOME") && *getenv("XDG_CACHE_HOME")
                                                ? getenv("XDG_CACHE_HOME")
                                                : (hifi::homeDir() + "/.cache").c_str()) +
                            "/hi-fi/rules";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    static WKUserContentExtensionStoreRef store = nullptr;
    if (!store) {
        WKStringRef path = wk(dir);
        store = WKUserContentExtensionStoreCreate(path);
        WKRelease(path);
    }
    struct Job {
        std::string id;
        std::string rules;
    };
    auto* job = new Job {id, rules};
    // Looked up first: a list compiled before is used as it is.
    WKStringRef ident = wk(id);
    WKUserContentExtensionStoreLookup(store, ident, job, [](WKUserContentFilterRef filter, WKUserContentExtensionStoreResult, void* ctx) {
        auto* j = static_cast<Job*>(ctx);
        const auto use = [](Job* j, WKUserContentFilterRef f) {
            if (f && j->id == g_rulesId) {
                WKRetain(f);
                if (g_filter)
                    WKRelease(g_filter);
                g_filter = f;
                for (WebArea* w : registry())
                    w->applyContentRules();
                std::fprintf(stderr, "hi-fi: content rules %s ready\n", j->id.c_str());
            }
            delete j;
        };
        if (filter) {
            use(j, filter);
            return;
        }
        WKStringRef ident2 = wk(j->id);
        WKStringRef source = wk(j->rules);
        WKUserContentExtensionStoreCompile(store, ident2, source, j, [](WKUserContentFilterRef f, WKUserContentExtensionStoreResult result, void* ctx2) {
            auto* j2 = static_cast<Job*>(ctx2);
            if (!f)
                std::fprintf(stderr, "hi-fi: content rules did not compile (%d)\n", int(result));
            if (f && j2->id == g_rulesId) {
                WKRetain(f);
                if (g_filter)
                    WKRelease(g_filter);
                g_filter = f;
                for (WebArea* w : registry())
                    w->applyContentRules();
                std::fprintf(stderr, "hi-fi: content rules %s compiled\n", j2->id.c_str());
            }
            delete j2;
        });
        WKRelease(ident2);
        WKRelease(source);
        (void)use;
    });
    WKRelease(ident);
}

void WebArea::applyContentRules()
{
    if (!m_content)
        return;
    WKUserContentControllerRemoveAllUserContentFilters(m_content);
    m_filterApplied = false;
    if (g_filter) {
        WKUserContentControllerAddUserContentFilter(m_content, g_filter);
        m_filterApplied = true;
    }
}

WebArea::WebArea(Options options)
    : m_options(std::move(options))
{
    setName("hifi-web-area");
    registry().insert(this);
    m_context = sharedContext();
    static bool cacheSet = false;
    if (!cacheSet) {
        applyCacheModel();
        cacheSet = true;
    }
    // No page yet: it is made when the tab first loads or wakes, so tabs that are only listed
    // cost nothing.
}

WebArea::~WebArea()
{
    registry().erase(this);
    destroyView();
}

void WebArea::createView()
{
    if (m_view)
        return;
    WKPageConfigurationRef page = WKPageConfigurationCreate();
    WKPageConfigurationSetContext(page, m_context);
    WKPageConfigurationSetWebsiteDataStore(page, dataStore(m_options.profile));
    WebArea* related = nullptr;
    if (m_options.related && m_options.related != this && m_options.related->m_view &&
        registry().count(m_options.related) && m_options.related->profile() == profile())
        related = m_options.related;
    m_options.related = nullptr;  // only for the first page
    // Shared page processes: join a page of the same profile, one whose process runs if there is
    // one. Profiles never share: a process keeps one profile's cookies and storage.
    if (!related && g_sharedPageProcesses) {
        for (WebArea* other : registry()) {
            if (other == this || !other->m_view || other->profile() != profile())
                continue;
            related = other;
            if (other->processId() > 0)
                break;
        }
    }
    if (related)
        WKPageConfigurationSetRelatedPage(page, WKViewGetPage(related->m_view));

    m_content = WKUserContentControllerCreate();
    for (const std::string& source : m_startScripts) {
        WKStringRef s = wk(source);
        WKUserScriptRef script = WKUserScriptCreateWithSource(s, kWKInjectAtDocumentStart, true);
        WKUserContentControllerAddUserScript(m_content, script);
        WKRelease(script);
        WKRelease(s);
    }
    WKStringRef name = wk("hifi");
    WKUserContentControllerAddScriptMessageHandler(m_content, name, [](WKScriptMessageRef message, WKCompletionListenerRef reply, const void* info) {
        auto* self = const_cast<WebArea*>(static_cast<const WebArea*>(info));
        std::string body;
        WKTypeRef b = WKScriptMessageGetBody(message);
        if (b && WKGetTypeID(b) == WKStringGetTypeID())
            body = peekString(static_cast<WKStringRef>(b));
        if (reply)
            WKCompletionListenerComplete(reply, nullptr);
        if (registry().count(self) && self->onMessage && !body.empty())
            base::EventLoop::current()->post([self, body] {
                if (registry().count(self) && self->onMessage)
                    self->onMessage(body);
            });
    }, this);
    WKRelease(name);
    WKPageConfigurationSetUserContentController(page, m_content);
    applyContentRules();

    static WKURLSchemeHandlerClientV0 scheme {};
    scheme.base.version = 0;
    scheme.startTask = startInternal;
    scheme.stopTask = stopInternal;
    WKPageConfigurationSetURLSchemeHandler(page, "hifi", &scheme.base);

    // Without a GPU (a VM's virtio-gpu, llvmpipe) GBM cannot allocate: draw with the CPU.
    WKPreferencesRef preferences = WKPreferencesCreate();
    const char* software = getenv("HIFI_SOFTWARE");
    if (!software)
        software = getenv("ASK_SOFTWARE");  // the name before Hi-Fi
    if (software && *software == '1') {
        WKPreferencesSetAcceleratedCompositingEnabled(preferences, false);
        WKPreferencesSetAcceleratedDrawingEnabled(preferences, false);
        WKPreferencesSetCanvasUsesAcceleratedDrawing(preferences, false);
        WKPreferencesSetAccelerated2DCanvasEnabled(preferences, false);
        WKPreferencesSetWebGLEnabled(preferences, false);
        // Without this the page process still makes a GL context (llvmpipe here) to draw each
        // frame and reads it back to shared memory, so each page process holds a context, its
        // shaders and LLVM. Off, the page draws with the CPU straight into shared memory.
        WKStringRef hardware = WKStringCreateWithUTF8CString("HardwareAccelerationEnabled");
        WKPreferencesSetInternalDebugFeatureForKey(preferences, false, hardware);
        WKRelease(hardware);
    }
    WKPageConfigurationSetPreferences(page, preferences);
    WKRelease(preferences);
    // A tab in the background that keeps a core busy is ended (it reloads when shown).
    WKPageConfigurationSetBackgroundCPULimit(page, 0.5);

    m_view = WKViewCreate(page, WKSize {std::max(1.0, localRect().width), std::max(1.0, localRect().height)});
    WKRelease(page);

    WKViewClientV0 client {};
    client.base.version = 0;
    client.bufferCreated = &WebArea::bufferCreated;
    client.bufferDestroyed = &WebArea::bufferDestroyed;
    client.frame = &WebArea::frame;
    client.base.clientInfo = this;
    WKViewSetViewClient(m_view, &client.base);

    // What to show and what to save: pages the engine can display are shown; anything else,
    // attachments and <a download> links are saved to the Downloads folder.
    WKPageNavigationClientV3 navigation {};
    navigation.base.version = 3;
    navigation.base.clientInfo = this;
    navigation.decidePolicyForNavigationAction = [](WKPageRef, WKNavigationActionRef action, WKFramePolicyListenerRef listener,
                                                    WKTypeRef, const void* info) {
        auto* self = const_cast<WebArea*>(static_cast<const WebArea*>(info));
        // Ctrl-click and middle-click open in a new tab behind this one.
        const bool middle = WKNavigationActionGetMouseButton(action) == kWKEventMouseButtonMiddleButton;
        const bool ctrl = WKNavigationActionGetModifiers(action) & (kWKEventModifiersControlKey | kWKEventModifiersMetaKey);
        if ((middle || ctrl) && self->onNewTab) {
            std::string url;
            if (WKURLRequestRef r = WKNavigationActionCopyRequest(action)) {
                url = urlString(WKURLRequestCopyURL(r));
                WKRelease(r);
            }
            if (!url.empty()) {
                WKFramePolicyListenerIgnore(listener);
                base::EventLoop::current()->post([self, url] {
                    if (registry().count(self) && self->onNewTab)
                        self->onNewTab(url, true);
                });
                return;
            }
        }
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
            url = urlString(WKURLRequestCopyURL(request));
            WKRelease(request);
        }
        watchDownload(download, url);
    };
    navigation.navigationResponseDidBecomeDownload = [](WKPageRef, WKNavigationResponseRef response, WKDownloadRef download,
                                                        const void*) {
        std::string url;
        if (WKURLResponseRef r = WKNavigationResponseCopyResponse(response)) {
            url = urlString(WKURLResponseCopyURL(r));
            WKRelease(r);
        }
        watchDownload(download, url);
    };
    navigation.contextMenuDidCreateDownload = [](WKPageRef, WKDownloadRef download, const void*) {
        watchDownload(download, {});
    };
    navigation.didFailProvisionalNavigation = [](WKPageRef page, WKNavigationRef, WKErrorRef, WKTypeRef, const void*) {
        if (getenv("HIFI_DEBUG"))
            std::fprintf(stderr, "hi-fi: a page did not load (%s)\n", urlString(WKPageCopyActiveURL(page)).c_str());
    };
    navigation.didFinishNavigation = [](WKPageRef page, WKNavigationRef, WKTypeRef, const void*) {
        if (getenv("HIFI_DEBUG"))
            std::fprintf(stderr, "hi-fi: loaded %s\n", urlString(WKPageCopyActiveURL(page)).c_str());
    };
    // The web process went (it crashed, or was killed for memory): the page loads again once,
    // so a tab never stays blank.
    navigation.webProcessDidTerminate = [](WKPageRef page, WKProcessTerminationReason reason, const void* info) {
        auto* self = const_cast<WebArea*>(static_cast<const WebArea*>(info));
        std::fprintf(stderr, "hi-fi: a web process ended (reason %d)\n", int(reason));
        if (!registry().count(self))
            return;
        const int64_t now = int64_t(time(nullptr));
        if (now - self->m_lastCrash < 30)
            return;  // twice in a row: leave it for the user to reload
        self->m_lastCrash = now;
        WKPageReload(page);
    };
    WKPageSetPageNavigationClient(WKViewGetPage(m_view), &navigation.base);

    WKPageUIClientV19 ui {};
    ui.base.version = 19;
    ui.base.clientInfo = this;
    ui.createNewPage = [](WKPageRef, WKPageConfigurationRef, WKNavigationActionRef action, WKWindowFeaturesRef,
                          const void* info) -> WKPageRef {
        auto* self = const_cast<WebArea*>(static_cast<const WebArea*>(info));
        std::string url;
        if (WKURLRequestRef r = WKNavigationActionCopyRequest(action)) {
            url = urlString(WKURLRequestCopyURL(r));
            WKRelease(r);
        }
        const bool background = WKNavigationActionGetMouseButton(action) == kWKEventMouseButtonMiddleButton;
        if (!url.empty() && url != "about:blank")
            base::EventLoop::current()->post([self, url, background] {
                if (registry().count(self) && self->onNewTab)
                    self->onNewTab(url, background);
            });
        return nullptr;
    };
    ui.mouseDidMoveOverElement = [](WKPageRef, WKHitTestResultRef hit, WKEventModifiers, WKTypeRef, const void* info) {
        auto* self = const_cast<WebArea*>(static_cast<const WebArea*>(info));
        const std::string link = hit ? urlString(WKHitTestResultCopyAbsoluteLinkURL(hit)) : std::string();
        if (self->onHoverLink)
            self->onHoverLink(link);
    };
    ui.isPlayingAudioDidChange = [](WKPageRef, const void* info) {
        auto* self = const_cast<WebArea*>(static_cast<const WebArea*>(info));
        if (self->onAudioChanged)
            base::EventLoop::current()->post([self] {
                if (registry().count(self) && self->onAudioChanged)
                    self->onAudioChanged();
            });
    };
    ui.decidePolicyForGeolocationPermissionRequest = [](WKPageRef, WKFrameRef, WKSecurityOriginRef origin,
                                                         WKGeolocationPermissionRequestRef request, const void* info) {
        auto* self = const_cast<WebArea*>(static_cast<const WebArea*>(info));
        if (!self->onPermission) {
            WKGeolocationPermissionRequestDeny(request);
            return;
        }
        WKRetain(request);
        self->onPermission({"location", originString(origin), [request](bool allow) {
                                if (allow)
                                    WKGeolocationPermissionRequestAllow(request);
                                else
                                    WKGeolocationPermissionRequestDeny(request);
                                WKRelease(request);
                            }});
    };
    ui.decidePolicyForNotificationPermissionRequest = [](WKPageRef, WKSecurityOriginRef origin,
                                                          WKNotificationPermissionRequestRef request, const void* info) {
        auto* self = const_cast<WebArea*>(static_cast<const WebArea*>(info));
        if (!self->onPermission) {
            WKNotificationPermissionRequestDeny(request);
            return;
        }
        WKRetain(request);
        self->onPermission({"notifications", originString(origin), [request](bool allow) {
                                if (allow)
                                    WKNotificationPermissionRequestAllow(request);
                                else
                                    WKNotificationPermissionRequestDeny(request);
                                WKRelease(request);
                            }});
    };
    ui.decidePolicyForUserMediaPermissionRequest = [](WKPageRef, WKFrameRef, WKSecurityOriginRef, WKSecurityOriginRef top,
                                                       WKUserMediaPermissionRequestRef request, const void* info) {
        auto* self = const_cast<WebArea*>(static_cast<const WebArea*>(info));
        const bool camera = WKUserMediaPermissionRequestRequiresCameraCapture(request);
        const bool mic = WKUserMediaPermissionRequestRequiresMicrophoneCapture(request);
        const bool screen = WKUserMediaPermissionRequestRequiresDisplayCapture(request);
        const std::string kind = screen ? "screen" : camera && mic ? "camera and microphone" : camera ? "camera" : "microphone";
        if (!self->onPermission) {
            WKUserMediaPermissionRequestDeny(request, kWKPermissionDenied);
            return;
        }
        WKRetain(request);
        self->onPermission({kind, originString(top), [request](bool allow) {
                                if (allow) {
                                    const auto first = [](WKArrayRef a) -> WKStringRef {
                                        WKStringRef s = a && WKArrayGetSize(a) ? static_cast<WKStringRef>(WKArrayGetItemAtIndex(a, 0)) : nullptr;
                                        return s;
                                    };
                                    WKArrayRef audio = WKUserMediaPermissionRequestAudioDeviceUIDs(request);
                                    WKArrayRef video = WKUserMediaPermissionRequestVideoDeviceUIDs(request);
                                    WKUserMediaPermissionRequestAllow(request, first(audio), first(video));
                                    if (audio)
                                        WKRelease(audio);
                                    if (video)
                                        WKRelease(video);
                                } else {
                                    WKUserMediaPermissionRequestDeny(request, kWKPermissionDenied);
                                }
                                WKRelease(request);
                            }});
    };
    ui.runJavaScriptAlert = [](WKPageRef, WKStringRef text, WKFrameRef, WKSecurityOriginRef origin,
                               WKPageRunJavaScriptAlertResultListenerRef listener, const void* info) {
        auto* self = const_cast<WebArea*>(static_cast<const WebArea*>(info));
        WKRetain(listener);
        const auto answer = [listener](bool, const std::string&) {
            WKPageRunJavaScriptAlertResultListenerCall(listener);
            WKRelease(listener);
        };
        if (!self->onDialog)
            return answer(true, {});
        self->onDialog({"alert", peekString(text), {}, originString(origin), answer});
    };
    ui.runJavaScriptConfirm = [](WKPageRef, WKStringRef text, WKFrameRef, WKSecurityOriginRef origin,
                                 WKPageRunJavaScriptConfirmResultListenerRef listener, const void* info) {
        auto* self = const_cast<WebArea*>(static_cast<const WebArea*>(info));
        WKRetain(listener);
        const auto answer = [listener](bool ok, const std::string&) {
            WKPageRunJavaScriptConfirmResultListenerCall(listener, ok);
            WKRelease(listener);
        };
        if (!self->onDialog)
            return answer(false, {});
        self->onDialog({"confirm", peekString(text), {}, originString(origin), answer});
    };
    ui.runJavaScriptPrompt = [](WKPageRef, WKStringRef text, WKStringRef value, WKFrameRef, WKSecurityOriginRef origin,
                                WKPageRunJavaScriptPromptResultListenerRef listener, const void* info) {
        auto* self = const_cast<WebArea*>(static_cast<const WebArea*>(info));
        WKRetain(listener);
        const auto answer = [listener](bool ok, const std::string& v) {
            WKStringRef s = ok ? wk(v) : nullptr;
            WKPageRunJavaScriptPromptResultListenerCall(listener, s);
            if (s)
                WKRelease(s);
            WKRelease(listener);
        };
        if (!self->onDialog)
            return answer(false, {});
        self->onDialog({"prompt", peekString(text), peekString(value), originString(origin), answer});
    };
    ui.runBeforeUnloadConfirmPanel = [](WKPageRef, WKStringRef text, WKFrameRef,
                                        WKPageRunBeforeUnloadConfirmPanelResultListenerRef listener, const void* info) {
        auto* self = const_cast<WebArea*>(static_cast<const WebArea*>(info));
        WKRetain(listener);
        const auto answer = [listener](bool ok, const std::string&) {
            WKPageRunBeforeUnloadConfirmPanelResultListenerCall(listener, ok);
            WKRelease(listener);
        };
        if (!self->onDialog)
            return answer(true, {});
        self->onDialog({"leave", peekString(text), {}, {}, answer});
    };
    WKPageSetPageUIClient(WKViewGetPage(m_view), &ui.base);
    if (m_muted)
        WKPageSetMuted(WKViewGetPage(m_view), kWKMediaAudioMuted);

    WKViewSetInWindow(m_view, true);
    WKViewSetVisible(m_view, m_shown);
    WKViewSetActive(m_view, m_shown);
    if (window())
        WKViewSetDeviceScaleFactor(m_view, window()->scale());
    WKViewSetDarkAppearance(m_view, m_dark);
    if (m_zoom != 1)
        WKPageSetPageZoomFactor(WKViewGetPage(m_view), m_zoom);
    WKViewSetVisible(m_view, m_shown);
    WKViewSetActive(m_view, m_shown);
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
        WKPageRef page = WKViewGetPage(m_view);
        WKPageSetPageUIClient(page, nullptr);
        WKPageSetPageNavigationClient(page, nullptr);
        WKViewSetViewClient(m_view, nullptr);
        WKPageClose(page);
        WKRelease(m_view);
        m_view = nullptr;
    }
    if (m_content) {
        WKUserContentControllerRemoveAllUserMessageHandlers(m_content);
        WKRelease(m_content);
        m_content = nullptr;
    }
}

void WebArea::sleep()
{
    if (!m_view)
        return;
    m_sleptUrl = url();
    m_sleptTitle = title();
    destroyView();
    // The last picture stays, at half the size each way: a quarter of the memory.
    if (m_imageScale == 1 && m_image.width() >= 2 && m_image.height() >= 2) {
        hifi::Pixels half = hifi::halvePicture(m_image.bits(), m_image.width(), m_image.height());
        ui::Image smaller(half.width, half.height);
        std::copy(half.argb.begin(), half.argb.end(), smaller.bits());
        m_image = std::move(smaller);
        m_imageScale = 0.5;
    }
    requestPaint();
}

void WebArea::wake()
{
    if (m_view)
        return;
    createView();
    layout();
    if (!m_sleptUrl.empty() && m_sleptUrl != "about:blank")
        load(m_sleptUrl);
}

pid_t WebArea::processId() const { return m_view ? pid_t(WKPageGetProcessIdentifier(WKViewGetPage(m_view))) : 0; }

bool WebArea::playingAudio() const { return m_view && WKPageIsPlayingAudio(WKViewGetPage(m_view)); }

void WebArea::setMuted(bool muted)
{
    m_muted = muted;
    if (m_view)
        WKPageSetMuted(WKViewGetPage(m_view), muted ? kWKMediaAudioMuted : kWKMediaNoneMuted);
}

void WebArea::clearData(const std::string& profile, bool siteData)
{
    WKWebsiteDataStoreRef store = dataStore(profile);
    if (!store)
        return;
    WKWebsiteDataStoreRemoveNetworkCache(store, nullptr, [](void*) {});
    WKWebsiteDataStoreRemoveMemoryCaches(store, nullptr, [](void*) {});
    WKWebsiteDataStoreRemoveAllFetchCaches(store, nullptr, [](void*) {});
    if (!siteData)
        return;
    WKHTTPCookieStoreDeleteAllCookies(WKWebsiteDataStoreGetHTTPCookieStore(store), nullptr, [](void*) {});
    WKWebsiteDataStoreRemoveLocalStorage(store, nullptr, [](void*) {});
    WKWebsiteDataStoreRemoveAllIndexedDatabases(store, nullptr, [](void*) {});
    WKWebsiteDataStoreRemoveAllServiceWorkerRegistrations(store, nullptr, [](void*) {});
}

void WebArea::setStartScripts(const std::vector<std::string>& sources)
{
    m_startScripts.clear();
    if (m_content)
        WKUserContentControllerRemoveAllUserScripts(m_content);
    for (const std::string& s : sources)
        addStartScript(s);
}

void WebArea::addStartScript(const std::string& source)
{
    m_startScripts.push_back(source);
    if (m_content) {
        WKStringRef s = wk(source);
        WKUserScriptRef script = WKUserScriptCreateWithSource(s, kWKInjectAtDocumentStart, true);
        WKUserContentControllerAddUserScript(m_content, script);
        WKRelease(script);
        WKRelease(s);
    }
}

void WebArea::shareLogins(const std::string& site, const std::string& fromProfile, const std::string& toProfile,
                          std::function<void(int)> done)
{
    struct Job {
        std::string site;
        std::string to;
        std::function<void(int)> done;
    };
    auto* job = new Job {site, toProfile, std::move(done)};
    WKHTTPCookieStoreGetAllCookies(WKWebsiteDataStoreGetHTTPCookieStore(dataStore(fromProfile)), job,
                                   [](const WKHTTPCookie* cookies, size_t count, void* ctx) {
        std::unique_ptr<Job> j(static_cast<Job*>(ctx));
        WKHTTPCookieStoreRef to = WKWebsiteDataStoreGetHTTPCookieStore(dataStore(j->to));
        int copied = 0;
        for (size_t i = 0; i < count; ++i) {
            std::string domain = cookies[i].domain ? cookies[i].domain : "";
            if (!domain.empty() && domain[0] == '.')
                domain.erase(0, 1);
            const bool match = domain == j->site ||
                               (domain.size() > j->site.size() &&
                                domain.compare(domain.size() - j->site.size(), j->site.size(), j->site) == 0 &&
                                domain[domain.size() - j->site.size() - 1] == '.');
            if (!match)
                continue;
            WKHTTPCookieStoreSetCookie(to, &cookies[i], nullptr, [](void*) {});
            ++copied;
        }
        if (j->done)
            j->done(copied);
    });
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
            std::fprintf(stderr, "hi-fi: cannot map DMA-BUF %llu (modifier 0x%llx)\n",
                         (unsigned long long)b->identifier, (unsigned long long)b->modifier);
        } else {
            buffer.mapped = p;
            buffer.data = static_cast<const uint8_t*>(p) + b->offsets[0];
        }
    }
    std::fprintf(stderr, "hi-fi: buffer %llu %s %ux%u fourcc %08x\n", (unsigned long long)b->identifier,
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
        self->m_imageScale = 1;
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
    if (getenv("HIFI_DEBUG"))
        std::fprintf(stderr, "hi-fi: load %s (%gx%g)\n", url.c_str(), localRect().width, localRect().height);
    if (!m_view) {
        m_sleptUrl = url;
        createView();
        layout();
    }
    opened = true;
    WKURLRef u = WKURLCreateWithUTF8CString(url.c_str());
    WKPageLoadURL(WKViewGetPage(m_view), u);
    WKRelease(u);
}

void WebArea::back()
{
    wake();
    WKPageGoBack(WKViewGetPage(m_view));
}
void WebArea::forward()
{
    wake();
    WKPageGoForward(WKViewGetPage(m_view));
}
void WebArea::reload()
{
    if (!m_view)
        return wake();
    WKPageReload(WKViewGetPage(m_view));
}
void WebArea::stop()
{
    if (m_view)
        WKPageStopLoading(WKViewGetPage(m_view));
}
void WebArea::reloadFromOrigin()
{
    if (!m_view)
        return wake();
    WKPageReloadFromOrigin(WKViewGetPage(m_view));
}

void WebArea::setZoom(double zoom)
{
    m_zoom = std::clamp(zoom, 0.3, 5.0);
    if (m_view)
        WKPageSetPageZoomFactor(WKViewGetPage(m_view), m_zoom);
}

void WebArea::find(const std::string& text, bool backwards)
{
    if (!m_view)
        return;
    WKPageRef page = WKViewGetPage(m_view);
    if (text.empty()) {
        WKPageHideFindUI(page);
        return;
    }
    WKStringRef s = WKStringCreateWithUTF8CString(text.c_str());
    WKFindOptions options = kWKFindOptionsCaseInsensitive | kWKFindOptionsWrapAround | kWKFindOptionsShowHighlight |
                            kWKFindOptionsShowFindIndicator;
    if (backwards)
        options |= kWKFindOptionsBackwards;
    WKPageFindString(page, s, options, 1000);
    WKRelease(s);
}

void WebArea::setDark(bool dark)
{
    m_dark = dark;
    if (m_view)
        WKViewSetDarkAppearance(m_view, dark);
}

double WebArea::progress() const { return m_view ? WKPageGetEstimatedProgress(WKViewGetPage(m_view)) : 1.0; }
bool WebArea::canGoBack() const { return m_view && WKPageCanGoBack(WKViewGetPage(m_view)); }
bool WebArea::canGoForward() const { return m_view && WKPageCanGoForward(WKViewGetPage(m_view)); }

void WebArea::setShown(bool shown)
{
    m_shown = shown;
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
    if (result && WKGetTypeID(result) == WKStringGetTypeID())
        text = peekString(static_cast<WKStringRef>(result));
    (*done)(text);
}
} // namespace

void WebArea::pageText(std::function<void(std::string)> done)
{
    if (!m_view)
        return done({});
    WKStringRef script = WKStringCreateWithUTF8CString("document.body ? document.body.innerText : ''");
    WKPageEvaluateJavaScriptInMainFrame(WKViewGetPage(m_view), script, new std::function<void(std::string)>(std::move(done)),
                                        scriptDone);
    WKRelease(script);
}

void WebArea::evaluate(const std::string& script, std::function<void(bool, std::string)> done)
{
    if (!m_view)
        return done(false, "\"the tab is asleep\"");
    // The script runs as a function body's last expression would: its value is the result.
    const std::string wrapped =
            "(function(){try{const __r=(0,eval)(" + json::Value(script).serialize() +
            ");return JSON.stringify({ok:true,v:__r===undefined?null:__r});}catch(e){return JSON.stringify({ok:false,v:String(e&&e.message||e)});}})()";
    WKStringRef s = WKStringCreateWithUTF8CString(wrapped.c_str());
    auto* f = new std::function<void(std::string)>([done = std::move(done)](std::string text) {
        const std::optional<json::Value> v = json::Value::parse(text);
        if (!v || !v->isObject())
            return done(false, json::Value(text.empty() ? std::string("no result") : text).serialize());
        done((*v)["ok"].toBool(), (*v)["v"].serialize());
    });
    WKPageEvaluateJavaScriptInMainFrame(WKViewGetPage(m_view), s, f, scriptDone);
    WKRelease(s);
}

std::string WebArea::title() const
{
    if (!m_view)
        return m_sleptTitle.empty() ? lastTitle : m_sleptTitle;
    return toString(WKPageCopyTitle(WKViewGetPage(m_view)));
}

std::string WebArea::url() const
{
    if (!m_view)
        return m_sleptUrl.empty() ? lastUrl : m_sleptUrl;
    return urlString(WKPageCopyActiveURL(WKViewGetPage(m_view)));
}

void WebArea::layout()
{
    const ui::RectF r = localRect();
    if (!m_view)
        return;
    if (ui::Window* w = window())
        WKViewSetDeviceScaleFactor(m_view, w->scale());
    WKViewSetSize(m_view, WKSize {std::max(1.0, r.width), std::max(1.0, r.height)});
}

void WebArea::paint(ui::Painter& painter)
{
    const ui::RectF r = localRect();
    painter.fillRect(r, ui::Color::rgb(0xFFFFFF));
    if (!m_image.isNull()) {
        const double scale = window() ? window()->scale() : 1.0;
        painter.save();
        painter.clip(r);  // a frame drawn for a wider area can still arrive after a resize
        const double pixels = scale * m_imageScale;
        painter.drawImage(m_image, {0, 0, m_image.width() / pixels, m_image.height() / pixels});
        if (!m_view)  // asleep: the last picture, dimmed until it wakes
            painter.fillRect(r, ui::Color {255, 255, 255, 90});
        painter.restore();
    }
}

void WebArea::clickAt(double x, double y)
{
    if (!m_view)
        return;
    for (int type : {kWKEventMouseMove, kWKEventMouseDown, kWKEventMouseUp}) {
        WKMouseEvent e {};
        e.type = type;
        e.button = type == kWKEventMouseMove ? kWKEventMouseButtonNoButton : kWKEventMouseButtonLeftButton;
        e.buttons = type == kWKEventMouseDown ? kWKEventMouseButtonsLeft : 0;
        e.position = WKPoint {x, y};
        e.globalPosition = e.position;
        e.clickCount = 1;
        e.timestamp = now();
        WKViewSendMouseEvent(m_view, &e);
    }
}

void WebArea::pressKey(uint32_t keysym, uint32_t modifiers)
{
    if (!m_view)
        return;
    for (int type : {kWKEventKeyDown, kWKEventKeyUp}) {
        WKKeyboardEvent e {};
        e.type = type;
        e.keysym = keysym;
        e.modifiers = modifiersOf(modifiers);
        e.timestamp = now();
        WKViewSendKeyboardEvent(m_view, &e);
    }
}

void WebArea::typeText(const std::string& text)
{
    if (!m_view)
        return;
    // One key event per character, with the character as its text.
    for (size_t i = 0; i < text.size();) {
        size_t len = 1;
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c >= 0xF0) len = 4;
        else if (c >= 0xE0) len = 3;
        else if (c >= 0xC0) len = 2;
        const std::string ch = text.substr(i, len);
        i += len;
        WKKeyboardEvent e {};
        e.type = kWKEventKeyDown;
        e.keysym = ch == "\n" ? 0xff0d : (len == 1 ? c : 0);
        e.text = ch == "\n" ? nullptr : ch.c_str();
        e.timestamp = now();
        WKViewSendKeyboardEvent(m_view, &e);
        e.type = kWKEventKeyUp;
        e.text = nullptr;
        WKViewSendKeyboardEvent(m_view, &e);
    }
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
    if (m_view)
        WKViewSendMouseEvent(m_view, &e);
}

void WebArea::pointerPress(const ui::PointerEvent& event)
{
    setFocus();
    wake();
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
        return false;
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
    if (m_view)
        WKViewSendWheelEvent(m_view, &e);
    return true;
}

bool WebArea::keyPress(const ui::KeyEvent& event)
{
    if (onShortcut && onShortcut(event))
        return true;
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
    if (m_view)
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
    if (m_view)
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
