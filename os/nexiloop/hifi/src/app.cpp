#include "app.h"

#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

#include "agent.h"
#include "agent_server.h"
#include "ai_runner.h"
#include "ask_query.h"
#include "base/dbus.h"
#include "base/event_loop.h"
#include "blocker.h"
#include "browser.h"
#include "importers.h"
#include "memory_policy.h"
#include "mpris.h"
#include "overlays.h"
#include "pages.h"
#include "paths.h"
#include "ui/application.h"
#include "ui/clipboard.h"
#include "ui/window.h"
#include "ui_draw.h"
#include "web_area.h"

namespace hifi {

namespace base = cutefish::base;
namespace dbus = cutefish::base::dbus;
namespace ui = cutefish::ui;
using base::json::Value;

namespace {

constexpr const char* kVersion = "2.0";
constexpr const char* kBusName = "org.nexiloop.HiFi";
constexpr const char* kBusPath = "/HiFi";

Value array() { return Value(Value::Array {}); }

std::string readFile(const std::string& path)
{
    std::ifstream in(path);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

bool writeFile(const std::string& path, const std::string& text)
{
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
    std::ofstream out(path, std::ios::trunc);
    out << text;
    return bool(out);
}

std::string trimmed(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos)
        return {};
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

std::string fileName(const std::string& path)
{
    const size_t slash = path.find_last_of('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

// A program started on its own: it outlives us and leaves no zombie behind.
void spawnDetached(const std::vector<std::string>& argv)
{
    if (argv.empty())
        return;
    const pid_t pid = fork();
    if (pid < 0)
        return;
    if (pid == 0) {
        setsid();
        if (fork() != 0)
            _exit(0);
        const int null = open("/dev/null", O_RDWR);
        if (null >= 0) {
            dup2(null, 0);
            dup2(null, 1);
            dup2(null, 2);
        }
        std::vector<char*> args;
        for (const std::string& a : argv)
            args.push_back(const_cast<char*>(a.c_str()));
        args.push_back(nullptr);
        execvp(args[0], args.data());
        _exit(127);
    }
    int status = 0;
    waitpid(pid, &status, 0);
}

// The window a page is in: its view's ancestors.
Browser* hostOf(WebArea* web)
{
    for (ui::View* v = web; v; v = v->parent())
        if (auto* b = dynamic_cast<Browser*>(v))
            return b;
    return nullptr;
}

dbus::Proxy* island()
{
    static std::unique_ptr<dbus::Proxy> proxy;
    if (!proxy) {
        dbus::Connection* bus = App::get().bus();
        if (!bus)
            return nullptr;
        proxy = std::make_unique<dbus::Proxy>(bus, "org.nexiloop.Island", "/Island", "org.nexiloop.Island");
        proxy->setTimeout(std::chrono::milliseconds(300));
    }
    return proxy.get();
}

uint32_t stateColor(const std::string& state, bool needsYou)
{
    if (needsYou)
        return 0xf59e0b;
    if (state == "running")
        return 0x14b8a6;
    if (state == "user")
        return 0x7c5cff;
    if (state == "paused")
        return 0xf59e0b;
    if (state == "failed")
        return 0xe5484d;
    return 0x22c55e;
}

std::string stateText(const AgentSpace& a)
{
    if (a.needsYou)
        return "Waiting for your answer";
    if (a.state == "user")
        return "You have control";
    if (a.state == "paused")
        return "Stopped";
    std::string s = a.lastAction.empty() ? a.task : a.lastAction;
    if (s.empty())
        s = a.state == "running" ? "Working" : a.state;
    if (a.steps > 0)
        s += " · " + std::to_string(a.step) + "/" + std::to_string(a.steps);
    return s;
}

std::set<std::string>& islandShown()
{
    static std::set<std::string> ids;
    return ids;
}

int g_saveTimer = -1;
int g_islandTimer = -1;
std::string g_rules = "\x01";  // the content rules last applied ("\x01": none yet)

std::string sectionFor(const std::string& arg)
{
    static const std::vector<std::string> names = {"General", "Tabs",   "Privacy", "Appearance",
                                                   "AI",      "Safeguards", "Agents", "Advanced"};
    std::string a = arg;
    for (char& c : a)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    for (const std::string& n : names) {
        std::string l = n;
        for (char& c : l)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        if (l == a)
            return n;
    }
    return "General";
}

std::string sizeText(uint64_t kb)
{
    char buf[32];
    if (kb >= 1024 * 1024)
        std::snprintf(buf, sizeof buf, "%.1f GB", double(kb) / (1024.0 * 1024.0));
    else
        std::snprintf(buf, sizeof buf, "%llu MB", static_cast<unsigned long long>((kb + 512) / 1024));
    return buf;
}

std::string skillPath()
{
    const std::string installed = "/usr/share/hi-fi/skills/hi-fi-agent/SKILL.md";
    if (std::filesystem::exists(installed))
        return installed;
    return dataDir() + "/skills/hi-fi-agent/SKILL.md";
}

} // namespace

// ---- the program ---------------------------------------------------------------------------------

App& App::get()
{
    // Never destroyed: the event loop, WebKit and the bus are gone by the time statics are.
    static App* app = new App();
    return *app;
}

App::App() = default;
App::~App() = default;

int64_t App::now() const
{
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

dbus::Connection* App::bus() const { return budgetMode ? nullptr : dbus::Connection::session(); }

void App::start(bool restoreSession, bool services)
{
    m_started = now();
    if (restoreSession && !budgetMode && Settings::shared().flag("restore_session"))
        session = Session::load(Session::defaultPath());
    // Agent spaces kept from last time come back idle; their agents reconnect when they want.
    for (const Space& s : session.spaces())
        if (s.owner == "agent") {
            AgentSpace a;
            a.id = s.id;
            a.name = s.name;
            a.state = "idle";
            agents[s.id] = a;
        }
    WebArea::internalPage = [this](const std::string& url, std::string& mime, std::string& body) {
        return renderInternal(url, mime, body);
    };
    watchDownloads();
    m_ai = std::make_unique<AiRunner>();
    applySettings();

    base::EventLoop* loop = base::EventLoop::current();
    m_timers.push_back(loop->startTimer(std::chrono::seconds(15), true, [this] { memoryTick(); }));
    m_timers.push_back(loop->startTimer(std::chrono::minutes(10), true, [this] { archiveTick(); }));
    m_timers.push_back(loop->startTimer(std::chrono::seconds(5), false, [this] { archiveTick(); }));
    m_timers.push_back(loop->startTimer(std::chrono::seconds(60), true, [this] { runAutomations(); }));
    if (services && !budgetMode)
        startServices();
    agentsChanged();
}

void App::quit()
{
    if (g_saveTimer >= 0) {
        base::EventLoop::current()->stopTimer(g_saveTimer);
        g_saveTimer = -1;
    }
    if (!budgetMode)
        session.save(Session::defaultPath());
    downloads.save();
    // The notch forgets our agents: nothing of ours runs any more.
    if (dbus::Proxy* p = island())
        for (const std::string& id : islandShown())
            p->send("clearActivity", id);
    islandShown().clear();
    for (auto& [id, a] : agents)
        if (a.state == "running")
            a.state = "idle";
    std::vector<AgentSpace> list;
    for (const auto& [id, a] : agents)
        list.push_back(a);
    writeAgentsFile(list);
    if (ui::Application* a = ui::Application::instance())
        a->quit(0);
}

void App::saveSession()
{
    if (budgetMode || g_saveTimer >= 0)
        return;
    g_saveTimer = base::EventLoop::current()->startTimer(std::chrono::milliseconds(800), false, [this] {
        g_saveTimer = -1;
        session.save(Session::defaultPath());
    });
}

// ---- windows ---------------------------------------------------------------------------------------

Browser* App::mainWindow()
{
    Browser* first = nullptr;
    for (Browser* b : windows) {
        if (b->isPrivate())
            continue;
        if (b->window().isActive())
            return b;
        if (!first)
            first = b;
    }
    return first;
}

Browser* App::newWindow(bool isPrivate)
{
    auto* win = new ui::Window();
    win->setTitle(isPrivate ? "Hi-Fi — Private" : "Hi-Fi");
    win->resize({1280, 820});
    win->setMinimumSize({620, 420});
    auto view = std::make_unique<Browser>(*win, isPrivate);
    Browser* b = view.get();
    windows.push_back(b);
    win->setContentView(std::move(view));
    win->onCloseRequested = [this, b, win] {
        windowClosed(b);
        base::EventLoop::current()->post([win] { delete win; });
    };
    win->show();
    return b;
}

void App::windowClosed(Browser* window)
{
    auto it = std::find(windows.begin(), windows.end(), window);
    if (it == windows.end())
        return;
    windows.erase(it);
    if (!window->isPrivate()) {
        // Its pages move to another window, so agents keep working and tabs keep their state.
        Browser* other = mainWindow();
        std::vector<int64_t> gone;
        for (auto& [tab, web] : m_pages) {
            if (hostOf(web) != window)
                continue;
            window->m_cards->dropPage(web);
            if (other)
                other->adopt(web);
            else
                gone.push_back(tab);
        }
        for (int64_t tab : gone)
            m_pages.erase(tab);
        if (media.tab && !page(media.tab)) {
            media = {};
            if (m_mpris)
                m_mpris->update();
        }
    }
    if (windows.empty())
        quit();
}

void App::redrawAll()
{
    for (Browser* b : windows)
        b->refresh();
}

// ---- pages -----------------------------------------------------------------------------------------

WebArea* App::page(int64_t tab) const
{
    const auto it = m_pages.find(tab);
    return it == m_pages.end() ? nullptr : it->second;
}

int64_t App::tabOf(const WebArea* web) const
{
    for (const auto& [tab, w] : m_pages)
        if (w == web)
            return tab;
    return 0;
}

std::string App::profileFor(const std::string& space) const
{
    const Space* s = session.space(space);
    return s ? s->profile : "default";
}

bool App::isAgentTab(int64_t tab) const
{
    const Tab* t = session.tab(tab);
    const Space* s = t ? session.space(t->space) : nullptr;
    return s && s->owner == "agent";
}

WebArea* App::ensurePage(int64_t tab, Browser* host, bool load)
{
    Tab* t = session.tab(tab);
    if (!t)
        return nullptr;
    WebArea* web = page(tab);
    if (!web) {
        WebArea::Options o;
        o.profile = profileFor(t->space);
        // Pages of one site in one profile share a web process.
        const std::string site = siteOf(t->url);
        if (!site.empty())
            for (const auto& [id, w] : m_pages) {
                const Tab* other = session.tab(id);
                if (w->isAwake() && w->profile() == o.profile && other && siteOf(other->url) == site) {
                    o.related = w;
                    break;
                }
            }
        web = new WebArea(o);
        web->tabId = tab;
        web->lastUrl = t->url;
        web->lastTitle = t->title;
        m_pages[tab] = web;
        wire(web, host, tab, false);
        if (!host)
            host = mainWindow();
        if (host)
            host->adopt(web);
    }
    if (load && !web->isAwake() && !t->url.empty()) {
        web->load(t->url);
        t->sleeping = false;
    }
    return web;
}

void App::closePage(int64_t tab)
{
    auto it = m_pages.find(tab);
    if (it == m_pages.end())
        return;
    WebArea* web = it->second;
    m_pages.erase(it);
    for (Browser* b : windows)
        b->m_cards->dropPage(web);
    if (media.tab == tab) {
        media = {};
        if (m_mpris)
            m_mpris->update();
    }
    if (ui::View* parent = web->parent())
        parent->takeChild(web);  // destroyed here
    else
        delete web;
}

namespace {
std::vector<std::string> startScriptsFor(bool isPrivate)
{
    App& app = App::get();
    std::vector<std::string> s;
    s.push_back(app.boosts.script());
    if (!isPrivate)
        s.push_back(mediaScript());  // private pages never reach MPRIS or the notch
    if (Settings::shared().value("shortcuts") == "vim")
        s.push_back(vimScript());
    return s;
}
} // namespace

void App::wire(WebArea* web, Browser* host, int64_t tab, bool isPrivate)
{
    (void)tab;
    web->setStartScripts(startScriptsFor(isPrivate));
    web->setDark(draw::current().dark);
    // The window is looked up when something happens: shared pages move between windows.
    auto where = [web, host]() -> Browser* {
        if (Browser* b = hostOf(web))
            return b;
        const auto& w = App::get().windows;
        if (std::find(w.begin(), w.end(), host) != w.end())
            return host;
        return App::get().mainWindow();
    };
    web->onMessage = [this, web](const std::string& json) { pageMessage(web, json); };
    web->onNewTab = [web, where](const std::string& url, bool background) {
        Browser* b = where();
        if (!b)
            return;
        const Tab* t = web->tabId ? b->session().tab(web->tabId) : nullptr;
        // A pinned tab keeps its site: links to elsewhere open in Peek.
        if (t && t->pinned && !background && siteOf(url) != siteOf(t->url) && Settings::shared().flag("peek")) {
            b->peek(url);
            return;
        }
        b->openTab(url, background, web->tabId);
    };
    web->onHoverLink = [where](const std::string& url) {
        if (Browser* b = where())
            b->hoverLink(url);
    };
    web->onPermission = [web, where](const WebArea::Permission& p) {
        if (Browser* b = where())
            b->showPermission(web, p);
        else
            p.answer(false);
    };
    web->onDialog = [web, where](const WebArea::Dialog& d) {
        if (Browser* b = where())
            b->showDialog(web, d);
        else
            d.answer(false, {});
    };
    web->onShortcut = [where](const ui::KeyEvent& e) {
        Browser* b = where();
        return b && b->shortcut(e);
    };
    web->onAudioChanged = [this] { redrawAll(); };
}

// ---- settings --------------------------------------------------------------------------------------

std::string App::userRulesPath() const { return configDir() + "/blocklist.txt"; }

void App::applySettings()
{
    Settings& s = Settings::shared();
    draw::setPalette(draw::palette());
    std::string rules;
    if (s.flag("blockers"))
        rules = contentRules(parseFilterList(readFile(userRulesPath())), splitSites(s.value("blockers_allow")));
    if (rules != g_rules) {
        g_rules = rules;
        WebArea::setContentRules(rules);
    }
    // Before anything makes the engine's context (setCacheModel does): decided once per run.
    // HIFI_PAGE_PROCESSES overrides the setting, for measuring one mode against the other.
    const char* processes = getenv("HIFI_PAGE_PROCESSES");
    WebArea::setSharedPageProcesses(
            sharesPageProcesses(processes && *processes ? processes : s.value("page_processes"), memTotalKb()));
    WebArea::setCacheModel(s.value("cache"));
    bindings = shortcutsFor(s.value("shortcuts"));
    const bool dark = draw::current().dark;
    for (WebArea* web : WebArea::all()) {
        web->setDark(dark);
        web->setStartScripts(startScriptsFor(web->profile() == "private"));
    }
    for (Browser* b : windows)
        b->applySettings();
    redrawAll();
}

// ---- memory ----------------------------------------------------------------------------------------

void App::memoryTick()
{
    // A measured run reports what the tabs cost: putting them to sleep would measure the policy.
    if (budgetMode)
        return;
    Settings& s = Settings::shared();
    SleepPolicy policy;
    policy.sleepAfterMinutes = s.number("sleep_after");
    policy.maxLive = std::max(1, s.number("max_live_tabs"));
    policy.budgetKb = uint64_t(std::max(80, s.number("memory_budget"))) * 1024;
    const double pressure = memoryPressure();
    const uint64_t available = memAvailableKb();
    policy.underPressure = pressure >= 20 || (available > 0 && available < 300 * 1024);

    std::vector<LiveTab> live;
    std::map<pid_t, std::vector<size_t>> byProcess;
    for (const auto& [id, web] : m_pages) {
        if (!web->isAwake())
            continue;
        const Tab* t = session.tab(id);
        if (!t)
            continue;
        LiveTab l;
        l.id = id;
        l.lastActive = t->lastActive;
        for (Browser* b : windows)
            if (b->shows(id))
                l.shown = true;
        l.audible = web->playingAudio();
        if (isAgentTab(id))
            if (auto a = agents.find(t->space); a != agents.end())
                l.agentBusy = a->second.state == "running" || a->second.state == "user";
        l.pinned = t->pinned;
        if (const pid_t pid = web->processId(); pid > 0)
            byProcess[pid].push_back(live.size());
        live.push_back(l);
    }
    // A web process serves every tab of its site: each gets its share.
    uint64_t total = 0;
    for (const auto& [pid, tabs] : byProcess) {
        const uint64_t kb = processPssKb(pid);
        total += kb;
        for (size_t i : tabs)
            live[i].pssKb = kb / tabs.size();
    }
    const std::vector<int64_t> sleepers = chooseSleepers(live, now(), policy, total);
    for (int64_t id : sleepers) {
        if (WebArea* web = page(id))
            web->sleep();
        if (Tab* t = session.tab(id))
            t->sleeping = true;
    }
    if (!sleepers.empty()) {
        redrawAll();
        saveSession();
    }
}

void App::archiveTick()
{
    Settings& s = Settings::shared();
    const int64_t t = now();
    const std::vector<int64_t> archived = session.autoArchive(t, s.number("archive_after"));
    bool changed = false;
    for (int64_t id : archived) {
        bool shown = false;
        for (Browser* b : windows)
            if (b->shows(id))
                shown = true;
        // Agents' tabs stay while an agent works; what is on screen stays.
        bool busy = false;
        if (const Tab* tab = session.tab(id); tab && isAgentTab(id))
            if (auto a = agents.find(tab->space); a != agents.end())
                busy = a->second.state == "running" || a->second.state == "user";
        if (shown || busy) {
            session.restore(id, session.tab(id) ? session.tab(id)->lastActive : t);
            continue;
        }
        for (Browser* b : windows)
            b->forget(id);
        closePage(id);
        changed = true;
    }
    if (session.purgeArchive(t, 30) > 0)
        changed = true;
    undoBin.purge(t, std::max(1, s.number("undo_days")));
    if (changed) {
        saveSession();
        redrawAll();
    }
}

std::string App::memoryReport() const
{
    std::set<pid_t> pids;
    for (WebArea* web : WebArea::all())
        if (web->isAwake())
            if (const pid_t pid = web->processId(); pid > 0)
                pids.insert(pid);
    uint64_t kb = processPssKb(getpid());
    for (pid_t pid : pids)
        kb += processPssKb(pid);
    return sizeText(kb);
}

int App::liveTabs() const
{
    int n = 0;
    for (WebArea* web : WebArea::all())
        if (web->isAwake())
            ++n;
    return n;
}

// ---- hifi:// pages ---------------------------------------------------------------------------------

bool App::renderInternal(const std::string& url, std::string& mime, std::string& body)
{
    Settings& s = Settings::shared();
    const std::string name = pageName(url);
    const PageLook look = pageLook(s.value("theme"), draw::current().dark, s.value("accent"), s.value("density"),
                                   s.value("font"), s.number("font_size"));
    mime = "text/html";
    body = renderPage(name, pageData(name, pageArgument(url)), look);
    return true;
}

Value App::pageData(const std::string& page, const std::string& arg)
{
    Settings& s = Settings::shared();
    Value d = Value::object();
    const int64_t t = now();

    if (page == "newtab") {
        const bool isPrivate = queryValue(arg, "private") == "1";
        d.insert("ai", aiOn() && !isPrivate);
        d.insert("dictation", aiOn() && !isPrivate && s.flag("dictation"));
        d.insert("private", isPrivate);
        if (!isPrivate)
            if (const Space* sp = session.space(session.currentSpace()))
                d.insert("space", sp->name);
        // Frequent: the pages visited most, newest visits first among equals.
        std::map<std::string, std::pair<int, std::string>> counts;
        std::vector<std::string> order;
        if (!isPrivate)
            for (const Visit& v : history.recent(1500)) {
                if (v.url.rfind("http", 0) != 0)
                    continue;
                auto [it, added] = counts.try_emplace(v.url, 0, v.title);
                if (added)
                    order.push_back(v.url);
                it->second.first++;
            }
        std::stable_sort(order.begin(), order.end(),
                         [&](const std::string& a, const std::string& b) { return counts[a].first > counts[b].first; });
        Value top = array();
        std::set<std::string> sites;
        for (const std::string& u : order) {
            if (top.toArray().size() >= 8)
                break;
            if (!sites.insert(siteOf(u)).second)
                continue;
            Value x = Value::object();
            x.insert("url", u);
            x.insert("title", counts[u].second);
            top.append(x);
        }
        d.insert("top", top);
        // Recently closed: the archive, newest first.
        Value recent = array();
        if (!isPrivate) {
            std::vector<const Tab*> list;
            for (int64_t id : session.archived())
                if (const Tab* tab = session.tab(id))
                    list.push_back(tab);
            std::sort(list.begin(), list.end(), [](const Tab* a, const Tab* b) { return a->archivedAt > b->archivedAt; });
            for (size_t i = 0; i < list.size() && i < 5; ++i) {
                Value x = Value::object();
                x.insert("id", list[i]->id);
                x.insert("url", list[i]->url);
                x.insert("title", list[i]->title);
                recent.append(x);
            }
        }
        d.insert("recent", recent);
    } else if (page == "settings") {
        d.insert("section", sectionFor(arg));
        Value items = array();
        for (const SettingInfo& info : settingList()) {
            Value x = Value::object();
            x.insert("key", info.key);
            x.insert("label", info.label);
            x.insert("section", info.section);
            x.insert("choices", info.choices);
            x.insert("fallback", info.fallback);
            x.insert("value", s.value(info.key));
            items.append(x);
        }
        d.insert("items", items);
        d.insert("blocklist", userRulesPath());
        d.insert("userRules", readFile(userRulesPath()));
        d.insert("nl", intelligenceRunning());
        d.insert("agentName", configuredAgent().display());
        Value mcp = array();
        for (const McpServer& m : loadMcpServers()) {
            Value x = Value::object();
            x.insert("name", m.name);
            x.insert("command", m.command);
            Value args = array();
            for (const std::string& a : m.args)
                args.append(a);
            x.insert("args", args);
            x.insert("url", m.url);
            x.insert("enabled", m.enabled);
            mcp.append(x);
        }
        d.insert("mcp", mcp);
        d.insert("mcpPath", mcpConfigPath());
        Value skills = array();
        for (const Skill& sk : findSkills()) {
            Value x = Value::object();
            x.insert("name", sk.name);
            x.insert("description", sk.description);
            x.insert("path", sk.path);
            x.insert("builtIn", sk.builtIn);
            skills.append(x);
        }
        d.insert("skills", skills);
        d.insert("skillsDir", dataDir() + "/skills");
        d.insert("skill", skillPath());
        d.insert("path", s.path());
        d.insert("dataDir", dataDir());
        d.insert("memoryNow", memoryReport());
        const int live = liveTabs();
        int sleeping = 0;
        for (const Tab& tab : session.tabs())
            if (!tab.archived && (tab.sleeping || !this->page(tab.id) || !this->page(tab.id)->isAwake()))
                ++sleeping;
        d.insert("liveTabs", live);
        d.insert("sleepingTabs", sleeping);
        d.insert("version", kVersion);
    } else if (page == "history") {
        Value items = array();
        for (const Visit& v : history.recent(2000)) {
            Value x = Value::object();
            x.insert("url", v.url);
            x.insert("title", v.title);
            x.insert("time", v.time);
            items.append(x);
        }
        d.insert("items", items);
    } else if (page == "bookmarks") {
        Value items = array();
        for (const Bookmark& b : bookmarks.list()) {
            Value x = Value::object();
            x.insert("url", b.url);
            x.insert("title", b.title);
            x.insert("time", b.time);
            items.append(x);
        }
        d.insert("items", items);
    } else if (page == "downloads") {
        Value items = array();
        std::vector<Download> list = downloads.list();
        std::reverse(list.begin(), list.end());
        for (const Download& dl : list) {
            Value x = Value::object();
            x.insert("id", dl.id);
            x.insert("state", dl.state == DownloadState::Running ? "running"
                                      : dl.state == DownloadState::Done ? "done"
                                                                         : "failed");
            x.insert("bytes", dl.bytes);
            x.insert("total", dl.total);
            x.insert("name", fileName(dl.path));
            x.insert("url", dl.url);
            x.insert("path", dl.path);
            items.append(x);
        }
        d.insert("items", items);
        d.insert("dir", downloadDir());
    } else if (page == "archive") {
        std::vector<const Tab*> list;
        for (int64_t id : session.archived())
            if (const Tab* tab = session.tab(id))
                list.push_back(tab);
        std::sort(list.begin(), list.end(), [](const Tab* a, const Tab* b) { return a->archivedAt > b->archivedAt; });
        Value items = array();
        for (const Tab* tab : list) {
            Value x = Value::object();
            x.insert("id", tab->id);
            x.insert("url", tab->url);
            x.insert("title", tab->title);
            x.insert("archivedAt", tab->archivedAt);
            const Space* sp = session.space(tab->space);
            x.insert("space", sp ? sp->name : std::string());
            items.append(x);
        }
        d.insert("items", items);
        d.insert("hours", s.number("archive_after"));
        d.insert("days", 30);
    } else if (page == "agents") {
        Value spaces = array();
        for (const auto& [id, a] : agents) {
            Value x = Value::object();
            x.insert("id", id);
            x.insert("name", a.name);
            x.insert("state", a.state);
            x.insert("task", a.task);
            x.insert("step", a.step);
            x.insert("steps", a.steps);
            x.insert("needsYou", a.needsYou);
            x.insert("url", a.url);
            x.insert("title", a.title);
            Value audit = array();
            for (const AuditEntry& e : readAudit(id, 80)) {
                Value y = Value::object();
                y.insert("time", e.time);
                y.insert("cmd", e.cmd);
                y.insert("detail", e.detail);
                y.insert("outcome", e.outcome);
                audit.append(y);
            }
            x.insert("audit", audit);
            spaces.append(x);
        }
        d.insert("spaces", spaces);
        d.insert("usage", agentUsage());
    } else if (page == "automations") {
        d.insert("ai", aiOn());
        Value items = array();
        const time_t nowS = time(nullptr);
        for (const Automation& a : automations.list()) {
            Value x = Value::object();
            x.insert("id", a.id);
            x.insert("name", a.name.empty() ? a.prompt.substr(0, 40) : a.name);
            x.insert("prompt", a.prompt);
            x.insert("url", a.url);
            const auto sched = parseSchedule(a.schedule);
            x.insert("describe", sched ? describeSchedule(*sched) : a.schedule);
            x.insert("enabled", a.enabled);
            x.insert("lastRun", a.lastRun);
            x.insert("lastStatus", a.lastStatus);
            x.insert("lastHtml", markdownToHtml(a.lastResult));
            x.insert("next", a.enabled && sched ? int64_t(nextRun(*sched, nowS)) : int64_t(0));
            items.append(x);
        }
        d.insert("items", items);
        d.insert("error", m_automationError);
    } else if (page == "memory") {
        Value items = array();
        for (const Memory& m : memories()) {
            Value x = Value::object();
            x.insert("id", m.id);
            x.insert("text", m.text);
            x.insert("created", m.created);
            items.append(x);
        }
        d.insert("items", items);
        d.insert("source", intelligenceRunning() ? "nL Intelligence" : "Hi-Fi on this computer");
        d.insert("enabled", s.flag("memory"));
    } else if (page == "projects") {
        auto convs = [this](const std::string& project) {
            std::vector<const Conversation*> list;
            for (const Conversation& c : library.conversations)
                if (c.project == project)
                    list.push_back(&c);
            std::sort(list.begin(), list.end(),
                      [](const Conversation* a, const Conversation* b) { return a->updated > b->updated; });
            Value out = array();
            for (const Conversation* c : list) {
                Value x = Value::object();
                x.insert("id", c->id);
                x.insert("title", c->title);
                x.insert("updated", c->updated);
                x.insert("count", int64_t(c->messages.size()));
                out.append(x);
            }
            return out;
        };
        Value projects = array();
        for (const Project& p : library.projects) {
            Value x = Value::object();
            x.insert("id", p.id);
            x.insert("name", p.name);
            x.insert("instructions", p.instructions);
            x.insert("created", p.created);
            x.insert("conversations", convs(p.id));
            projects.append(x);
        }
        d.insert("projects", projects);
        d.insert("loose", convs(""));
    } else if (page == "answer") {
        const std::string id = queryValue(arg, "c");
        const Conversation* c = library.conversation(id);
        const AiRunner::State* st = m_ai ? m_ai->state(id) : nullptr;
        d.insert("id", id);
        d.insert("title", c ? c->title : std::string("Ask"));
        d.insert("project", c ? c->project : std::string());
        Value projects = array();
        for (const Project& p : library.projects) {
            Value x = Value::object();
            x.insert("id", p.id);
            x.insert("name", p.name);
            projects.append(x);
        }
        d.insert("projects", projects);
        d.insert("kind", st ? st->kind : std::string("ask"));
        d.insert("sourceCount", st ? st->sourceCount : 0);
        Value messages = array();
        if (c)
            for (const Message& m : c->messages) {
                if (m.role == "system")
                    continue;
                Value x = Value::object();
                x.insert("role", m.role);
                x.insert("text", m.text);
                x.insert("html", markdownToHtml(m.text));
                Value sources = array();
                int n = 1;
                for (const std::string& u : m.sources) {
                    Value y = Value::object();
                    y.insert("n", n++);
                    y.insert("url", u);
                    std::string title;
                    if (st)
                        if (auto it = st->titles.find(u); it != st->titles.end())
                            title = it->second;
                    y.insert("title", title);
                    sources.append(y);
                }
                x.insert("sources", sources);
                messages.append(x);
            }
        d.insert("messages", messages);
        d.insert("busy", st && st->busy);
        d.insert("streaming", st && !st->streaming.empty() ? markdownToHtml(st->streaming) : std::string());
        d.insert("error", st ? st->error : std::string());
    } else if (page == "undo") {
        Value items = array();
        for (const BinEntry& e : undoBin.list()) {
            Value x = Value::object();
            x.insert("time", e.time);
            x.insert("url", e.url);
            x.insert("title", e.title);
            x.insert("count", e.count);
            Value list = array();
            for (const std::string& i : e.items)
                list.append(i);
            x.insert("items", list);
            items.append(x);
        }
        d.insert("items", items);
        d.insert("days", std::max(1, s.number("undo_days")));
    } else if (page == "import") {
        Value sources = array();
        const auto found = findImportSources();
        for (size_t i = 0; i < found.size(); ++i) {
            Value x = Value::object();
            x.insert("index", int64_t(i));
            x.insert("label", found[i].label);
            x.insert("browser", found[i].browser);
            x.insert("kind", found[i].kind);
            x.insert("path", found[i].path);
            sources.append(x);
        }
        d.insert("sources", sources);
        d.insert("result", m_importSummary);
    } else if (page == "boosts") {
        Value items = array();
        for (const Boost& b : boosts.list()) {
            Value x = Value::object();
            x.insert("site", b.site);
            x.insert("enabled", b.enabled);
            x.insert("css", b.css);
            x.insert("js", b.js);
            x.insert("font", b.font);
            x.insert("dark", b.dark);
            Value z = array();
            for (const std::string& sel : b.zapped)
                z.append(sel);
            x.insert("zapped", z);
            items.append(x);
        }
        d.insert("items", items);
        d.insert("site", queryValue(arg, "site"));
    } else if (page == "shortcuts") {
        d.insert("preset", s.value("shortcuts"));
        Value presets = array();
        for (const std::string& p : shortcutPresets())
            presets.append(p);
        d.insert("presets", presets);
        Value list = array();
        for (const ActionInfo& a : shortcutActions()) {
            Value keys = array();
            for (const Binding& b : bindings)
                if (b.action == a.id)
                    keys.append(describeBinding(b));
            if (keys.toArray().empty())
                continue;
            Value x = Value::object();
            x.insert("label", a.label);
            x.insert("keys", keys);
            list.append(x);
        }
        d.insert("bindings", list);
    } else {
        Value pages = array();
        for (const auto& [u, label] : pageList()) {
            Value p = array();
            p.append(u);
            p.append(label);
            pages.append(p);
        }
        d.insert("pages", pages);
    }
    (void)t;
    return d;
}

namespace {
// Pages showing a hifi:// page draw it again with what changed.
void reloadPages(const std::string& name)
{
    const std::string prefix = "hifi://" + name;
    for (WebArea* web : WebArea::all())
        if (web->url().rfind(prefix, 0) == 0)
            web->reload();
}

// Loads a page into the web area that asked, keeping its tab's address in step.
void goTo(WebArea* web, Browser* b, const std::string& url)
{
    if (b && web->tabId)
        if (Tab* t = b->session().tab(web->tabId))
            t->url = url;
    web->opened = true;
    web->load(url);
}
} // namespace

void App::pageMessage(WebArea* web, const std::string& json)
{
    const auto parsed = Value::parse(json);
    if (!parsed || !parsed->isObject())
        return;
    const Value& v = *parsed;
    Browser* b = hostOf(web);
    const std::string kind = v["kind"].toString();
    const bool isPrivate = web->profile() == "private";

    // ---- what start scripts send, from any page
    if (kind == "media") {
        const int64_t tab = web->tabId;
        if (!tab || isPrivate || !page(tab))
            return;
        if (!v["has"].toBool()) {
            if (media.tab == tab) {
                media = {};
                if (m_mpris)
                    m_mpris->update();
            }
            return;
        }
        // The page that plays is the one MPRIS shows; a paused one does not take over a playing one.
        if (media.tab != tab && media.playing && !v["playing"].toBool())
            return;
        media.tab = tab;
        media.playing = v["playing"].toBool();
        media.video = v["video"].toBool();
        media.title = v["title"].toString();
        media.artist = v["artist"].toString();
        media.album = v["album"].toString();
        media.art = v["art"].toString();
        media.duration = v["duration"].toDouble();
        media.position = v["position"].toDouble();
        if (m_mpris)
            m_mpris->update();
        redrawAll();
        return;
    }
    if (kind == "vim") {
        if (b && !isAgentTab(web->tabId))
            if (const std::string action = vimAction(v["keys"].toString()); !action.empty())
                b->runAction(action);
        return;
    }
    if (kind == "zap") {
        const std::string site = siteOf(web->url());
        const std::string selector = trimmed(v["selector"].toString());
        if (site.empty() || selector.empty() || isPrivate || isAgentTab(web->tabId))
            return;
        boosts.zap(site, selector);
        boosts.save();
        for (WebArea* w : WebArea::all())
            w->setStartScripts(startScriptsFor(w->profile() == "private"));
        if (b)
            b->showToast("Zapped on " + site + ". Undo in Boosts.");
        reloadPages("boosts");
        return;
    }

    // ---- hifi:// pages: only from the page itself, never from a site
    const std::string pageUrl = web->url();
    const std::string name = v["page"].toString();
    if (pageUrl.rfind("hifi://", 0) != 0 || pageName(pageUrl) != name)
        return;
    const std::string action = v["action"].toString();
    Settings& s = Settings::shared();
    const int64_t t = now();
    bool reload = true;

    if (name == "newtab") {
        if (action == "go") {
            goTo(web, b, urlForInput(v["text"].toString(), s.value("search", configuredSearch())));
            reload = false;
        } else if (action == "ask" && b) {
            if (b->current() == web->tabId)
                b->ask(v["text"].toString(), false);
            else
                goTo(web, b, urlForInput(v["text"].toString(), s.value("search", configuredSearch())));
            reload = false;
        } else if (action == "dictate" && b && m_ai && aiOn()) {
            m_ai->dictate(b);
            reload = false;
        } else if (action == "reopen" && b) {
            const int64_t id = v["id"].toInt();
            if (session.restore(id, t)) {
                saveSession();
                b->activate(id);
            }
        }
    } else if (name == "settings") {
        if (action == "set") {
            const std::string key = v["key"].toString();
            if (s.set(key, trimmed(v["value"].toString()))) {
                applySettings();
                if (key == "ai" || key == "agent_notch")
                    agentsChanged();
            } else if (b) {
                b->showToast("That value does not fit " + key);
            }
        } else if (action == "save-rules") {
            writeFile(userRulesPath(), v["text"].toString());
            const size_t n = parseFilterList(v["text"].toString()).size();
            applySettings();
            if (b)
                b->showToast(std::to_string(n) + " rules saved");
        } else if (action == "clear-history") {
            history.clear();
        } else if (action == "clear-site-data") {
            WebArea::clearData("default", true);
            if (b)
                b->showToast("Cookies and site data cleared");
        } else if (action == "clear-cache") {
            std::set<std::string> profiles = {"default"};
            for (const Space& sp : session.spaces())
                profiles.insert(sp.profile);
            for (const std::string& p : profiles)
                WebArea::clearData(p, false);
            if (b)
                b->showToast("Cache cleared");
        } else if (action == "mcp-add") {
            const std::string nm = trimmed(v["name"].toString());
            const std::string cmd = trimmed(v["command"].toString());
            if (!nm.empty() && !cmd.empty()) {
                auto servers = loadMcpServers();
                servers.erase(std::remove_if(servers.begin(), servers.end(), [&](const McpServer& m) { return m.name == nm; }),
                              servers.end());
                McpServer m;
                m.name = nm;
                if (cmd.rfind("http://", 0) == 0 || cmd.rfind("https://", 0) == 0) {
                    m.url = cmd;
                } else {
                    auto parts = splitCommand(cmd);
                    if (!parts.empty()) {
                        m.command = parts.front();
                        m.args.assign(parts.begin() + 1, parts.end());
                    }
                }
                servers.push_back(m);
                saveMcpServers(servers);
            }
        } else if (action == "mcp-enable" || action == "mcp-remove") {
            auto servers = loadMcpServers();
            const std::string nm = v["name"].toString();
            if (action == "mcp-remove")
                servers.erase(std::remove_if(servers.begin(), servers.end(), [&](const McpServer& m) { return m.name == nm; }),
                              servers.end());
            else
                for (McpServer& m : servers)
                    if (m.name == nm)
                        m.enabled = v["on"].toBool();
            saveMcpServers(servers);
        } else if (action == "open-file") {
            std::string path = v["path"].toString();
            // Only our own files and folders.
            const bool ours = path == s.path() || path == userRulesPath() || path == skillPath() ||
                              path.rfind(dataDir() + "/skills", 0) == 0 || path == mcpConfigPath();
            bool skill = false;
            for (const Skill& sk : findSkills())
                if (sk.path == path)
                    skill = true;
            if (ours || skill) {
                if (path == dataDir() + "/skills") {
                    std::error_code ec;
                    std::filesystem::create_directories(path, ec);
                } else if (!std::filesystem::exists(path)) {
                    writeFile(path, "");
                }
                openFile(path);
            }
            reload = false;
        } else if (action == "sleep-all") {
            int n = 0;
            for (const auto& [id, w] : m_pages) {
                bool shown = false;
                for (Browser* x : windows)
                    if (x->shows(id))
                        shown = true;
                if (shown || !w->isAwake() || w->playingAudio())
                    continue;
                if (isAgentTab(id))
                    if (const Tab* tab = session.tab(id))
                        if (auto a = agents.find(tab->space); a != agents.end() && a->second.state == "running")
                            continue;
                w->sleep();
                if (Tab* tab = session.tab(id))
                    tab->sleeping = true;
                ++n;
            }
            if (b)
                b->showToast(std::to_string(n) + " tabs put to sleep");
            redrawAll();
        }
    } else if (name == "history") {
        if (action == "remove")
            history.remove(v["url"].toString());
        else if (action == "clear")
            history.clear();
    } else if (name == "bookmarks") {
        if (action == "pin" && b) {
            const int64_t id = b->openTab(v["url"].toString(), true);
            if (id) {
                b->session().setPage(id, v["url"].toString(), v["title"].toString());
                b->session().pin(id);
                saveSession();
                b->refresh();
                b->showToast("Pinned");
            }
        } else if (action == "remove") {
            bookmarks.remove(v["url"].toString());
        }
    } else if (name == "downloads") {
        const std::string path = v["path"].toString();
        bool known = false;
        for (const Download& dl : downloads.list())
            if (dl.path == path)
                known = true;
        if (action == "open" && known)
            openFile(path);
        else if (action == "show" && known)
            showInFolder(path);
        else if (action == "clear")
            downloads.clearFinished();
        reload = action == "clear";
    } else if (name == "archive") {
        const int64_t id = v["id"].toInt();
        if (action == "restore" && b) {
            if (session.restore(id, t)) {
                saveSession();
                b->activate(id);
            }
        } else if (action == "delete") {
            if (const Tab* tab = session.tab(id); tab && tab->archived) {
                closePage(id);
                session.closeTab(id);
                saveSession();
            }
        } else if (action == "archive-now") {
            // Idle for an hour or more, not pinned, not on screen.
            const auto list = session.autoArchive(t, 1);
            for (int64_t a : list) {
                bool shown = false;
                for (Browser* x : windows)
                    if (x->shows(a))
                        shown = true;
                if (shown || isAgentTab(a)) {
                    session.restore(a, session.tab(a) ? session.tab(a)->lastActive : t);
                    continue;
                }
                for (Browser* x : windows)
                    x->forget(a);
                closePage(a);
            }
            saveSession();
            redrawAll();
        }
    } else if (name == "agents") {
        const std::string id = v["id"].toString();
        if (action == "new") {
            const std::string profile = s.value("agent_profile") == "shared" ? "shared" : "isolated";
            const std::string sid = newAgentSpace(trimmed(v["name"].toString()).empty() ? "Agent" : trimmed(v["name"].toString()),
                                                  profile, "");
            appendAudit({t, sid, "new", "made by the user", "ok"});
        } else if ((action == "takeover" || action == "handback" || action == "stop") && agents.count(id)) {
            setAgentState(id, action == "takeover" ? "user" : action == "handback" ? "running" : "paused");
            appendAudit({t, id, action, "by the user", "ok"});
        } else if (action == "show" && b && agents.count(id)) {
            b->showSpace(id);
            reload = false;
        } else if (action == "close" && agents.count(id)) {
            appendAudit({t, id, "close", "by the user", "ok"});
            closeAgentSpace(id);
        }
    } else if (name == "automations") {
        const std::string id = v["id"].toString();
        if (action == "add") {
            Automation a;
            a.name = trimmed(v["name"].toString());
            a.prompt = trimmed(v["prompt"].toString());
            a.schedule = trimmed(v["schedule"].toString());
            a.url = trimmed(v["url"].toString());
            if (!a.url.empty())
                a.url = urlForInput(a.url, s.value("search", configuredSearch()));
            const std::string sched = a.schedule;
            if (automations.add(a).empty())
                m_automationError = "Hi-Fi did not understand “" + sched +
                                    "”. Try: every day at 8am, weekdays at 9, every 2 hours, monday 9:30.";
            else
                m_automationError.clear();
            automations.save();
        } else if (action == "enable") {
            if (Automation* a = automations.find(id)) {
                Automation copy = *a;
                copy.enabled = v["on"].toBool();
                automations.update(copy);
                automations.save();
            }
        } else if (action == "run" && m_ai) {
            if (Automation* a = automations.find(id)) {
                automations.recordRun(id, a->lastRun, "running", a->lastResult);
                m_ai->runAutomation(id, [](bool, const std::string&) { reloadPages("automations"); });
            }
        } else if (action == "remove") {
            automations.remove(id);
            automations.save();
        }
    } else if (name == "memory") {
        if (action == "add") {
            if (s.flag("memory"))
                remember(trimmed(v["text"].toString()));
            else if (b)
                b->showToast("Memory is off in Settings › AI");
        } else if (action == "edit") {
            const int64_t id = v["id"].toInt();
            const std::string text = trimmed(v["text"].toString());
            if (m_ai)
                m_ai->editMemory(id, text);
            else
                memory.edit(id, text);
        } else if (action == "forget") {
            if (m_ai)
                m_ai->forget(v["id"].toInt());
            else
                memory.remove(v["id"].toInt());
        }
    } else if (name == "projects") {
        const std::string id = v["id"].toString();
        if (action == "add") {
            const std::string nm = trimmed(v["name"].toString());
            if (!nm.empty())
                library.addProject(nm, trimmed(v["instructions"].toString()));
        } else if (action == "start") {
            const std::string c = library.startConversation(v["project"].toString(), "New conversation");
            library.save();
            goTo(web, b, "hifi://answer?c=" + c);
            reload = false;
        } else if (action == "remove") {
            library.removeProject(id);
        } else if (action == "instructions") {
            for (Project& p : library.projects)
                if (p.id == id)
                    p.instructions = v["text"].toString();
        } else if (action == "remove-conversation") {
            library.removeConversation(id);
        }
        library.save();
    } else if (name == "answer") {
        const std::string conv = v["conversation"].toString();
        Conversation* c = library.conversation(conv);
        if (action == "follow-up" && c && m_ai && aiOn()) {
            const std::string text = trimmed(v["text"].toString());
            if (!text.empty())
                m_ai->ask(text, b, 0, conv, c->project);
        } else if (action == "copy") {
            copyText(v["text"].toString());
            if (b)
                b->showToast("Copied");
            reload = false;
        } else if (action == "pin-answer" && c) {
            if (c->project.empty()) {
                std::string saved;
                for (const Project& p : library.projects)
                    if (p.name == "Saved answers")
                        saved = p.id;
                if (saved.empty())
                    saved = library.addProject("Saved answers", "");
                c->project = saved;
            }
            library.save();
            if (b)
                b->showToast("Saved to " + (library.project(c->project) ? library.project(c->project)->name : "the project"));
        } else if (action == "move" && c) {
            const std::string p = v["project"].toString();
            if (p.empty() || library.project(p))
                c->project = p;
            library.save();
        } else if (action == "cancel" && m_ai) {
            m_ai->cancel(conv);
        } else if (action == "poll") {
            // The page asks again while the answer streams in.
        }
    } else if (name == "undo") {
        if (action == "remove")
            undoBin.remove(v["time"].toInt());
    } else if (name == "import") {
        ImportResult r;
        std::string what = "all";
        if (action == "import") {
            const auto found = findImportSources();
            const int64_t i = v["index"].toInt(-1);
            if (i >= 0 && size_t(i) < found.size()) {
                r = importFrom(found[size_t(i)]);
                what = v["what"].toString("all");
            } else {
                r.error = "That browser is no longer there.";
            }
        } else if (action == "import-path") {
            std::string path = trimmed(v["path"].toString());
            if (path.rfind("~/", 0) == 0)
                path = homeDir() + path.substr(1);
            std::error_code ec;
            if (path.size() > 5 && path.substr(path.size() - 5) == ".json") {
                r = importArc(readFile(path));
                what = "spaces";
            } else if (std::filesystem::is_regular_file(path, ec) && fileName(path) == "places.sqlite") {
                r = importPlaces(std::filesystem::path(path).parent_path().string());
            } else if (std::filesystem::exists(std::filesystem::path(path) / "places.sqlite", ec)) {
                r = importPlaces(path);
            } else if (std::filesystem::is_directory(path, ec)) {
                r = importChromium(path);
            } else {
                r.error = "Nothing to import at " + path;
            }
        }
        if (action == "import" || action == "import-path") {
            importResult(r, what, &m_importSummary);
            redrawAll();
        }
    } else if (name == "boosts") {
        const std::string site = trimmed(v["site"].toString());
        if (action == "zap" && b) {
            // Zap on a tab of the site: the one used last, or a new one.
            int64_t target = 0;
            for (int64_t id : b->session().recentlyUsed(b->currentSpace()))
                if (const Tab* tab = b->session().tab(id); tab && siteOf(tab->url) == site) {
                    target = id;
                    break;
                }
            if (!target)
                target = b->openTab("https://" + site);
            else
                b->activate(target);
            base::EventLoop::current()->startTimer(std::chrono::milliseconds(target ? 900 : 0), false, [b] {
                const auto& w = App::get().windows;
                if (std::find(w.begin(), w.end(), b) != w.end())
                    b->zap();
            });
            reload = false;
        } else if (action == "save" && !site.empty()) {
            Boost boost;
            if (const Boost* old = boosts.find(site))
                boost = *old;
            boost.site = siteOf("https://" + site).empty() ? site : siteOf("https://" + site);
            boost.css = v["css"].toString();
            boost.js = v["js"].toString();
            boost.font = trimmed(v["font"].toString());
            boost.dark = v["dark"].toBool();
            boost.enabled = v["enabled"].toBool(true);
            boosts.set(boost);
            boosts.save();
        } else if (action == "remove") {
            boosts.remove(site);
            boosts.save();
        } else if (action == "unzap") {
            boosts.unzap(site, v["selector"].toString());
            boosts.save();
        }
        if (action == "save" || action == "remove" || action == "unzap") {
            for (WebArea* w : WebArea::all())
                w->setStartScripts(startScriptsFor(w->profile() == "private"));
            // Open pages of the site take the change now.
            for (WebArea* w : WebArea::all())
                if (w != web && siteOf(w->url()) == site && w->isAwake())
                    w->reload();
        }
    } else if (name == "shortcuts") {
        if (action == "preset" && s.set("shortcuts", v["value"].toString()))
            applySettings();
    }
    if (reload)
        web->reload();
}

void App::importResult(const ImportResult& r, const std::string& what, std::string* summary)
{
    if (!r.error.empty()) {
        *summary = r.error;
        return;
    }
    const int64_t t = now();
    int marks = 0, visits = 0, spaces = 0, tabs = 0;
    if (what == "all" || what == "bookmarks")
        for (const ImportedBookmark& b : r.bookmarks)
            if (!b.url.empty() && !bookmarks.contains(b.url)) {
                bookmarks.toggle(b.url, b.title, t);
                ++marks;
            }
    if (what == "all" || what == "history") {
        std::vector<ImportedVisit> list = r.history;
        std::sort(list.begin(), list.end(), [](const ImportedVisit& a, const ImportedVisit& b) { return a.time < b.time; });
        for (const ImportedVisit& v : list) {
            history.record(v.url, v.title, v.time * 1000);
            ++visits;
        }
    }
    if (what == "all" || what == "spaces") {
        std::function<void(const std::string&, const ImportedItem&, const std::string&)> pinItem;
        pinItem = [&](const std::string& space, const ImportedItem& item, const std::string& folder) {
            if (item.folder()) {
                const std::string f = session.addFolder(space, item.title.empty() ? "Folder" : item.title, folder);
                for (const ImportedItem& c : item.children)
                    pinItem(space, c, f);
                return;
            }
            const int64_t id = session.addTab(space, item.url, t);
            session.setPage(id, item.url, item.title);
            session.pin(id, folder);
            if (Tab* tab = session.tab(id))
                tab->sleeping = true;
            ++tabs;
        };
        for (const ImportedSpace& sp : r.spaces) {
            const std::string id = session.addSpace(sp.name.empty() ? "Imported" : sp.name);
            if (Space* x = session.space(id); x && !sp.icon.empty())
                x->icon = sp.icon;
            for (const ImportedItem& item : sp.pinned)
                pinItem(id, item, {});
            std::function<void(const ImportedItem&)> addLoose = [&](const ImportedItem& item) {
                if (item.folder()) {
                    for (const ImportedItem& c : item.children)
                        addLoose(c);
                    return;
                }
                const int64_t tab = session.addTab(id, item.url, t);
                session.setPage(tab, item.url, item.title);
                if (Tab* x = session.tab(tab))
                    x->sleeping = true;
                ++tabs;
            };
            for (const ImportedItem& item : sp.tabs)
                addLoose(item);
            ++spaces;
        }
        saveSession();
    }
    std::vector<std::string> parts;
    if (marks)
        parts.push_back(std::to_string(marks) + " bookmarks");
    if (visits)
        parts.push_back(std::to_string(visits) + " pages of history");
    if (spaces)
        parts.push_back(std::to_string(spaces) + " spaces with " + std::to_string(tabs) + " tabs");
    std::string out;
    for (size_t i = 0; i < parts.size(); ++i)
        out += (i ? (i + 1 == parts.size() ? " and " : ", ") : "") + parts[i];
    *summary = out.empty() ? "Nothing new to import." : out + ".";
}

// ---- media (MPRIS) ---------------------------------------------------------------------------------

void App::mediaCommand(const std::string& command)
{
    if (command.rfind("open:", 0) == 0) {
        Browser* b = mainWindow();
        if (!b)
            b = newWindow(false);
        b->openTab(command.substr(5));
        b->window().activate();
        return;
    }
    if (!media.tab)
        return;
    WebArea* web = page(media.tab);
    if (command == "raise") {
        const Tab* t = session.tab(media.tab);
        Browser* b = web ? hostOf(web) : nullptr;
        if (!b)
            b = mainWindow();
        if (!b || !t)
            return;
        if (b->currentSpace() != t->space)
            b->showSpace(t->space);
        b->activate(media.tab);
        b->window().activate();
        return;
    }
    if (!web || !web->isAwake())
        return;
    // Agents' pages are theirs: nothing from MPRIS reaches them.
    if (isAgentTab(media.tab))
        return;
    if (command.rfind("seek:", 0) == 0) {
        try {
            media.position = std::stod(command.substr(5));
        } catch (...) {
        }
    } else if (command == "play" || command == "pause" || command == "toggle") {
        media.playing = command == "play" ? true : command == "pause" ? false : !media.playing;
    }
    const int64_t tab = media.tab;
    web->evaluate(mediaCommandScript(command), [this, tab, command](bool ok, std::string result) {
        if (command == "pip" && (!ok || result == "false"))
            if (const WebArea* w = page(tab))
                if (Browser* b = hostOf(const_cast<WebArea*>(w)))
                    b->showToast("This video cannot float in a window of its own");
    });
    if (m_mpris)
        m_mpris->update();
}

// ---- agent spaces ----------------------------------------------------------------------------------

void App::agentsChanged()
{
    // What the agents' pages show now, and whether one waits for the user.
    for (auto& [id, a] : agents) {
        a.needsYou = false;
        for (const auto& [rid, r] : reviews)
            if (r->space == id)
                a.needsYou = true;
        for (int64_t tab : session.recentlyUsed(id))
            if (const Tab* t = session.tab(tab); t && !t->archived) {
                if (WebArea* web = page(tab)) {
                    a.url = web->url();
                    a.title = web->title();
                } else {
                    a.url = t->url;
                    a.title = t->title;
                }
                break;
            }
        if (const Space* s = session.space(id))
            a.name = s->name;
    }
    std::vector<AgentSpace> list;
    for (const auto& [id, a] : agents)
        list.push_back(a);
    writeAgentsFile(list);

    // The notch: a live activity for each agent at work, or waiting for the user.
    dbus::Proxy* p = (Settings::shared().flag("agent_notch") && !budgetMode) ? island() : nullptr;
    std::set<std::string> shown;
    if (p)
        for (const AgentSpace& a : list) {
            if (!(a.state == "running" || a.state == "paused" || a.state == "user" || a.needsYou))
                continue;
            const std::string key = "hifi-" + a.id;
            p->send("setActivity", key, a.name, stateText(a), stateColor(a.state, a.needsYou));
            if (a.steps > 0)
                p->send("setProgress", key, std::clamp(double(a.step) / double(a.steps), 0.0, 1.0));
            shown.insert(key);
        }
    if (dbus::Proxy* q = island())
        for (const std::string& key : islandShown())
            if (!shown.count(key))
                q->send("clearActivity", key);
    islandShown() = shown;
    if (m_dbus)
        m_dbus->emitSignal("AgentsChanged");
    redrawAll();
}

std::string App::newAgentSpace(const std::string& name, const std::string& profileMode, const std::string& url)
{
    const std::string id = session.addSpace(name, "teal", "agent");
    if (Space* s = session.space(id)) {
        s->profile = profileMode == "shared" ? "default" : "agent-" + id;
        s->icon = name.empty() ? "A" : std::string(1, char(std::toupper(static_cast<unsigned char>(name[0]))));
        s->owner = "agent";
    }
    AgentSpace a;
    a.id = id;
    a.name = name;
    a.state = "idle";
    agents[id] = a;
    // Only web addresses: an agent never opens our own pages or the user's files.
    if (!url.empty() && url.rfind("hifi://", 0) != 0 && url.rfind("file:", 0) != 0) {
        const std::string u = urlForInput(url, Settings::shared().value("search", configuredSearch()));
        session.addTab(id, u, now());
    }
    saveSession();
    agentsChanged();
    return id;
}

void App::closeAgentSpace(const std::string& id)
{
    const Space* s = session.space(id);
    if (!s || s->owner != "agent")
        return;
    const std::string profile = s->profile;
    // What waits for the user goes unanswered: no.
    std::vector<uint64_t> waiting;
    for (const auto& [rid, r] : reviews)
        if (r->space == id)
            waiting.push_back(rid);
    for (uint64_t rid : waiting)
        answerReview(rid, false, {});
    for (Browser* b : windows)
        if (!b->isPrivate() && b->currentSpace() == id) {
            std::string other;
            for (const Space& x : session.spaces())
                if (x.owner == "user" && x.id != id) {
                    other = x.id;
                    break;
                }
            if (!other.empty())
                b->showSpace(other);
        }
    for (int64_t tab : session.tabsIn(id, true)) {
        for (Browser* b : windows)
            b->forget(tab);
        closePage(tab);
    }
    session.removeSpace(id);
    agents.erase(id);
    // An isolated space's logins and data go with it.
    if (profile.rfind("agent-", 0) == 0) {
        WebArea::clearData(profile, true);
        std::string safe;
        for (char c : profile)
            safe += (std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_') ? c : '_';
        std::error_code ec;
        std::filesystem::remove_all(dataDir() + "/profiles/" + safe, ec);
    }
    saveSession();
    agentsChanged();
}

void App::setAgentState(const std::string& id, const std::string& state)
{
    auto it = agents.find(id);
    if (it == agents.end())
        return;
    const std::string was = it->second.state;
    it->second.state = state;
    if (state == "user")
        it->second.lastAction = "You took over";
    else if (state == "paused")
        it->second.lastAction = "Stopped by you";
    else if (state == "running" && was == "user")
        it->second.lastAction = "Handed back";
    if (state == "running" && (was == "user" || was == "paused")) {
        if (m_agentServer)
            m_agentServer->handedBack(id);
        if (handedBack)
            handedBack(id);
    }
    // While the user has the page, the agent's pending questions are moot.
    if (state == "user" || state == "paused") {
        std::vector<uint64_t> waiting;
        for (const auto& [rid, r] : reviews)
            if (r->space == id)
                waiting.push_back(rid);
        for (uint64_t rid : waiting)
            answerReview(rid, false, {});
    }
    agentsChanged();
}

// ---- approvals -------------------------------------------------------------------------------------

std::shared_ptr<PendingReview> App::addReview(PendingReview r)
{
    r.id = m_nextReview++;
    auto p = std::make_shared<PendingReview>(std::move(r));
    reviews[p->id] = p;
    // The notch asks too: a click there answers as well as the card does.
    if (dbus::Proxy* is = island()) {
        std::string agent = "Agent";
        if (auto a = agents.find(p->space); a != agents.end())
            agent = a->second.name;
        std::string detail = p->review.detail;
        for (const ReviewValue& v : p->review.values)
            detail += (detail.empty() ? "" : "\n") + v.label + ": " + v.value;
        const dbus::Reply reply = is->call("requestApproval", agent, p->review.title, detail);
        if (!reply.isError())
            p->islandId = reply.value<uint32_t>().value_or(0);
        if (p->islandId && g_islandTimer < 0)
            g_islandTimer = base::EventLoop::current()->startTimer(std::chrono::milliseconds(600), true, [this] { pollIsland(); });
    }
    for (Browser* b : windows)
        if (!b->isPrivate())
            b->showReview(p);
    if (windows.empty() || std::all_of(windows.begin(), windows.end(), [](Browser* b) { return b->isPrivate(); }))
        if (Browser* b = newWindow(false))
            b->showReview(p);
    agentsChanged();
    return p;
}

void App::answerReview(uint64_t id, bool allow, const std::map<std::string, std::string>& values)
{
    auto it = reviews.find(id);
    if (it == reviews.end())
        return;
    std::shared_ptr<PendingReview> r = it->second;
    reviews.erase(it);
    for (Browser* b : windows)
        b->reviewGone(id);
    // The values the user left: the ones shown, with what was edited.
    std::map<std::string, std::string> out;
    for (const ReviewValue& v : r->review.values)
        out[v.label] = v.value;
    for (const auto& [k, v] : values)
        out[k] = v;
    appendAudit({now(), r->space, "approval", r->review.title, allow ? "allowed" : "denied"});
    if (r->answer)
        r->answer(allow, out);
    if (reviews.empty() && g_islandTimer >= 0) {
        base::EventLoop::current()->stopTimer(g_islandTimer);
        g_islandTimer = -1;
    }
    agentsChanged();
}

void App::pollIsland()
{
    dbus::Proxy* is = island();
    std::vector<std::pair<uint64_t, bool>> answered;
    bool waiting = false;
    for (auto& [id, r] : reviews) {
        if (!r->islandId)
            continue;
        if (!is) {
            r->islandId = 0;
            continue;
        }
        const dbus::Reply reply = is->call("approvalAnswer", r->islandId);
        if (reply.isError())
            continue;
        const int32_t a = reply.value<int32_t>().value_or(-2);
        if (a == 1 || a == 0)
            answered.push_back({id, a == 1});
        else if (a == -2)
            r->islandId = 0;  // the notch no longer knows it (it restarted): the card still asks
        else
            waiting = true;
    }
    for (const auto& [id, allow] : answered)
        answerReview(id, allow, {});
    if (!waiting && g_islandTimer >= 0) {
        base::EventLoop::current()->stopTimer(g_islandTimer);
        g_islandTimer = -1;
    }
}

// ---- AI ----------------------------------------------------------------------------------------------

bool App::aiOn() const { return Settings::shared().flag("ai"); }

bool App::intelligenceRunning() const { return m_ai && !budgetMode && m_ai->intelligenceRunning(); }

std::vector<Memory> App::memories()
{
    if (m_ai)
        return m_ai->memories();
    return memory.list();
}

void App::remember(const std::string& text)
{
    if (text.empty() || !Settings::shared().flag("memory"))
        return;
    if (m_ai)
        m_ai->remember(text);
    else
        memory.add(text, now());
}

void App::runAutomations()
{
    static time_t since = time(nullptr);
    const time_t t = time(nullptr);
    if (!aiOn() || !m_ai || budgetMode) {
        since = t;
        return;
    }
    for (const std::string& id : automations.due(t, since))
        m_ai->runAutomation(id, [this, id](bool ok, const std::string& result) {
            reloadPages("automations");
            const Automation* a = automations.find(id);
            if (a && a->notify)
                notify(a->name.empty() ? "Automation" : a->name,
                       ok ? result.substr(0, 200) : "Did not finish: " + result.substr(0, 160));
        });
    since = t;
}

// ---- misc --------------------------------------------------------------------------------------------

void App::openFile(const std::string& path)
{
    if (path.empty())
        return;
    spawnDetached({"xdg-open", path});
}

void App::showInFolder(const std::string& path)
{
    if (dbus::Connection* bus = this->bus()) {
        dbus::Proxy fm(bus, "org.freedesktop.FileManager1", "/org/freedesktop/FileManager1", "org.freedesktop.FileManager1");
        fm.setTimeout(std::chrono::milliseconds(800));
        const dbus::Reply r = fm.call("ShowItems", std::vector<std::string> {"file://" + path}, std::string());
        if (!r.isError())
            return;
    }
    spawnDetached({"xdg-open", std::filesystem::path(path).parent_path().string()});
}

void App::copyText(const std::string& text) { ui::Clipboard::setText(text, ui::ClipboardMode::Clipboard); }

void App::toast(const std::string& text)
{
    for (Browser* b : windows)
        if (b->window().isActive()) {
            b->showToast(text);
            return;
        }
    if (Browser* b = mainWindow())
        b->showToast(text);
}

void App::notify(const std::string& title, const std::string& body)
{
    // The notch shows it; without the notch, the desktop's notifications do.
    if (dbus::Proxy* p = island()) {
        const dbus::Reply r = p->call("toast", title, body);
        if (!r.isError())
            return;
    }
    if (!budgetMode)
        spawnDetached({"notify-send", "--app-name=Hi-Fi", "--icon=hi-fi", title, body});
}

// ---- downloads ---------------------------------------------------------------------------------------

void App::watchDownloads()
{
    WebArea::downloadPath = [this](const std::string& url, const std::string& suggested) {
        WebArea::DownloadTarget target;
        int64_t id = now();
        while (downloads.find(id))
            ++id;
        target.id = id;
        target.path = uniquePath(downloadDir(), safeFileName(suggested, url));
        downloads.start(url, target.path, id);
        ++m_runningDownloads;
        toast("Downloading " + fileName(target.path));
        reloadPages("downloads");
        return target;
    };
    WebArea::downloadProgress = [this](int64_t id, int64_t written, int64_t expected) {
        downloads.progress(id, written, expected);
        // The notch's Downloads widget reads the file: keep it current, but not on every packet.
        const int64_t t = now();
        if (t - m_lastDownloadSave >= 1000) {
            m_lastDownloadSave = t;
            downloads.save();
        }
    };
    WebArea::downloadFinished = [this](int64_t id, bool ok) {
        downloads.finish(id, ok);
        m_runningDownloads = std::max(0, m_runningDownloads - 1);
        if (const Download* d = downloads.find(id)) {
            const std::string name = fileName(d->path);
            if (ok) {
                toast("Downloaded " + name);
                notify("Downloaded", name);
            } else {
                toast("Download failed: " + name);
            }
        }
        reloadPages("downloads");
    };
}

// ---- services ----------------------------------------------------------------------------------------

void App::startServices()
{
    m_agentServer = std::make_unique<AgentServer>();
    if (!m_agentServer->listen())
        std::fprintf(stderr, "hi-fi: the agent socket could not be opened (%s)\n", agentSocketPath().c_str());
    m_mpris = std::make_unique<Mpris>();
    publishDBus();
}

void App::publishDBus()
{
    dbus::Connection* bus = this->bus();
    if (!bus)
        return;
    if (!bus->requestName(kBusName))
        std::fprintf(stderr, "hi-fi: %s is taken; D-Bus control stays with the other Hi-Fi\n", kBusName);
    m_dbus = std::make_unique<dbus::Object>(bus, kBusPath, kBusName);
    // The same JSON requests as `hi-fi agent` sends to the socket; the answer comes when the step is done.
    m_dbus->addMethod(
            "Agent", "s", "s",
            [this](dbus::MethodCall& call) {
                std::string request;
                if (!call.read(request)) {
                    call.replyError("org.freedesktop.DBus.Error.InvalidArgs", "Agent takes one JSON string");
                    return;
                }
                auto held = std::make_shared<dbus::MethodCall>(call);
                if (!m_agentServer) {
                    held->reply(std::string(R"({"ok":false,"error":"the agent server is not running"})"));
                    return;
                }
                m_agentServer->handle(request, [held](const std::string& out) { held->reply(out); });
            },
            dbus::ArgumentNames {{"request"}, {"reply"}});
    m_dbus->addMethod(
            "Open",
            [this](const std::string& url) {
                Browser* b = mainWindow();
                if (!b)
                    b = newWindow(false);
                b->openTab(urlForInput(url, Settings::shared().value("search", configuredSearch())));
                b->window().activate();
            },
            dbus::ArgumentNames {{"url"}, {}});
    m_dbus->addMethod(
            "NewWindow", [this](bool isPrivate) { newWindow(isPrivate)->window().activate(); },
            dbus::ArgumentNames {{"private"}, {}});
    m_dbus->addMethod("Show", [this] {
        Browser* b = mainWindow();
        if (!b)
            b = newWindow(false);
        b->window().activate();
    });
    m_dbus->addMethod(
            "Ask",
            [this](const std::string& question) {
                Browser* b = mainWindow();
                if (!b)
                    b = newWindow(false);
                b->ask(question, false);
                b->window().activate();
            },
            dbus::ArgumentNames {{"question"}, {}});
    auto stateMethod = [this](const char* name, const char* state) {
        m_dbus->addMethod(
                name,
                [this, name, state](const std::string& space) {
                    if (!agents.count(space))
                        return false;
                    setAgentState(space, state);
                    appendAudit({now(), space, name, "over D-Bus", "ok"});
                    return true;
                },
                dbus::ArgumentNames {{"space"}, {"done"}});
    };
    stateMethod("Takeover", "user");
    stateMethod("Handback", "running");
    stateMethod("Stop", "paused");
    m_dbus->addMethod(
            "Spaces",
            [this] {
                std::vector<AgentSpace> list;
                for (const auto& [id, a] : agents)
                    list.push_back(a);
                return agentsJson(list);
            },
            dbus::ArgumentNames {{}, {"json"}});
    m_dbus->addSignal("AgentsChanged", "");
    m_dbus->publish();
}

} // namespace hifi
