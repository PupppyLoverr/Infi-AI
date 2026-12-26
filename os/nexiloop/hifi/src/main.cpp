// Hi-Fi: the nexiloop browser, on WPE WebKit (cutefish-webkit, a shared system library).
// A sidebar of Spaces and tabs; one field for an address or a search; background tabs sleep to
// save memory; and agents, which work in Spaces of their own through the `hifi-browser`
// command and stop for the user's approval before anything that spends, deletes or sends.

#include <WebKit/WKMainRunLoop.h>
#include <WebKit/WKRunLoop.h>

#include <malloc.h>
#include <sys/epoll.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <ctime>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "actionlog.h"
#include "agent.h"
#include "ask_query.h"
#include "base/event_loop.h"
#include "base/json.h"
#include "base/process.h"
#include "chrome.h"
#include "config.h"
#include "control.h"
#include "history.h"
#include "importer.h"
#include "page_script.h"
#include "panel.h"
#include "policy.h"
#include "sidebar.h"
#include "single_instance.h"
#include "spaces.h"
#include "stats.h"
#include "ui/application.h"
#include "ui/event.h"
#include "ui/painter.h"
#include "ui/text_field.h"
#include "ui/theme.h"
#include "ui/view.h"
#include "ui/window.h"
#include "ui/window_header.h"
#include "web_area.h"

using namespace cutefish;
using base::json::Value;
using hifi::PanelRow;

namespace {
constexpr double kHeader = 38;
constexpr double kGap = 8;      // around the page's card
constexpr double kRadius = 10;
constexpr double kPanel = 348;
constexpr int kMaxTaskSteps = 12;

int64_t epochNow()
{
    return int64_t(::time(nullptr));
}

double monotonic()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::string hostOf(const std::string& url)
{
    const size_t scheme = url.find("://");
    if (scheme == std::string::npos)
        return {};
    size_t start = scheme + 3;
    size_t end = url.find_first_of("/?#", start);
    std::string host = url.substr(start, end == std::string::npos ? std::string::npos : end - start);
    if (host.rfind("www.", 0) == 0)
        host = host.substr(4);
    return host;
}

std::string clock(int64_t time)
{
    const time_t t = time_t(time);
    char buf[32];
    std::strftime(buf, sizeof buf, "%d %b %H:%M", std::localtime(&t));
    return buf;
}

Value errorReply(const std::string& message)
{
    return Value::object({{"ok", false}, {"error", message}});
}

// A button of the top bar, drawn with one of Hi-Fi's glyphs.
class IconButton : public ui::View
{
public:
    explicit IconButton(std::string icon)
        : m_icon(std::move(icon))
    {
        setTracksHover(true);
    }
    void setIcon(std::string icon)
    {
        if (m_icon == icon)
            return;
        m_icon = std::move(icon);
        requestPaint();
    }
    void setChecked(bool checked)
    {
        if (m_checked == checked)
            return;
        m_checked = checked;
        requestPaint();
    }
    void setEnabledLook(bool enabled)
    {
        if (m_enabled == enabled)
            return;
        m_enabled = enabled;
        requestPaint();
    }
    void setBadge(bool badge)
    {
        if (m_badge == badge)
            return;
        m_badge = badge;
        requestPaint();
    }
    bool acceptsPointer() const override { return true; }
    void hoverChanged() override { requestPaint(); }
    void pointerRelease(const ui::PointerEvent& event) override
    {
        if (event.button == ui::MouseButton::Left && localRect().contains(event.position) && onClicked)
            onClicked();
    }
    void paint(ui::Painter& painter) override
    {
        const ui::RectF r = localRect();
        const ui::Theme& theme = ui::Theme::current();
        if (m_checked)
            painter.fillRoundedRect(r, 9, accent.withAlpha(0.18));
        else if (isHovered())
            painter.fillRoundedRect(r, 9, theme.text.withAlpha(0.08));
        const double side = 17;
        hifi::drawIcon(painter, m_icon, {(r.width - side) / 2, (r.height - side) / 2, side, side},
                       m_checked || m_icon == "star-filled" ? accent : theme.text.withAlpha(m_enabled ? 0.82 : 0.3));
        if (m_badge)
            painter.fillEllipse({r.width - 11, 3, 8, 8}, ui::Color::rgb(0xFF9F0A));
    }
    std::function<void()> onClicked;
    ui::Color accent = ui::Color::rgb(0x2F7BF6);

private:
    std::string m_icon;
    bool m_checked = false, m_enabled = true, m_badge = false;
};

// Back, forward, reload, the field, and the buttons for the panels: views of the window, placed
// in the sidebar (or in a row over the page when the sidebar shows icons only).
struct TopBar
{
    IconButton *back, *forward, *reload;
    ui::TextField* field;
    IconButton *star, *agent, *history, *bookmarks, *settings;
};

// A Space as it runs: its tabs' pages.
struct SpaceView
{
    std::string id;
    std::vector<WebArea*> pages;
    int current = 0;
    double lastAgentOp = 0;   // monotonic seconds
    bool takenOver = false;   // the user holds it: the agent's actions are refused
};

// What an agent asked to do in a page.
struct ActionRequest
{
    std::string space;
    WebArea* web = nullptr;
    std::string action, ref, value;
    double dy = 0;
    int client = -1;  // the control connection that waits, -1 for Hi-Fi's own agent
    std::function<void(Value)> done;
};

struct Pending
{
    int64_t id = 0;
    ActionRequest request;
    hifi::Target target;
    hifi::Verdict verdict;
};

enum class PanelMode { None, Agent, History, Bookmarks, Settings };

class Root : public ui::View
{
public:
    Root(ui::Window& window, ui::Theme systemTheme)
        : m_window(window)
        , m_systemTheme(std::move(systemTheme))
        , m_settings(hifi::loadSettings())
        , header(addChild<ui::WindowHeader>(kHeader))
        , sidebar(addChild<hifi::Sidebar>())
        , panel(addChild<hifi::Panel>())
    {
        header->setButtonsCentered(true);
        m_bar.back = addChild<IconButton>("back");
        m_bar.forward = addChild<IconButton>("forward");
        m_bar.reload = addChild<IconButton>("reload");
        m_bar.field = addChild<ui::TextField>();
        m_bar.star = addChild<IconButton>("star");
        m_bar.agent = addChild<IconButton>("sparkle");
        m_bar.history = addChild<IconButton>("clock");
        m_bar.bookmarks = addChild<IconButton>("bookmarks");
        m_bar.settings = addChild<IconButton>("gear");
        bar = &m_bar;
        bar->field->setPlaceholder("Search or enter an address");
        bar->field->setFrameVisible(false);
        panel->setVisible(false);
        sidebar->onAgent = [this](bool on) {
            if ((m_mode == PanelMode::Agent) != on)
                togglePanel(PanelMode::Agent);
        };

        bar->field->onAccepted = [this] { open(hifi::urlForInput(bar->field->text(), searchUrl())); };
        bar->back->onClicked = [this] { current()->back(); };
        bar->forward->onClicked = [this] { current()->forward(); };
        bar->reload->onClicked = [this] { current()->reload(); };
        bar->star->onClicked = [this] { toggleBookmark(); };
        bar->agent->onClicked = [this] { togglePanel(PanelMode::Agent); };
        bar->history->onClicked = [this] { togglePanel(PanelMode::History); };
        bar->bookmarks->onClicked = [this] { togglePanel(PanelMode::Bookmarks); };
        bar->settings->onClicked = [this] { togglePanel(PanelMode::Settings); };

        sidebar->onSpace = [this](int index) { showSpace(index); };
        sidebar->onNewSpace = [this] { newUserSpace(); };
        sidebar->onSpaceMenu = [this](int index) { closeSpace(m_store.spaces()[size_t(index)].id); };
        sidebar->onTab = [this](int index) { select(index); };
        sidebar->onCloseTab = [this](int index) { closeTab(currentSpace().id, index); };
        sidebar->onPinTab = [this](int index) {
            WebArea* web = currentSpace().pages[size_t(index)];
            web->pinned = !web->pinned;
            m_dirty = true;
            refreshSidebar();
        };
        sidebar->onNewTab = [this] { newTab(); };

        panel->onClose = [this] { togglePanel(m_mode); };
        panel->onRow = [this](const std::string& id, const std::string& part) { rowUsed(id, part); };
        panel->onInput = [this](const std::string& text) { runTask(text); };

        // The Spaces of the last session come back with their tabs asleep, but for the one in
        // front: a restored session costs one live page.
        for (const hifi::Space& space : m_store.spaces()) {
            SpaceView view;
            view.id = space.id;
            m_views.push_back(std::move(view));
        }
        for (size_t i = 0; i < m_store.spaces().size(); ++i) {
            const hifi::Space space = m_store.spaces()[i];
            SpaceView& view = m_views[i];
            for (const hifi::TabState& tab : space.tabs) {
                if (tab.url.empty() || tab.url == "about:blank")
                    continue;
                WebArea* web = makePage(space, true, tab.url, tab.title);
                web->pinned = tab.pinned;
                view.pages.push_back(web);
            }
            if (view.pages.empty())
                view.pages.push_back(makePage(space, false, {}, {}));
            view.current = std::clamp(space.current, 0, int(view.pages.size()) - 1);
        }
        applyLook();
        showSpace(0);

        m_tick = base::EventLoop::current()->startTimer(std::chrono::seconds(1), true, [this] { tick(); });
        m_controlFd = hifi::listenControl();
        if (m_controlFd >= 0)
            m_controlWatch = base::EventLoop::current()->watch(m_controlFd, EPOLLIN, [this](uint32_t) { acceptClients(); });
        writeStatus();
    }

    ~Root() override
    {
        if (m_tick >= 0)
            base::EventLoop::current()->stopTimer(m_tick);
        persist();
        for (auto& [fd, client] : m_clients) {
            base::EventLoop::current()->unwatch(client.watch);
            ::close(fd);
        }
        if (m_controlFd >= 0) {
            base::EventLoop::current()->unwatch(m_controlWatch);
            ::close(m_controlFd);
            ::unlink(hifi::controlSocketPath().c_str());
        }
        ::unlink(statusPath().c_str());
    }

    // ---- Spaces and tabs -------------------------------------------------------------------

    SpaceView& currentSpace() { return m_views[size_t(m_space)]; }
    WebArea* current() { return currentSpace().pages[size_t(currentSpace().current)]; }

    SpaceView* viewOf(const std::string& id)
    {
        for (SpaceView& view : m_views)
            if (view.id == id)
                return &view;
        return nullptr;
    }

    bool alive(const WebArea* web) const
    {
        for (const SpaceView& view : m_views)
            if (std::find(view.pages.begin(), view.pages.end(), web) != view.pages.end())
                return true;
        return false;
    }

    std::string searchUrl() const { return m_settings.search.empty() ? hifi::kDefaultSearch : m_settings.search; }

    WebArea* makePage(const hifi::Space& space, bool asleep, const std::string& url, const std::string& title)
    {
        WebOptions options;
        if (space.agent && space.isolated) {
            options.profileDir = hifi::SpaceStore::profileDir(space.id);
            hifi::makeDirs(options.profileDir);
        }
        // A tab with no address starts without a web process: the new tab page is drawn here.
        options.asleep = asleep || url.empty() || url == "about:blank";
        options.url = url;
        options.title = title;
        WebArea* web = addChild<WebArea>(options);
        web->setCornerRadius(kRadius);
        web->setVisible(false);
        web->setShown(false);
        web->lastShown = monotonic();
        web->onFrame = [this, web] { pageChanged(web); };
        return web;
    }

    // A tab at the end of the Space; it comes to the front when the Space is the one shown and
    // `front` is asked for.
    WebArea* addTab(const std::string& spaceId, bool front)
    {
        SpaceView* view = viewOf(spaceId);
        const hifi::Space* space = m_store.find(spaceId);
        if (!view || !space)
            return nullptr;
        WebArea* web = makePage(*space, false, {}, {});
        view->pages.push_back(web);
        if (front) {
            view->current = int(view->pages.size()) - 1;
            if (view == &currentSpace())
                select(view->current);
        }
        m_dirty = true;
        requestLayout();
        refreshSidebar();
        return web;
    }

    void newTab()
    {
        addTab(currentSpace().id, true);
        bar->field->setText({});
        bar->field->setFocus();
    }

    void closeTab(const std::string& spaceId, int index)
    {
        SpaceView* view = viewOf(spaceId);
        if (!view || index < 0 || index >= int(view->pages.size()))
            return;
        WebArea* web = view->pages[size_t(index)];
        dropPendingFor(web);
        if (m_task.web == web)
            stopTask("The tab was closed.");
        view->pages.erase(view->pages.begin() + index);
        std::shared_ptr<View> gone = takeChild(web);
        base::EventLoop::current()->post([gone] {});
        if (view->pages.empty()) {
            if (const hifi::Space* space = m_store.find(spaceId))
                view->pages.push_back(makePage(*space, false, {}, {}));
        }
        if (view->current > index || view->current >= int(view->pages.size()))
            view->current = std::max(0, view->current - 1);
        m_dirty = true;
        if (view == &currentSpace())
            select(view->current);
        else
            refreshSidebar();
    }

    void showSpace(int index)
    {
        m_space = std::clamp(index, 0, int(m_views.size()) - 1);
        select(currentSpace().current);
        if (m_mode != PanelMode::None)
            refreshPanel();
    }

    void select(int index)
    {
        SpaceView& space = currentSpace();
        space.current = std::clamp(index, 0, int(space.pages.size()) - 1);
        for (SpaceView& view : m_views) {
            for (size_t i = 0; i < view.pages.size(); ++i) {
                const bool shown = &view == &space && int(i) == space.current;
                view.pages[i]->setVisible(shown);
                view.pages[i]->setShown(shown);
            }
        }
        current()->wake();
        const std::string url = current()->url();
        bar->field->setText(url == "about:blank" ? std::string() : url);
        bar->field->setCursorPosition(0);
        m_dirty = true;
        updateChrome();
        refreshSidebar();
        requestLayout();
    }

    void open(const std::string& url)
    {
        bar->field->setText(url);
        bar->field->setCursorPosition(0);
        current()->opened = true;
        current()->load(url);
        current()->setFocus();
        m_dirty = true;
    }

    void newUserSpace()
    {
        int count = 0;
        for (const hifi::Space& s : m_store.spaces())
            count += s.agent ? 0 : 1;
        const hifi::Space space = m_store.create("Space " + std::to_string(count + 1), false, false, {}, epochNow());
        SpaceView view;
        view.id = space.id;
        view.pages.push_back(makePage(space, false, {}, {}));
        m_views.push_back(std::move(view));
        m_dirty = true;
        showSpace(int(m_views.size()) - 1);
        bar->field->setFocus();
    }

    std::string newAgentSpace(const std::string& name, const std::string& owner, bool isolated)
    {
        const hifi::Space space = m_store.create(name, true, isolated, owner, epochNow());
        SpaceView view;
        view.id = space.id;
        view.pages.push_back(makePage(space, false, {}, {}));
        view.lastAgentOp = monotonic();
        // m_views may move: the Space shown is found again by its id.
        const std::string shown = currentSpace().id;
        m_views.push_back(std::move(view));
        for (size_t i = 0; i < m_views.size(); ++i)
            if (m_views[i].id == shown)
                m_space = int(i);
        m_dirty = true;
        requestLayout();
        refreshSidebar();
        writeStatus();
        return space.id;
    }

    bool closeSpace(const std::string& id)
    {
        SpaceView* view = viewOf(id);
        if (!view)
            return false;
        const std::string shown = currentSpace().id;
        const hifi::Space* space = m_store.find(id);
        const bool isolated = space && space->agent && space->isolated;
        if (!m_store.remove(id))
            return false;
        for (WebArea* web : view->pages) {
            dropPendingFor(web);
            if (m_task.web == web)
                stopTask("The Space was closed.");
            std::shared_ptr<View> gone = takeChild(web);
            base::EventLoop::current()->post([gone] {});
        }
        m_views.erase(m_views.begin() + (view - m_views.data()));
        // An isolated Space's cookies and site data go with it.
        if (isolated && id.rfind("sp-", 0) == 0) {
            base::Process::startDetached("rm", {"-rf", "--", hifi::SpaceStore::profileDir(id)});
        }
        m_space = 0;
        for (size_t i = 0; i < m_views.size(); ++i)
            if (m_views[i].id == shown)
                m_space = int(i);
        m_dirty = true;
        showSpace(m_space);
        writeStatus();
        return true;
    }

    // Another `hifi` handed its links over: each opens in a new tab of the Space shown, or in
    // the current tab while that is still empty.
    void takeHandoff(const hifi::Handoff& handoff)
    {
        bool first = true;
        for (const std::string& url : handoff.addresses) {
            if (!(first && !current()->opened && current()->url().empty()))
                addTab(currentSpace().id, true);
            first = false;
            open(url);
        }
        if (handoff.addresses.empty() && handoff.newWindowOnly && (current()->opened || !current()->url().empty()))
            newTab();
        if (!handoff.question.empty())
            pendingQuestion = handoff.question;
    }

    void pageChanged(WebArea* web)
    {
        if (!alive(web))
            return;
        const std::string title = web->title();
        const std::string url = web->url();
        const bool isCurrent = web == current();
        if (web->lastTitle == title && web->lastUrl == url && !isCurrent)
            return;
        const bool changed = web->lastTitle != title || web->lastUrl != url;
        web->lastTitle = title;
        web->lastUrl = url;
        if (changed) {
            // What an agent reads in a Space of its own is not the user's history.
            const hifi::Space* space = spaceOf(web);
            if (space && !space->agent)
                m_history.record(url, title, epochNow());
            m_dirty = true;
            refreshSidebar();
        }
        if (!isCurrent)
            return;
        if (!pendingQuestion.empty() && !title.empty() && url != "about:blank" && !web->loading()) {
            const std::string question = pendingQuestion;
            pendingQuestion.clear();
            // Not from inside the frame callback: the panel changes the layout.
            base::EventLoop::current()->post([this, question] {
                if (m_mode != PanelMode::Agent)
                    togglePanel(PanelMode::Agent);
                runTask(question);
            });
        }
        if (changed) {
            if ((!bar->field->hasFocus() || bar->field->text().empty()) && !url.empty() && url != "about:blank") {
                bar->field->setText(url);
                bar->field->setCursorPosition(0);
            }
            updateChrome();
            if (m_mode == PanelMode::History)
                refreshPanel();
        }
    }

    const hifi::Space* spaceOf(const WebArea* web)
    {
        for (const SpaceView& view : m_views)
            if (std::find(view.pages.begin(), view.pages.end(), web) != view.pages.end())
                return m_store.find(view.id);
        return nullptr;
    }

    void updateChrome()
    {
        WebArea* web = current();
        const std::string title = web->title();
        const std::string caption = title.empty() ? "Hi-Fi" : title + " \xE2\x80\x94 Hi-Fi";
        if (caption != m_caption) {
            m_caption = caption;
            m_window.setTitle(caption);
        }
        bar->back->setEnabledLook(web->canGoBack());
        bar->forward->setEnabledLook(web->canGoForward());
        bar->star->setIcon(m_bookmarks.has(web->url()) ? "star-filled" : "star");
    }

    // ---- Look ------------------------------------------------------------------------------

    void applyLook()
    {
        // The toolkit's own views (the header, the fields) follow the theme Hi-Fi is set to.
        ui::Theme theme = m_settings.theme == "dark" ? ui::Theme::dark()
                        : m_settings.theme == "light" ? ui::Theme::light() : m_systemTheme;
        if (m_settings.theme != "auto") {
            theme.fontFamily = m_systemTheme.fontFamily;
        }
        if (theme.darkMode != ui::Theme::current().darkMode || m_settings.theme == "auto")
            ui::Theme::setCurrent(theme);
        m_palette = hifi::paletteFor(m_settings);
        m_metrics = hifi::metricsFor(m_settings);
        sidebar->setLook(m_palette, m_metrics, m_settings.sidebar == "compact", m_settings.grain);
        panel->setLook(m_palette, m_metrics, m_settings.grain);
        for (IconButton* button : {bar->back, bar->forward, bar->reload, bar->star, bar->agent, bar->history,
                                   bar->bookmarks, bar->settings})
            button->accent = m_palette.accent;
        // With AI off there is no agent switch at all; with the sidebar at icons only it is a
        // button in the row over the page.
        const bool agent = m_settings.ai && m_settings.aiPanel;
        const bool compact = m_settings.sidebar == "compact";
        bar->agent->setVisible(agent && compact);
        bar->field->setHorizontallyCentered(false);
        if (!agent && m_mode == PanelMode::Agent)
            togglePanel(PanelMode::Agent);
        sidebar->setAgent(agent, m_mode == PanelMode::Agent, !m_pending.empty());
        requestLayout();
        requestPaint();
    }

    void refreshSidebar()
    {
        std::vector<hifi::SidebarSpace> spaces;
        for (size_t i = 0; i < m_store.spaces().size(); ++i) {
            const hifi::Space& s = m_store.spaces()[i];
            hifi::SidebarSpace out {s.id, s.name, s.color, s.agent, false, false};
            if (const SpaceView* view = viewOf(s.id))
                out.busy = s.agent && monotonic() - view->lastAgentOp < 4;
            for (const Pending& p : m_pending)
                out.waiting = out.waiting || p.request.space == s.id;
            spaces.push_back(std::move(out));
        }
        sidebar->setSpaces(std::move(spaces), m_space);
        std::vector<hifi::SidebarTab> tabs;
        for (WebArea* web : currentSpace().pages) {
            const std::string url = web->url();
            std::string title = web->title();
            if (title.empty() && !url.empty() && url != "about:blank")
                title = url;
            tabs.push_back({title, hostOf(url), web->pinned, web->asleep(), web->loading()});
        }
        sidebar->setTabs(std::move(tabs), currentSpace().current);
        bar->agent->setBadge(!m_pending.empty());
        sidebar->setAgent(m_settings.ai && m_settings.aiPanel, m_mode == PanelMode::Agent, !m_pending.empty());
        if (current()->blank())
            requestPaint();
    }

    // ---- The panel -------------------------------------------------------------------------

    void togglePanel(PanelMode mode)
    {
        m_mode = m_mode == mode ? PanelMode::None : mode;
        panel->setVisible(m_mode != PanelMode::None);
        bar->agent->setChecked(m_mode == PanelMode::Agent);
        sidebar->setAgent(m_settings.ai && m_settings.aiPanel, m_mode == PanelMode::Agent, !m_pending.empty());
        bar->history->setChecked(m_mode == PanelMode::History);
        bar->bookmarks->setChecked(m_mode == PanelMode::Bookmarks);
        bar->settings->setChecked(m_mode == PanelMode::Settings);
        if (m_mode != PanelMode::None)
            refreshPanel(false);
        if (m_mode == PanelMode::Agent)
            panel->input()->setFocus();
        requestLayout();
    }

    void say(const std::string& who, const std::string& text, bool danger = false)
    {
        PanelRow row;
        row.kind = PanelRow::Kind::Text;
        row.title = who;
        row.body = text;
        row.danger = danger;
        m_conversation.push_back(std::move(row));
        if (m_conversation.size() > 200)
            m_conversation.erase(m_conversation.begin());
        if (m_mode == PanelMode::Agent && m_agentTab == 0) {
            refreshPanel();
            panel->scrollToEnd();
        }
    }

    static PanelRow heading(const std::string& title)
    {
        PanelRow row;
        row.kind = PanelRow::Kind::Heading;
        row.title = title;
        return row;
    }
    static PanelRow note(const std::string& text)
    {
        PanelRow row;
        row.kind = PanelRow::Kind::Text;
        row.body = text;
        row.dim = true;
        return row;
    }
    static PanelRow button(const std::string& id, const std::string& title, bool danger = false)
    {
        PanelRow row;
        row.kind = PanelRow::Kind::Button;
        row.id = id;
        row.title = title;
        row.danger = danger;
        return row;
    }
    static PanelRow toggle(const std::string& id, const std::string& title, const std::string& sub, bool on)
    {
        PanelRow row;
        row.kind = PanelRow::Kind::Toggle;
        row.id = id;
        row.title = title;
        row.sub = sub;
        row.on = on;
        return row;
    }
    static PanelRow choice(const std::string& id, const std::string& title, std::vector<std::string> options,
                           int selected)
    {
        PanelRow row;
        row.kind = PanelRow::Kind::Choice;
        row.id = id;
        row.title = title;
        row.options = std::move(options);
        row.selected = selected;
        return row;
    }
    static PanelRow item(const std::string& id, const std::string& title, const std::string& sub,
                         const std::string& value = {})
    {
        PanelRow row;
        row.kind = PanelRow::Kind::Item;
        row.id = id;
        row.title = title;
        row.sub = sub;
        row.value = value;
        return row;
    }

    static std::string describe(const ActionRequest& request, const hifi::Target& target)
    {
        const std::string label = !target.text.empty() ? target.text : target.name;
        if (request.action == "navigate")
            return "Open " + request.value;
        if (request.action == "type")
            return "Type into \xE2\x80\x9C" + label + "\xE2\x80\x9D";
        if (request.action == "submit")
            return "Submit \xE2\x80\x9C" + label + "\xE2\x80\x9D";
        return "Click \xE2\x80\x9C" + label + "\xE2\x80\x9D";
    }

    void refreshPanel(bool keepScroll = true)
    {
        std::vector<PanelRow> rows;
        std::string input;
        switch (m_mode) {
        case PanelMode::None:
            return;
        case PanelMode::Agent: {
            panel->setTitle("Agent");
            rows.push_back(choice("agent.tab", "", {"Chat", "Activity"}, m_agentTab));
            for (const Pending& p : m_pending) {
                PanelRow row;
                row.kind = PanelRow::Kind::Approval;
                row.id = "approval:" + std::to_string(p.id);
                row.title = describe(p.request, p.target);
                row.body = p.verdict.reason;
                const hifi::Space* space = m_store.find(p.request.space);
                row.sub = "Space: " + (space ? space->name : p.request.space) + "\nPage: " + p.request.web->url();
                if (p.request.action == "type")
                    row.sub += std::string("\nText: ") +
                               (p.verdict.category == "credentials" ? "(hidden)" : p.request.value);
                if (!p.target.context.empty())
                    row.sub += "\nAround it: " + p.target.context.substr(0, 180);
                rows.push_back(std::move(row));
            }
            const hifi::Space* space = m_store.find(currentSpace().id);
            if (space && space->agent) {
                rows.push_back(heading(space->owner.empty() ? "AGENT SPACE" : "AGENT SPACE \xC2\xB7 " + space->owner));
                rows.push_back(note((space->status.empty() ? std::string("Waiting for the agent.") : space->status) +
                                    (space->isolated ? "\nIts cookies and logins are its own, not yours."
                                                     : "\nIt shares your cookies and logins.")));
                rows.push_back(button("space.takeover", currentSpace().takenOver ? "Hand back to the agent"
                                                                                : "Take over"));
                rows.push_back(button("space.close", "Close this Space", true));
            }
            if (m_agentTab == 1) {
                rows.push_back(heading("WHAT AGENTS DID"));
                const auto records = m_log.recent(80);
                if (records.empty())
                    rows.push_back(note("Nothing yet. Every action an agent takes in a page is listed here."));
                for (const hifi::ActionRecord& r : records) {
                    std::string title = r.action + (r.target.empty() ? "" : " \xE2\x80\x9C" + r.target + "\xE2\x80\x9D");
                    if (r.action == "navigate")
                        title = "open " + r.value;
                    std::string sub = clock(r.time) + " \xC2\xB7 " + r.decision + (r.undone ? " \xC2\xB7 undone" : "") +
                                      " \xC2\xB7 " + hostOf(r.url);
                    const bool canUndo = !r.undone && !r.undo.empty() && r.decision != "denied";
                    PanelRow row = item("log:" + std::to_string(r.id), title, sub, canUndo ? "Undo" : "");
                    row.dim = r.decision == "denied" || r.undone;
                    rows.push_back(std::move(row));
                }
                if (!records.empty())
                    rows.push_back(button("log.clear", "Clear the activity log", true));
            } else {
                const hifi::AgentCommand agent = hifi::configuredAgent();
                if (agent.empty()) {
                    rows.push_back(note("No agent program is set up. Install an agent CLI (vouy, claude, codex, "
                                        "opencode or llm), or set \"agent = COMMAND\" in ~/.config/nexiloop/hifi.conf."));
                } else if (m_conversation.empty()) {
                    rows.push_back(note("Ask about this page, or give a task to do in it. Answers come from: " +
                                        agent.display() + ". Anything that pays, deletes, sends or signs in "
                                        "waits for your approval."));
                }
                if (m_settings.aiSummaries && !agent.empty() && !m_task.running)
                    rows.push_back(button("agent.summarise", "Summarise this page"));
                for (const PanelRow& row : m_conversation)
                    rows.push_back(row);
                if (m_task.running)
                    rows.push_back(button("agent.stop", "Stop", true));
                if (!agent.empty())
                    input = "Ask, or give a task\xE2\x80\xA6";
            }
            break;
        }
        case PanelMode::History: {
            panel->setTitle("History");
            const auto visits = m_history.recent();
            if (visits.empty())
                rows.push_back(note("Pages you visit are listed here."));
            for (const hifi::Visit& v : visits)
                rows.push_back(item("open:" + v.url, v.title.empty() ? v.url : v.title, clock(v.time) + " \xC2\xB7 " + v.url));
            if (!visits.empty())
                rows.push_back(button("history.clear", "Clear history", true));
            break;
        }
        case PanelMode::Bookmarks: {
            panel->setTitle("Bookmarks");
            if (m_bookmarks.all().empty())
                rows.push_back(note("The star in the top bar keeps a page here. Bookmarks from Firefox or a "
                                    "Chromium browser are brought over in Settings."));
            std::string folder = "\x01";
            for (const hifi::Bookmark& b : m_bookmarks.all()) {
                if (b.folder != folder) {
                    folder = b.folder;
                    if (!folder.empty())
                        rows.push_back(heading(folder));
                }
                rows.push_back(item("open:" + b.url, b.title.empty() ? b.url : b.title, b.url, "Remove"));
            }
            break;
        }
        case PanelMode::Settings: {
            panel->setTitle("Settings");
            const auto index = [](const std::vector<std::string>& values, const std::string& value) {
                const auto it = std::find(values.begin(), values.end(), value);
                return it == values.end() ? 0 : int(it - values.begin());
            };
            rows.push_back(heading("APPEARANCE"));
            rows.push_back(choice("set.theme", "Theme", {"Auto", "Light", "Dark"},
                                  index({"auto", "light", "dark"}, m_settings.theme)));
            rows.push_back(choice("set.accent", "Accent", {"Blue", "Purple", "Pink", "Orange", "Green", "Grey"},
                                  index({"blue", "purple", "pink", "orange", "green", "graphite"}, m_settings.accent)));
            rows.push_back(choice("set.density", "Density", {"Compact", "Regular", "Roomy"},
                                  index({"compact", "regular", "comfortable"}, m_settings.density)));
            rows.push_back(choice("set.sidebar", "Tabs", {"Titles", "Icons only"},
                                  index({"expanded", "compact"}, m_settings.sidebar)));
            rows.push_back(toggle("set.grain", "Grain", "A faint dither over the sidebar and panels.", m_settings.grain));
            rows.push_back(heading("AI"));
            rows.push_back(toggle("set.ai", "AI in Hi-Fi", "Off: no agent panel, no summaries, and agents cannot "
                                  "open Spaces. Nothing is sent to any model.", m_settings.ai));
            if (m_settings.ai) {
                rows.push_back(toggle("set.aiPanel", "Agent panel", "", m_settings.aiPanel));
                rows.push_back(toggle("set.aiSummaries", "Page summaries", "", m_settings.aiSummaries));
                rows.push_back(toggle("set.aiAgentTabs", "Agent Spaces", "Agents on this computer may open Spaces "
                                      "of their own with the hifi-browser command.", m_settings.aiAgentTabs));
                rows.push_back(toggle("set.agentIsolated", "Separate logins for agents", "A new agent Space gets "
                                      "its own cookies, so an agent is not signed in as you.", m_settings.agentIsolated));
            }
            rows.push_back(heading("MEMORY"));
            const std::vector<int> sleeps = {0, 15, 30, 120, 600};
            int selected = 2;
            for (size_t i = 0; i < sleeps.size(); ++i)
                if (sleeps[i] == m_settings.sleepAfter)
                    selected = int(i);
            rows.push_back(choice("set.sleep", "Sleep background tabs after", {"Never", "15 s", "30 s", "2 min", "10 min"},
                                  selected));
            rows.push_back(toggle("set.saver", "Memory Saver",
                                  "Open tabs share one web process: less memory while many tabs are awake, but a sleeping "
                                  "tab gives less back, and one crashed page reloads the rest. Applies to tabs opened "
                                  "or woken from now on.",
                                  m_settings.memorySaver));
            rows.push_back(note(m_memoryLine));
            rows.push_back(heading("IMPORT"));
            m_sources = hifi::findImportSources(getenv("HOME") ? getenv("HOME") : "");
            if (m_sources.empty())
                rows.push_back(note("No Firefox or Chromium-family profile was found in your home folder."));
            for (size_t i = 0; i < m_sources.size(); ++i) {
                const std::string& dir = m_sources[i].profile;
                rows.push_back(item("import:" + std::to_string(i), m_sources[i].browser,
                                    dir.substr(dir.find_last_of('/') + 1), "Import"));
            }
            rows.push_back(note(m_importLine.empty() ? "Bookmarks and history are brought over. Saved passwords "
                                                       "are not: those browsers keep them encrypted."
                                                     : m_importLine));
            break;
        }
        }
        panel->setRows(std::move(rows), keepScroll);
        panel->setInput(input);
    }

    void rowUsed(const std::string& id, const std::string& part)
    {
        const auto pick = [&part](std::initializer_list<const char*> values) {
            const size_t i = size_t(atoi(part.c_str()));
            return std::string(i < values.size() ? *(values.begin() + i) : *values.begin());
        };
        bool look = false;
        if (id.rfind("approval:", 0) == 0) {
            if (part == "approve" || part == "deny")
                decide(atoll(id.c_str() + 9), part == "approve");
            return;
        }
        if (id.rfind("open:", 0) == 0) {
            const std::string url = id.substr(5);
            if (part == "value") {
                m_bookmarks.remove(url);
                m_bookmarks.save();
                updateChrome();
            } else {
                open(url);
            }
        } else if (id.rfind("log:", 0) == 0) {
            if (part == "value")
                undo(atoll(id.c_str() + 4), [](Value) {});
        } else if (id.rfind("import:", 0) == 0) {
            const size_t i = size_t(atoi(id.c_str() + 7));
            if (part == "value" && i < m_sources.size()) {
                const hifi::ImportResult result = hifi::importFrom(m_sources[i], m_bookmarks, m_history);
                m_importLine = "From " + m_sources[i].browser + ": " + std::to_string(result.bookmarks) +
                               " new bookmarks and " + std::to_string(result.visits) + " history entries.";
            }
        } else if (id == "agent.tab") {
            m_agentTab = atoi(part.c_str());
        } else if (id == "agent.summarise") {
            runTask("Summarise this page in a few short bullet points.");
            return;
        } else if (id == "agent.stop") {
            stopTask("Stopped.");
            return;
        } else if (id == "space.takeover") {
            SpaceView& view = currentSpace();
            view.takenOver = !view.takenOver;
            setStatus(view.id, view.takenOver ? "You took over. The agent's actions are refused until you hand back."
                                              : "Handed back to the agent.");
            if (view.takenOver)
                current()->setFocus();
        } else if (id == "space.close") {
            closeSpace(currentSpace().id);
            return;
        } else if (id == "log.clear") {
            m_log.clear();
        } else if (id == "history.clear") {
            m_history.clear();
        } else if (id == "set.theme") {
            m_settings.theme = pick({"auto", "light", "dark"});
            look = true;
        } else if (id == "set.accent") {
            m_settings.accent = pick({"blue", "purple", "pink", "orange", "green", "graphite"});
            look = true;
        } else if (id == "set.density") {
            m_settings.density = pick({"compact", "regular", "comfortable"});
            look = true;
        } else if (id == "set.sidebar") {
            m_settings.sidebar = pick({"expanded", "compact"});
            look = true;
        } else if (id == "set.saver") {
            m_settings.memorySaver = !m_settings.memorySaver;
            WebArea::setSharedProcess(m_settings.memorySaver);
        } else if (id == "set.grain") {
            m_settings.grain = !m_settings.grain;
            look = true;
        } else if (id == "set.ai") {
            m_settings.ai = !m_settings.ai;
            if (!m_settings.ai) {
                stopTask("AI was turned off.");
                while (!m_pending.empty())
                    decide(m_pending.front().id, false);
            }
            look = true;
        } else if (id == "set.aiPanel") {
            m_settings.aiPanel = !m_settings.aiPanel;
            look = true;
        } else if (id == "set.aiSummaries") {
            m_settings.aiSummaries = !m_settings.aiSummaries;
            look = true;
        } else if (id == "set.aiAgentTabs") {
            m_settings.aiAgentTabs = !m_settings.aiAgentTabs;
            look = true;
        } else if (id == "set.agentIsolated") {
            m_settings.agentIsolated = !m_settings.agentIsolated;
            look = true;
        } else if (id == "set.sleep") {
            const int values[] = {0, 15, 30, 120, 600};
            m_settings.sleepAfter = values[std::clamp(atoi(part.c_str()), 0, 4)];
            look = true;
        } else {
            return;
        }
        if (look) {
            hifi::saveSettings(m_settings);
            applyLook();
            refreshSidebar();
        }
        refreshPanel();
    }

    void toggleBookmark()
    {
        const std::string url = current()->url();
        if (url.empty() || url == "about:blank")
            return;
        if (!m_bookmarks.remove(url))
            m_bookmarks.add({current()->title(), url, {}});
        m_bookmarks.save();
        updateChrome();
        if (m_mode == PanelMode::Bookmarks)
            refreshPanel();
    }

    // ---- What agents do --------------------------------------------------------------------

    void setStatus(const std::string& spaceId, const std::string& status)
    {
        if (hifi::Space* space = m_store.find(spaceId)) {
            space->status = status;
            space->used = epochNow();
        }
        if (SpaceView* view = viewOf(spaceId))
            view->lastAgentOp = monotonic();
        m_dirty = true;
        refreshSidebar();
        if (m_mode == PanelMode::Agent)
            refreshPanel();
        writeStatus();
    }

    // Replies once the page has stopped loading (or after `seconds`).
    void whenLoaded(WebArea* web, double seconds, std::function<void()> done)
    {
        const double deadline = monotonic() + seconds;
        const double started = monotonic();
        auto timer = std::make_shared<int>(-1);
        *timer = base::EventLoop::current()->startTimer(std::chrono::milliseconds(150), true,
                                                         [this, web, deadline, started, timer, done] {
            const bool gone = !alive(web);
            // A load takes a moment to begin: the first 400 ms do not count as "done".
            const bool settled = !gone && monotonic() - started > 0.4 && !web->loading();
            if (!gone && !settled && monotonic() < deadline)
                return;
            base::EventLoop::current()->stopTimer(*timer);
            done();
        });
    }

    Value pageInfo(WebArea* web)
    {
        return Value::object({{"ok", true}, {"url", web->url()}, {"title", web->title()}});
    }

    void record(const ActionRequest& request, const hifi::Target& target, const hifi::Verdict& verdict,
                const std::string& decision, const std::string& undoKind, const std::string& previous,
                const std::string& from = {})
    {
        hifi::ActionRecord r;
        r.time = epochNow();
        r.space = request.space;
        r.url = from.empty() ? request.web->url() : from;
        r.action = request.action;
        r.target = !target.text.empty() ? target.text : target.name;
        r.ref = request.ref;
        // What was typed into a password field is not written down.
        r.value = verdict.category == "credentials" ? "" : request.value;
        r.category = verdict.category;
        r.decision = decision;
        r.undo = undoKind;
        r.previous = previous;
        m_log.append(std::move(r));
        if (m_mode == PanelMode::Agent && m_agentTab == 1)
            refreshPanel();
    }

    void perform(ActionRequest request)
    {
        WebArea* web = request.web;
        if (request.action == "scroll") {
            web->evaluate(hifi::scrollScript(request.dy), [this, request](std::string result) {
                const auto v = Value::parse(result);
                request.done(v && v->isObject() ? *v : errorReply("the page did not answer"));
            });
            return;
        }
        if (request.action == "navigate") {
            const hifi::Verdict verdict = hifi::classify("navigate", {}, request.value, web->url());
            if (verdict.needsApproval)
                ask(std::move(request), {}, verdict);
            else
                execute(std::move(request), {}, verdict, "auto");
            return;
        }
        // The element is read from the page itself: the verdict rests on what is there, not on
        // what the agent says it is.
        web->evaluate(hifi::describeScript(request.ref), [this, request](std::string result) mutable {
            if (!alive(request.web)) {
                request.done(errorReply("the tab was closed"));
                return;
            }
            const auto v = Value::parse(result);
            if (!v || !v->isObject()) {
                request.done(errorReply("the page did not answer"));
                return;
            }
            if (v->contains("error")) {
                request.done(errorReply((*v)["error"].toString()));
                return;
            }
            hifi::Target target;
            target.role = (*v)["role"].toString();
            target.text = (*v)["text"].toString();
            target.name = (*v)["name"].toString();
            target.type = (*v)["type"].toString();
            target.href = (*v)["href"].toString();
            target.form = (*v)["form"].toString();
            target.context = (*v)["context"].toString();
            const auto& rect = (*v)["rect"];
            const ui::RectF where {rect[0].toDouble(), rect[1].toDouble(), rect[2].toDouble(), rect[3].toDouble()};
            const hifi::Verdict verdict = hifi::classify(request.action, target, request.value, request.web->url());
            // Where the agent is about to act is marked on the page.
            request.web->setHighlight(where, verdict.needsApproval ? "Waiting for approval" : "Agent: " + request.action);
            if (verdict.needsApproval) {
                ask(std::move(request), target, verdict);
            } else {
                WebArea* page = request.web;
                execute(std::move(request), target, verdict, "auto");
                base::EventLoop::current()->startTimer(std::chrono::milliseconds(900), false, [this, page] {
                    if (alive(page) && !pendingOn(page))
                        page->setHighlight(std::nullopt);
                });
            }
        });
    }

    bool pendingOn(const WebArea* web) const
    {
        for (const Pending& p : m_pending)
            if (p.request.web == web)
                return true;
        return false;
    }

    void ask(ActionRequest request, const hifi::Target& target, const hifi::Verdict& verdict)
    {
        Pending pending;
        pending.id = ++m_nextPending;
        pending.target = target;
        pending.verdict = verdict;
        const std::string space = request.space;
        const std::string what = describe(request, target);
        pending.request = std::move(request);
        m_pending.push_back(std::move(pending));
        setStatus(space, "Waiting for your approval: " + what);
    }

    void decide(int64_t id, bool approve)
    {
        const auto it = std::find_if(m_pending.begin(), m_pending.end(), [id](const Pending& p) { return p.id == id; });
        if (it == m_pending.end())
            return;
        Pending pending = std::move(*it);
        m_pending.erase(it);
        if (alive(pending.request.web) && !pendingOn(pending.request.web))
            pending.request.web->setHighlight(std::nullopt);
        if (!alive(pending.request.web)) {
            pending.request.done(errorReply("the tab was closed"));
        } else if (approve) {
            execute(std::move(pending.request), pending.target, pending.verdict, "approved");
        } else {
            record(pending.request, pending.target, pending.verdict, "denied", {}, {});
            setStatus(pending.request.space, "You denied: " + describe(pending.request, pending.target));
            Value reply = errorReply("denied by the user");
            reply.insert("denied", true);
            pending.request.done(reply);
        }
        refreshSidebar();
        if (m_mode == PanelMode::Agent)
            refreshPanel();
        writeStatus();
    }

    void dropPendingFor(const WebArea* web)
    {
        for (size_t i = 0; i < m_pending.size();) {
            if (m_pending[i].request.web == web) {
                Pending pending = std::move(m_pending[i]);
                m_pending.erase(m_pending.begin() + long(i));
                pending.request.done(errorReply("the tab was closed"));
            } else {
                ++i;
            }
        }
    }

    void execute(ActionRequest request, const hifi::Target& target, const hifi::Verdict& verdict,
                 const std::string& decision)
    {
        WebArea* web = request.web;
        setStatus(request.space, describe(request, target));
        if (request.action == "navigate") {
            record(request, target, verdict, decision, "back", {});
            web->opened = true;
            web->load(request.value);
            whenLoaded(web, 20, [this, request] {
                request.done(alive(request.web) ? pageInfo(request.web) : errorReply("the tab was closed"));
            });
            return;
        }
        const std::string script = request.action == "type" ? hifi::typeScript(request.ref, request.value)
                                 : request.action == "submit" ? hifi::submitScript(request.ref)
                                                              : hifi::clickScript(request.ref);
        const std::string from = web->url();
        web->evaluate(script, [this, request, target, verdict, decision, from](std::string result) {
            if (!alive(request.web)) {
                request.done(errorReply("the tab was closed"));
                return;
            }
            const auto v = Value::parse(result);
            if (!v || !v->isObject() || v->contains("error")) {
                request.done(errorReply(v && v->isObject() ? (*v)["error"].toString() : "the page did not answer"));
                return;
            }
            if (request.action == "type") {
                record(request, target, verdict, decision, verdict.category == "credentials" ? "" : "value",
                       (*v)["previous"].toString());
                request.done(Value::object({{"ok", true}}));
                return;
            }
            // A click may start a page load: the reply waits for it. Only a click that moved
            // the page can be taken back; what the site did with it on its side cannot.
            whenLoaded(request.web, 12, [this, request, target, verdict, decision, from] {
                if (!alive(request.web)) {
                    request.done(errorReply("the tab was closed"));
                    return;
                }
                record(request, target, verdict, decision, request.web->url() != from ? "back" : "", {}, from);
                request.done(alive(request.web) ? pageInfo(request.web) : errorReply("the tab was closed"));
            });
        });
    }

    // Takes an action back where that can be done from here: the text put in a field, or the
    // page moved to. What a site did on its side with a click cannot be recalled.
    void undo(int64_t id, std::function<void(Value)> done)
    {
        const hifi::ActionRecord* found = m_log.find(id);
        if (!found || found->undone || found->undo.empty() || found->decision == "denied") {
            done(errorReply("that action cannot be undone"));
            return;
        }
        const hifi::ActionRecord r = *found;
        SpaceView* view = viewOf(r.space);
        WebArea* web = view && !view->pages.empty() ? view->pages[size_t(view->current)] : nullptr;
        if (!web) {
            done(errorReply("its Space is closed"));
            return;
        }
        if (r.undo == "value") {
            web->evaluate(hifi::typeScript(r.ref, r.previous), [this, id, done](std::string result) {
                const auto v = Value::parse(result);
                if (!v || !v->isObject() || v->contains("error")) {
                    done(errorReply("the field is no longer on the page"));
                    return;
                }
                m_log.markUndone(id);
                if (m_mode == PanelMode::Agent)
                    refreshPanel();
                done(Value::object({{"ok", true}}));
            });
            return;
        }
        if (web->url() == r.url || !web->canGoBack()) {
            done(errorReply("the page did not move, so there is nothing to go back to"));
            return;
        }
        web->back();
        m_log.markUndone(id);
        if (m_mode == PanelMode::Agent)
            refreshPanel();
        done(Value::object({{"ok", true}}));
    }

    // ---- Hi-Fi's own agent: the panel ------------------------------------------------------

    void runTask(const std::string& text)
    {
        if (text.empty() || m_task.running || !m_settings.ai)
            return;
        say("You", text);
        const hifi::AgentCommand agent = hifi::configuredAgent();
        if (agent.empty()) {
            say("Hi-Fi", "No agent program is set up.", true);
            return;
        }
        m_task = {};
        m_task.running = true;
        m_task.text = text;
        m_task.web = current();
        m_task.space = currentSpace().id;
        refreshPanel();
        stepTask();
    }

    void stopTask(const std::string& why)
    {
        if (!m_task.running)
            return;
        m_task.running = false;
        ++m_task.generation;
        if (m_agentRun) {
            std::shared_ptr<base::Process> gone = std::move(m_agentRun);
            gone->onFinished = nullptr;
            gone->terminate();
            base::EventLoop::current()->post([gone] {});
        }
        for (size_t i = 0; i < m_pending.size();) {
            if (m_pending[i].request.client < 0 && m_pending[i].request.web == m_task.web)
                m_pending.erase(m_pending.begin() + long(i));
            else
                ++i;
        }
        if (alive(m_task.web))
            m_task.web->setHighlight(std::nullopt);
        m_task.web = nullptr;
        say("Hi-Fi", why);
        refreshSidebar();
        writeStatus();
    }

    void finishTask(const std::string& answer)
    {
        m_task.running = false;
        m_task.web = nullptr;
        say("Agent", answer.empty() ? "(no answer)" : answer);
    }

    void stepTask()
    {
        WebArea* web = m_task.web;
        const int generation = m_task.generation;
        web->evaluate(hifi::snapshotScript(), [this, generation](std::string snapshot) {
            if (!m_task.running || generation != m_task.generation)
                return;
            const hifi::AgentCommand agent = hifi::configuredAgent();
            m_agentRun = std::make_shared<base::Process>();
            m_agentRun->setStandardInput(hifi::agentTaskPrompt(m_task.text, snapshot, m_task.steps));
            m_agentRun->onFinished = [this, generation](int code, bool crashed) {
                std::shared_ptr<base::Process> run = std::move(m_agentRun);
                base::EventLoop::current()->post([run] {});
                if (!m_task.running || generation != m_task.generation)
                    return;
                if (code != 0 || crashed) {
                    m_task.running = false;
                    say("Hi-Fi", "The agent exited with " + std::to_string(code) + ". " + run->standardError(), true);
                    return;
                }
                taskStep(hifi::parseAgentStep(run->standardOutput()));
            };
            if (!m_agentRun->start(agent.program, agent.arguments)) {
                m_agentRun.reset();
                m_task.running = false;
                say("Hi-Fi", "Could not start " + agent.program + ".", true);
            }
        });
    }

    void taskStep(const hifi::AgentStep& step)
    {
        if (step.action.empty()) {
            finishTask(step.answer);
            return;
        }
        if (!alive(m_task.web)) {
            stopTask("The tab was closed.");
            return;
        }
        if (int(m_task.steps.size()) >= kMaxTaskSteps) {
            m_task.running = false;
            say("Hi-Fi", "Stopped after " + std::to_string(kMaxTaskSteps) + " steps. Ask again to carry on.");
            return;
        }
        ActionRequest request;
        request.space = m_task.space;
        request.web = m_task.web;
        request.action = step.action;
        request.ref = step.ref;
        request.value = step.action == "navigate" ? step.url : step.text;
        request.dy = step.dy;
        std::string label = step.action + (step.ref.empty() ? "" : " " + step.ref) +
                            (request.value.empty() ? "" : " \"" + request.value + "\"");
        const int generation = m_task.generation;
        request.done = [this, label, generation](Value reply) {
            if (!m_task.running || generation != m_task.generation)
                return;
            const bool ok = reply["ok"].toBool();
            m_task.steps.push_back(label + (ok ? " -> done" : " -> failed: " + reply["error"].toString()));
            say({}, "\xE2\x80\xA2 " + m_task.steps.back());
            if (reply["denied"].toBool()) {
                finishTask("Stopped: you denied that step.");
                return;
            }
            stepTask();
        };
        perform(std::move(request));
    }

    // ---- The control channel (hifi-browser) ------------------------------------------------

    struct Client
    {
        int watch = 0;
        std::string buffer;
        bool busy = false;
    };

    void acceptClients()
    {
        for (;;) {
            const int fd = hifi::acceptControl(m_controlFd);
            if (fd < 0)
                return;
            Client client;
            client.watch = base::EventLoop::current()->watch(fd, EPOLLIN | EPOLLHUP | EPOLLERR,
                                                              [this, fd](uint32_t) { clientReadable(fd); });
            m_clients[fd] = std::move(client);
        }
    }

    void closeClient(int fd)
    {
        const auto it = m_clients.find(fd);
        if (it == m_clients.end())
            return;
        base::EventLoop::current()->unwatch(it->second.watch);
        ::close(fd);
        m_clients.erase(it);
        // An agent that went away is not waited on: what it asked approval for is withdrawn.
        for (size_t i = 0; i < m_pending.size();) {
            if (m_pending[i].request.client == fd) {
                WebArea* web = m_pending[i].request.web;
                m_pending.erase(m_pending.begin() + long(i));
                if (alive(web) && !pendingOn(web))
                    web->setHighlight(std::nullopt);
            } else {
                ++i;
            }
        }
        refreshSidebar();
        if (m_mode == PanelMode::Agent)
            refreshPanel();
        writeStatus();
    }

    void clientReadable(int fd)
    {
        const auto it = m_clients.find(fd);
        if (it == m_clients.end())
            return;
        std::string line;
        bool closed = false;
        const bool got = hifi::readControlLine(fd, &it->second.buffer, &line, &closed);
        if (got && !it->second.busy) {
            it->second.busy = true;
            const auto request = Value::parse(line);
            const auto reply = [this, fd](Value value) {
                if (!m_clients.count(fd))
                    return;
                hifi::replyControl(fd, value.serialize());
                // After the callback that led here has returned.
                base::EventLoop::current()->post([this, fd] { closeClient(fd); });
            };
            if (!request || !request->isObject())
                reply(errorReply("not a JSON object"));
            else
                handle(*request, fd, reply);
            return;
        }
        if (closed)
            closeClient(fd);
    }

    Value spaceJson(const hifi::Space& s)
    {
        Value::Array tabs;
        bool waiting = false;
        if (SpaceView* view = viewOf(s.id)) {
            for (size_t i = 0; i < view->pages.size(); ++i) {
                WebArea* web = view->pages[i];
                tabs.push_back(Value::object({{"index", int(i)}, {"url", web->url()}, {"title", web->title()},
                                              {"current", int(i) == view->current}, {"sleeping", web->asleep()}}));
            }
        }
        for (const Pending& p : m_pending)
            waiting = waiting || p.request.space == s.id;
        return Value::object({{"id", s.id}, {"name", s.name}, {"agent", s.agent}, {"isolated", s.isolated},
                              {"owner", s.owner}, {"status", s.status}, {"waiting", waiting},
                              {"tabs", Value(std::move(tabs))}});
    }

    Value pendingJson() const
    {
        Value::Array out;
        for (const Pending& p : m_pending)
            out.push_back(Value::object({{"id", p.id}, {"space", p.request.space},
                                         {"action", describe(p.request, p.target)}, {"category", p.verdict.category},
                                         {"reason", p.verdict.reason}, {"url", p.request.web->url()}}));
        return Value(std::move(out));
    }

    void handle(const Value& request, int fd, std::function<void(Value)> reply)
    {
        const std::string op = request["op"].toString();
        // What the user does with the command themselves works whatever the AI switches say.
        if (op == "status") {
            Value::Array spaces;
            for (const hifi::Space& s : m_store.spaces())
                spaces.push_back(spaceJson(s));
            reply(Value::object({{"ok", true}, {"ai", m_settings.ai}, {"spaces", Value(std::move(spaces))},
                                 {"pending", pendingJson()}}));
            return;
        }
        if (op == "stats") {
            const auto processes = hifi::processTreeMemory(getpid());
            Value::Array list;
            for (const auto& p : processes)
                list.push_back(Value::object({{"pid", int64_t(p.pid)}, {"name", p.name}, {"pss_kb", int64_t(p.pssKb)},
                                              {"rss_kb", int64_t(p.rssKb)}}));
            int tabs = 0, asleep = 0;
            for (const SpaceView& view : m_views)
                for (const WebArea* web : view.pages) {
                    ++tabs;
                    asleep += web->asleep() ? 1 : 0;
                }
            reply(Value::object({{"ok", true}, {"tabs", tabs}, {"sleeping", asleep},
                                 {"pss_kb", int64_t(hifi::totalPssKb(processes))}, {"processes", Value(std::move(list))}}));
            return;
        }
        if (op == "approve" || op == "deny") {
            const int64_t id = request["id"].toInt();
            const bool known = std::any_of(m_pending.begin(), m_pending.end(), [id](const Pending& p) { return p.id == id; });
            if (known)
                decide(id, op == "approve");
            reply(known ? Value::object({{"ok", true}}) : errorReply("no such approval"));
            return;
        }
        if (op == "log") {
            Value::Array out;
            for (const hifi::ActionRecord& r : m_log.recent(size_t(request["limit"].toInt(50)), request["space"].toString()))
                out.push_back(Value::object({{"id", r.id}, {"time", r.time}, {"space", r.space}, {"url", r.url},
                                             {"action", r.action}, {"target", r.target}, {"value", r.value},
                                             {"category", r.category}, {"decision", r.decision},
                                             {"can_undo", !r.undo.empty() && !r.undone && r.decision != "denied"},
                                             {"undone", r.undone}}));
            reply(Value::object({{"ok", true}, {"actions", Value(std::move(out))}}));
            return;
        }
        if (op == "undo") {
            undo(request["id"].toInt(), reply);
            return;
        }
        if (op == "watch") {
            // The user asks to see a Space: the one thing here that brings the window up.
            for (size_t i = 0; i < m_views.size(); ++i) {
                if (m_views[i].id == request["space"].toString()) {
                    showSpace(int(i));
                    // What waits for the user in that Space is put in front of them.
                    for (const Pending& p : m_pending)
                        if (p.request.space == m_views[i].id) {
                            openPanel(PanelMode::Agent);
                            break;
                        }
                    if (onRaise)
                        onRaise();
                    reply(Value::object({{"ok", true}}));
                    return;
                }
            }
            reply(errorReply("no such Space"));
            return;
        }
        if (op == "sleep") {
            // Puts every background tab to sleep now (the timer does it after settings.sleepAfter).
            int count = 0;
            for (SpaceView& view : m_views)
                for (WebArea* web : view.pages)
                    if (web != current() && !web->sleeping() && !pendingOn(web) && web != m_task.web) {
                        web->sleep();
                        ++count;
                    }
            refreshSidebar();
            reply(Value::object({{"ok", true}, {"slept", count}}));
            return;
        }

        // From here on: an agent at work.
        if (!m_settings.ai || !m_settings.aiAgentTabs) {
            reply(errorReply(!m_settings.ai ? "AI is turned off in Hi-Fi" : "agent Spaces are turned off in Hi-Fi"));
            return;
        }
        if (op == "space.new") {
            const bool isolated = request.contains("isolated") ? request["isolated"].toBool() : m_settings.agentIsolated;
            const std::string id = newAgentSpace(request["name"].toString("Agent"), request["owner"].toString(), isolated);
            setStatus(id, "Space opened.");
            reply(Value::object({{"ok", true}, {"space", id}, {"isolated", isolated}}));
            return;
        }
        const std::string spaceId = request["space"].toString();
        const hifi::Space* space = m_store.find(spaceId);
        SpaceView* view = viewOf(spaceId);
        if (!space || !view) {
            reply(errorReply("no such Space; make one with space.new"));
            return;
        }
        // The user's own Spaces are not an agent's to drive.
        if (!space->agent) {
            reply(errorReply("that Space is the user's; agents work in Spaces of their own"));
            return;
        }
        if (op == "space.close") {
            reply(closeSpace(spaceId) ? Value::object({{"ok", true}}) : errorReply("could not close the Space"));
            return;
        }
        if (view->takenOver) {
            reply(errorReply("the user has taken over this Space; wait until it is handed back"));
            return;
        }
        view->lastAgentOp = monotonic();
        if (op == "tabs") {
            reply(Value::object({{"ok", true}, {"space", spaceJson(*space)}}));
            return;
        }
        if (op == "tab.new") {
            addTab(spaceId, true);
            reply(Value::object({{"ok", true}, {"tab", int(view->pages.size()) - 1}}));
            return;
        }
        if (op == "tab.select" || op == "tab.close") {
            const int index = int(request["tab"].toInt(-1));
            if (index < 0 || index >= int(view->pages.size())) {
                reply(errorReply("no such tab"));
                return;
            }
            if (op == "tab.close") {
                closeTab(spaceId, index);
            } else {
                view->current = index;
                if (view == &currentSpace())
                    select(index);
            }
            reply(Value::object({{"ok", true}}));
            return;
        }
        WebArea* web = view->pages[size_t(view->current)];
        if (op == "snapshot" || op == "read") {
            setStatus(spaceId, "Reading " + (hostOf(web->url()).empty() ? std::string("the page") : hostOf(web->url())));
            web->evaluate(hifi::snapshotScript(size_t(request["max_text"].toInt(6000))), [reply, op](std::string result) {
                const auto v = Value::parse(result);
                if (!v || !v->isObject()) {
                    reply(errorReply("the page did not answer (is anything loaded?)"));
                    return;
                }
                if (op == "read")
                    reply(Value::object({{"ok", true}, {"url", (*v)["url"]}, {"title", (*v)["title"]}, {"text", (*v)["text"]}}));
                else
                    reply(Value::object({{"ok", true}, {"snapshot", *v}}));
            });
            return;
        }
        if (op == "screenshot") {
            const std::string path = request["path"].toString();
            reply(!path.empty() && web->savePng(path) ? Value::object({{"ok", true}, {"path", path}})
                                                      : errorReply("no frame has been drawn yet, or the path cannot be written"));
            return;
        }
        if (op == "back") {
            if (!web->canGoBack()) {
                reply(errorReply("there is no page to go back to"));
                return;
            }
            web->back();
            whenLoaded(web, 12, [this, web, reply] { reply(alive(web) ? pageInfo(web) : errorReply("the tab was closed")); });
            return;
        }
        ActionRequest action;
        action.space = spaceId;
        action.web = web;
        action.client = fd;
        action.done = reply;
        if (op == "open") {
            action.action = "navigate";
            action.value = hifi::urlForInput(request["url"].toString(), searchUrl());
        } else if (op == "click" || op == "submit") {
            action.action = op;
            action.ref = request["ref"].toString();
        } else if (op == "type") {
            action.action = "type";
            action.ref = request["ref"].toString();
            action.value = request["text"].toString();
        } else if (op == "scroll") {
            action.action = "scroll";
            action.dy = request["dy"].toDouble(600);
        } else {
            reply(errorReply("unknown op: " + op));
            return;
        }
        if (action.action != "navigate" && action.action != "scroll" && action.ref.empty()) {
            reply(errorReply("which element? give the ref from a snapshot"));
            return;
        }
        perform(std::move(action));
    }

    // ---- Housekeeping ----------------------------------------------------------------------

    void persist()
    {
        for (const SpaceView& view : m_views) {
            hifi::Space* space = m_store.find(view.id);
            if (!space)
                continue;
            space->tabs.clear();
            for (const WebArea* web : view.pages) {
                const std::string url = web->url();
                if (!url.empty() && url != "about:blank")
                    space->tabs.push_back({url, web->title(), web->pinned});
            }
            space->current = view.current;
        }
        m_store.save();
        m_dirty = false;
    }

    static std::string statusPath() { return hifi::runtimeDir() + "/hifi-status.json"; }

    // What the notch's Hi-Fi widget shows.
    void writeStatus()
    {
        Value::Array spaces;
        int tabs = 0, asleep = 0, agents = 0;
        for (const hifi::Space& s : m_store.spaces()) {
            const SpaceView* view = viewOf(s.id);
            const int count = view ? int(view->pages.size()) : 0;
            tabs += count;
            agents += s.agent ? 1 : 0;
            if (view)
                for (const WebArea* web : view->pages)
                    asleep += web->asleep() ? 1 : 0;
            spaces.push_back(Value::object({{"id", s.id}, {"name", s.name}, {"agent", s.agent}, {"status", s.status},
                                            {"tabs", count}, {"busy", view && s.agent && monotonic() - view->lastAgentOp < 4}}));
        }
        const Value status = Value::object({{"pid", int64_t(getpid())}, {"tabs", tabs}, {"sleeping", asleep},
                                            {"agents", agents}, {"memory_mb", int64_t(m_memoryKb / 1024)},
                                            {"title", current()->title()}, {"spaces", Value(std::move(spaces))},
                                            {"pending", pendingJson()}});
        const std::string path = statusPath(), tmp = path + ".tmp";
        const std::string json = status.serialize();
        if (json == m_lastStatus && access(path.c_str(), F_OK) == 0)
            return;
        {
            std::ofstream out(tmp, std::ios::trunc);
            out << json;
            out.close();
            if (!out)
                return;
        }
        if (rename(tmp.c_str(), path.c_str()) == 0)
            m_lastStatus = json;
    }

    void tick()
    {
        ++m_ticks;
        if (m_ticks % 30 == 3)
            malloc_trim(0);  // memory freed by closed and sleeping pages goes back to the system
        // Tabs in the background draw no frames, so their titles are read here.
        for (SpaceView& view : m_views)
            for (WebArea* web : view.pages)
                if (web != current() && !web->sleeping())
                    pageChanged(web);
        current()->lastShown = monotonic();

        // Background tabs go to sleep: their page is given up and comes back when they are
        // chosen. An agent's page stays live while the agent is at work in it.
        if (m_settings.sleepAfter > 0) {
            std::vector<WebArea*> live;
            for (SpaceView& view : m_views) {
                const hifi::Space* space = m_store.find(view.id);
                const bool working = space && space->agent && monotonic() - view.lastAgentOp < 300;
                for (size_t i = 0; i < view.pages.size(); ++i) {
                    WebArea* web = view.pages[i];
                    if (web == current() || web->sleeping() || pendingOn(web) || web == m_task.web)
                        continue;
                    if (working && int(i) == view.current)
                        continue;
                    live.push_back(web);
                }
            }
            std::sort(live.begin(), live.end(), [](WebArea* a, WebArea* b) { return a->lastShown > b->lastShown; });
            bool slept = false;
            for (size_t i = 0; i < live.size(); ++i) {
                const bool over = int(i) + 1 >= m_settings.liveTabs;
                if (over && monotonic() - live[i]->lastShown > m_settings.sleepAfter && !live[i]->loading()) {
                    live[i]->sleep();
                    slept = true;
                }
            }
            if (slept)
                refreshSidebar();
        }
        if (m_ticks % 3 == 0) {
            const auto processes = hifi::processTreeMemory(getpid());
            m_memoryKb = hifi::totalPssKb(processes);
            int tabs = 0, asleep = 0;
            for (const SpaceView& view : m_views)
                for (const WebArea* web : view.pages) {
                    ++tabs;
                    asleep += web->asleep() ? 1 : 0;
                }
            m_memoryLine = std::to_string(tabs) + (tabs == 1 ? " tab" : " tabs") +
                           (asleep ? " \xC2\xB7 " + std::to_string(asleep) + " asleep" : "") + " \xC2\xB7 " +
                           std::to_string(m_memoryKb / 1024) + " MB in use";
            sidebar->setFooter(m_memoryLine);
            refreshSidebar();
            writeStatus();
        }
        if (m_dirty && m_ticks % 3 == 1)
            persist();
        updateChrome();
    }

    void layout() override
    {
        const ui::RectF r = localRect();
        const bool compact = m_settings.sidebar == "compact";
        const double side = std::min(m_metrics.sidebar, r.width / 3);
        const double panelWidth = m_mode != PanelMode::None ? std::min(kPanel, r.width / 2) : 0;
        const double b = 28, by = (kHeader - b) / 2;
        sidebar->setGeometry({0, kHeader, side, std::max(0.0, r.height - kHeader)});
        if (compact) {
            header->setGeometry({0, 0, r.width, kHeader});
            double x = std::max(side, header->leadingInset()) + 2;
            for (IconButton* button : {bar->back, bar->forward, bar->reload}) {
                button->setGeometry({x, by, b, b});
                x += b + 2;
            }
            double right = r.width - kGap + 2;
            for (IconButton* button : {bar->settings, bar->bookmarks, bar->history, bar->agent}) {
                if (!button->isVisible())
                    continue;
                right -= b + 2;
                button->setGeometry({right, by, b, b});
            }
            m_fieldWell = {x + 4, by - 1, std::max(0.0, right - 6 - x - 4), 30};
            m_page = {side, kHeader, std::max(0.0, r.width - side - panelWidth - kGap),
                      std::max(0.0, r.height - kHeader - kGap)};
            panel->setGeometry({r.width - panelWidth, kHeader, panelWidth, std::max(0.0, r.height - kHeader)});
        } else {
            header->setGeometry({0, 0, side, kHeader});
            double x = side - 6 - 3 * (b + 2);
            for (IconButton* button : {bar->back, bar->forward, bar->reload}) {
                button->setGeometry({x, by, b, b});
                x += b + 2;
            }
            const ui::RectF f = sidebar->fieldRect();
            m_fieldWell = {f.x, kHeader + f.y, f.width, f.height};
            double right = side - 8;
            for (IconButton* button : {bar->settings, bar->bookmarks, bar->history}) {
                right -= b + 2;
                button->setGeometry({right, r.height - 8 - b, b, b});
            }
            m_page = {side, kGap, std::max(0.0, r.width - side - panelWidth - kGap), std::max(0.0, r.height - 2 * kGap)};
            panel->setGeometry({r.width - panelWidth, 0, panelWidth, r.height});
        }
        bar->field->setGeometry({m_fieldWell.x + 10, m_fieldWell.y + 1, std::max(0.0, m_fieldWell.width - 40), 30});
        bar->star->setGeometry({m_fieldWell.x + m_fieldWell.width - 30, m_fieldWell.y + 2, b, b});
        // Pages not on screen keep the size of the one that is: a page an agent drives in the
        // background is laid out as it would be shown.
        for (SpaceView& view : m_views)
            for (WebArea* web : view.pages)
                web->setGeometry(m_page);
    }

    void paint(ui::Painter& painter) override
    {
        const hifi::Palette& c = m_palette;
        painter.fillRect(localRect(), c.window);
        if (m_settings.sidebar == "compact")
            painter.fillRoundedRect(m_fieldWell, 9, c.text.withAlpha(c.dark ? 0.07 : 0.045));
        painter.drawShadow(m_page, kRadius, 5, ui::Color {0, 0, 0, uint8_t(c.dark ? 90 : 30)}, {0, 1});
        if (!current()->blank()) {
            painter.fillRoundedRect(m_page, kRadius, ui::Color::rgb(0xFFFFFF));
            return;
        }
        // The new tab page: drawn here, so a tab nothing was opened in costs no web process.
        const ui::RectF r = m_page;
        painter.save();
        painter.clipRoundedRect(r, kRadius);
        ui::LinearGradient sky = ui::LinearGradient::vertical(
            r, ui::Color::rgb(c.dark ? 0x0B1220 : 0x4F86D6), ui::Color::rgb(c.dark ? 0x2B3558 : 0xE3EEFA));
        sky.stops.insert(sky.stops.begin() + 1, {0.55, ui::Color::rgb(c.dark ? 0x1A2440 : 0x9CC1EE)});
        painter.fillRoundedRect(r, kRadius, sky);
        if (m_settings.grain)
            hifi::drawGrain(painter, r, c.dark);
        const ui::Color ink = ui::Color::rgb(0xFFFFFF);
        const double mid = r.y + r.height * 0.42;
        hifi::drawText(painter, "H I \xE2\x80\x93 F I", {r.x, mid - 34, r.width, 56}, std::clamp(r.width / 22, 20.0, 38.0), ink,
                       true, hifi::Align::Center);
        hifi::drawText(painter, clockLine(), {r.x, mid + 26, r.width, 22}, 10.5, ink.withAlpha(0.86), false,
                       hifi::Align::Center);
        // What Hi-Fi is doing for memory, as chips along the bottom.
        int tabs = 0, asleep = 0, agents = 0;
        for (const SpaceView& view : m_views)
            for (const WebArea* web : view.pages) {
                ++tabs;
                asleep += web->asleep() ? 1 : 0;
            }
        for (const hifi::Space& s : m_store.spaces())
            agents += s.agent ? 1 : 0;
        std::vector<std::pair<std::string, std::string>> chips = {
            {"clock", std::to_string(asleep) + " of " + std::to_string(tabs) + (tabs == 1 ? " tab asleep" : " tabs asleep")},
            {"shield", std::to_string(m_memoryKb / 1024) + " MB in use"},
        };
        if (m_settings.ai)
            chips.push_back({"sparkle", std::to_string(agents) + (agents == 1 ? " agent Space" : " agent Spaces")});
        double total = -8;
        for (const auto& chip : chips)
            total += hifi::textWidth(chip.second, 9) + 40 + 8;
        double x = r.x + (r.width - total) / 2;
        const double y = r.y + r.height - 46;
        if (total < r.width - 16)
            for (const auto& chip : chips) {
                const double w = hifi::textWidth(chip.second, 9) + 40;
                painter.fillRoundedRect({x, y, w, 26}, 13, ui::Color {255, 255, 255, uint8_t(c.dark ? 28 : 120)});
                const ui::Color on = c.dark ? ink.withAlpha(0.85) : ui::Color::rgb(0x33414F);
                hifi::drawIcon(painter, chip.first, {x + 10, y + 7, 12, 12}, on);
                hifi::drawText(painter, chip.second, {x + 28, y, w - 34, 26}, 9, on);
                x += w + 8;
            }
        painter.restore();
    }

    static std::string clockLine()
    {
        const time_t t = time(nullptr);
        char buf[64];
        std::strftime(buf, sizeof buf, "%-I:%M %p \xC2\xB7 %A, %B %-d", std::localtime(&t));
        return buf;
    }

    ui::RectF m_fieldWell, m_page;
    TopBar m_bar;
    ui::Window& m_window;
    ui::Theme m_systemTheme;
    hifi::Settings m_settings;
    hifi::Palette m_palette;
    hifi::Metrics m_metrics;
    ui::WindowHeader* header;
    TopBar* bar = nullptr;
    hifi::Sidebar* sidebar;
    hifi::Panel* panel;

    hifi::SpaceStore m_store;
    std::vector<SpaceView> m_views;
    int m_space = 0;
    hifi::History m_history;
    hifi::BookmarkStore m_bookmarks;
    hifi::ActionLog m_log;

    PanelMode m_mode = PanelMode::None;
    int m_agentTab = 0;  // 0 the chat, 1 the activity log
    std::vector<PanelRow> m_conversation;
    std::vector<hifi::ImportSource> m_sources;
    std::string m_importLine, m_memoryLine = "Measuring\xE2\x80\xA6";
    long m_memoryKb = 0;
    std::string m_caption, m_lastStatus;

    std::vector<Pending> m_pending;
    int64_t m_nextPending = 0;
    struct Task
    {
        bool running = false;
        int generation = 0;
        std::string text, space;
        WebArea* web = nullptr;
        std::vector<std::string> steps;
    } m_task;
    std::shared_ptr<base::Process> m_agentRun;

    int m_controlFd = -1, m_controlWatch = 0;
    std::map<int, Client> m_clients;
    int m_tick = -1;
    uint64_t m_ticks = 0;
    bool m_dirty = false;

public:
    std::string pendingQuestion;     // --ask: put to the agent once the page has loaded
    std::function<void()> onRaise;   // the user asked to see the window
    void openPanel(PanelMode mode)
    {
        if (m_mode != mode)
            togglePanel(mode);
    }
    void focusField() { bar->field->setFocus(); }
};

// WebKit's main run loop, driven from the toolkit's: its descriptor wakes us, and each
// iteration says when it next wants to run.
void driveWebKit(base::EventLoop& loop)
{
    static int timer = -1;
    static std::function<void()> iterate;
    iterate = [&loop] {
        const double next = WKMainRunLoopIterate();
        if (timer >= 0)
            loop.stopTimer(timer);
        timer = -1;
        if (next >= 0 && std::isfinite(next))
            timer = loop.startTimer(std::chrono::nanoseconds(int64_t(std::max(next, 0.001) * 1e9)), false,
                                    [] { iterate(); });
    };
    loop.watch(WKMainRunLoopGetDescriptor(), EPOLLIN, [](uint32_t) { iterate(); });
    loop.post([] { iterate(); });
}
} // namespace

// WebKit allocates its page buffers with GBM; virtual and display-only DRM drivers cannot,
// so there the web process draws into shared memory instead.
// No DRM render node, or CUTEFISH_SOFTWARE_RENDERING set (not "0"): the CPU draws.
static bool softwareRendering()
{
    if (const char *forced = getenv("CUTEFISH_SOFTWARE_RENDERING"); forced && *forced)
        return std::string(forced) != "0";
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator("/dev/dri", ec))
        if (entry.path().filename().string().rfind("renderD", 0) == 0)
            return false;
    return true;
}

static void chooseRenderer()
{
    if (getenv("WEBKIT_WEB_RENDER_DEVICE_FILE"))
        return;
    if (softwareRendering()) {
        setenv("WEBKIT_WEB_RENDER_DEVICE_FILE", "/dev/null", 1);
        setenv("HIFI_SOFTWARE", "1", 0);
    }
}

static bool envSet(const char* name, const char* old)
{
    return getenv(name) || getenv(old);
}

int main(int argc, char** argv)
{
    // Page pictures are megabytes each: keep them out of the heap so freeing one returns it.
    mallopt(M_MMAP_THRESHOLD, 256 * 1024);
    chooseRenderer();
    std::vector<std::string> start;
    std::string question;
    bool newInstance = false, background = false;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--") {
            while (++i < argc)
                start.emplace_back(argv[i]);
            break;
        }
        if (arg == "--ask" && i + 1 < argc)
            question = argv[++i];
        else if (arg == "--help") {
            std::printf("usage: hifi [--ask QUESTION] [ADDRESS-OR-SEARCH...]\n"
                        "  --ask QUESTION  ask the agent about the first page once it has loaded\n"
                        "  --new-instance  open a window of its own instead of a tab in the running Hi-Fi\n"
                        "  --background    start without a window (agents' Spaces run; `hifi` shows it)\n"
                        "Agents drive Spaces of their own with the hifi-browser command.\n");
            return 0;
        } else if (arg == "--new-instance")
            newInstance = true;
        else if (arg == "--background")
            background = true;
        else
            start.push_back(arg);
    }
    const hifi::Settings settings = hifi::loadSettings();
    const std::string search = settings.search.empty() ? hifi::kDefaultSearch : settings.search;
    const bool single = !newInstance && !envSet("HIFI_NEW_INSTANCE", "ASK_NEW_INSTANCE");
    // One Hi-Fi per session: a link opened elsewhere goes to the running Hi-Fi as a new tab.
    if (single && !background) {
        hifi::Handoff handoff;
        if (const char* token = getenv("XDG_ACTIVATION_TOKEN"))
            handoff.token = token;
        for (const std::string& s : start)
            handoff.addresses.push_back(hifi::urlForInput(s, search));
        handoff.question = question;
        handoff.newWindowOnly = start.empty();
        if (hifi::sendToRunning(handoff))
            return 0;
    }
    ui::Application app(argc, argv);
    app.setApplicationId("hifi");
    WebArea::setSharedProcess(hifi::loadSettings().memorySaver);
    WKRunLoopInitializeMain();
    driveWebKit(*base::EventLoop::current());

    ui::Window window;
    window.setTitle("Hi-Fi");
    window.resize({1240, 780});
    window.setMinimumSize({640, 400});
    auto root = std::make_unique<Root>(window, ui::Theme::current());
    Root* view = root.get();
    window.setContentView(std::move(root));
    bool shown = !background;
    if (shown)
        window.show();
    view->onRaise = [&window, &shown] {
        if (!shown)
            window.show();
        shown = true;
        window.activate({});
    };
    // Each argument opens in a tab of its own.
    for (size_t i = 0; i < start.size(); ++i) {
        if (i > 0 || view->current()->opened)
            view->addTab(view->currentSpace().id, true);
        view->open(hifi::urlForInput(start[i], search));
    }
    if (start.empty())
        view->focusField();
    if (!question.empty())
        view->pendingQuestion = question;
    const char* panel = getenv("HIFI_PANEL") ? getenv("HIFI_PANEL") : getenv("ASK_PANEL");
    if (panel) {
        const std::string name = panel;
        if (name == "history")
            view->openPanel(PanelMode::History);
        else if (name == "agent")
            view->openPanel(PanelMode::Agent);
        else if (name == "bookmarks")
            view->openPanel(PanelMode::Bookmarks);
        else if (name == "settings")
            view->openPanel(PanelMode::Settings);
    }
    int handoffFd = -1;
    if (single)
        handoffFd = hifi::listenForHandoffs();
    if (handoffFd >= 0) {
        base::EventLoop::current()->watch(handoffFd, EPOLLIN, [&window, &shown, view, handoffFd](uint32_t) {
            hifi::Handoff handoff;
            while (hifi::acceptHandoff(handoffFd, &handoff)) {
                view->takeHandoff(handoff);
                if (!shown)
                    window.show();
                shown = true;
                window.activate(handoff.token);
                handoff = {};
            }
        });
    }
    const int status = app.run();
    if (handoffFd >= 0) {
        ::close(handoffFd);
        ::unlink(hifi::socketPath().c_str());
    }
    return status;
}
