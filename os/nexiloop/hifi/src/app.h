// Hi-Fi: what the whole program shares, whatever window is open. The session (spaces, tabs),
// the pages behind tabs, the stores (history, bookmarks, downloads, Boosts, automations, the AI
// library, memory, the undo bin), memory keeping (sleeping, archiving), hifi:// pages and the
// messages they send, the agent spaces and the services others reach us by (the agent socket,
// D-Bus org.nexiloop.HiFi, MPRIS).
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "agents.h"
#include "ai.h"
#include "bookmarks.h"
#include "boosts.h"
#include "downloads.h"
#include "history.h"
#include "safeguards.h"
#include "session.h"
#include "settings.h"
#include "shortcuts.h"
#include "base/json.h"

class WebArea;

namespace cutefish::base::dbus {
class Connection;
class Object;
class Proxy;
} // namespace cutefish::base::dbus

namespace hifi {

class Browser;
class AgentServer;
class AiRunner;
class Mpris;

// An approval an agent step waits for (safeguards.h), shown in the space's window and the notch.
struct PendingReview
{
    uint64_t id = 0;
    std::string space;
    int64_t tab = 0;
    std::string cmd;
    Review review;
    cutefish::base::json::Value located;
    std::string picture;    // a PNG of the page with the target marked, for "unclear"
    uint32_t islandId = 0;  // the notch's approval, 0 when none
    // allow, and the values as the user left them (label -> value).
    std::function<void(bool allow, const std::map<std::string, std::string>& values)> answer;
};

class App
{
public:
    static App& get();
    ~App();

    // Loads the session (or not), applies Settings, starts the timers and services.
    void start(bool restoreSession, bool services);
    void quit();
    bool budgetMode = false;  // --budget: no session, no services

    // ---- stores
    Session session;
    History history;
    Bookmarks bookmarks;
    Downloads downloads;
    Boosts boosts;
    Automations automations;
    Library library;
    LocalMemory memory;
    UndoBin undoBin;
    std::vector<Binding> bindings;
    void saveSession();

    // ---- windows
    std::vector<Browser*> windows;
    Browser* mainWindow();
    Browser* newWindow(bool isPrivate);
    void windowClosed(Browser* window);
    void redrawAll();

    // ---- the page behind a tab
    WebArea* page(int64_t tab) const;
    // The page, made when it is not yet (it starts asleep at the tab's address; host keeps it).
    WebArea* ensurePage(int64_t tab, Browser* host, bool load = true);
    void closePage(int64_t tab);
    int64_t tabOf(const WebArea* web) const;
    // Start scripts, message, permission, dialog and link callbacks; `tab` 0 for Peek and panels.
    void wire(WebArea* web, Browser* host, int64_t tab, bool isPrivate);
    std::string profileFor(const std::string& space) const;
    bool isAgentTab(int64_t tab) const;

    // ---- settings
    void applySettings();
    std::string userRulesPath() const;

    // ---- memory
    void memoryTick();
    void archiveTick();
    std::string memoryReport() const;  // "182 MB"
    int liveTabs() const;

    // ---- hifi:// pages
    bool renderInternal(const std::string& url, std::string& mime, std::string& body);
    void pageMessage(WebArea* web, const std::string& json);

    // ---- media (MPRIS)
    struct Media
    {
        int64_t tab = 0;
        bool playing = false, video = false;
        std::string title, artist, album, art;
        double duration = 0, position = 0;
    };
    Media media;
    void mediaCommand(const std::string& command);  // "toggle", "play", "pause", "next", "previous", "seek:S", "pip"

    // ---- agent spaces
    std::map<std::string, AgentSpace> agents;  // by space id
    void agentsChanged();
    std::string newAgentSpace(const std::string& name, const std::string& profileMode, const std::string& url);
    void closeAgentSpace(const std::string& id);
    void setAgentState(const std::string& id, const std::string& state);
    std::map<uint64_t, std::shared_ptr<PendingReview>> reviews;
    std::shared_ptr<PendingReview> addReview(PendingReview r);
    void answerReview(uint64_t id, bool allow, const std::map<std::string, std::string>& values);
    std::function<void(const std::string& space)> handedBack;  // the agent server waits on this

    // ---- AI
    bool aiOn() const;
    AiRunner* ai() const { return m_ai.get(); }
    bool intelligenceRunning() const;
    std::vector<Memory> memories();
    void remember(const std::string& text);

    // ---- misc
    void openFile(const std::string& path);
    void showInFolder(const std::string& path);
    void copyText(const std::string& text);
    void toast(const std::string& text);
    void notify(const std::string& title, const std::string& body);
    cutefish::base::dbus::Connection* bus() const;
    int64_t now() const;  // ms

private:
    App();
    void watchDownloads();
    void startServices();
    void publishDBus();
    void pollIsland();
    void runAutomations();
    void importResult(const struct ImportResult& r, const std::string& what, std::string* summary);
    cutefish::base::json::Value pageData(const std::string& page, const std::string& arg);

    std::map<int64_t, WebArea*> m_pages;
    std::unique_ptr<AgentServer> m_agentServer;
    std::unique_ptr<AiRunner> m_ai;
    std::unique_ptr<Mpris> m_mpris;
    std::unique_ptr<cutefish::base::dbus::Object> m_dbus;
    std::vector<int> m_timers;
    uint64_t m_nextReview = 1;
    int m_runningDownloads = 0;
    int64_t m_lastDownloadSave = 0;
    std::string m_importSummary;
    std::string m_automationError;
    int64_t m_started = 0;
};

} // namespace hifi
