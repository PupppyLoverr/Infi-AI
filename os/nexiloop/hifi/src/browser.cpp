#include "browser.h"

#include <algorithm>
#include <chrono>
#include <cmath>

#include "ai_runner.h"
#include "ask_query.h"
#include "base/event_loop.h"
#include "boosts.h"
#include "overlays.h"
#include "pages.h"
#include "settings.h"
#include "shortcuts.h"
#include "sidebar.h"
#include "ui/event.h"
#include "ui/keys.h"
#include "ui/painter.h"
#include "ui_draw.h"

namespace hifi {

namespace ui = cutefish::ui;
namespace base = cutefish::base;

namespace {
constexpr double kGap = 8;         // around the page card
constexpr double kAskWidth = 400;  // the AI panel

// Letters on every link and control; typing them clicks it (Vimium-style, all in the page).
const char* kHintsScript = R"JS((()=>{
if(window.__hifiHints){window.__hifiHints.remove();return 0;}
const els=[...document.querySelectorAll('a[href],button,input,select,textarea,summary,[role=button],[role=link],[onclick],[tabindex]')].filter(e=>{const r=e.getBoundingClientRect();const s=getComputedStyle(e);return r.width>0&&r.height>0&&r.bottom>0&&r.right>0&&r.top<innerHeight&&r.left<innerWidth&&s.visibility!=='hidden'});
const abc='asdfghjklqwertyuiopzxcvbnm';let len=1;while(Math.pow(26,len)<els.length)len++;
const code=i=>{let s='';for(let k=0;k<len;k++){s=abc[i%26]+s;i=Math.floor(i/26)}return s};
const box=document.createElement('div');box.style.cssText='position:fixed;inset:0;z-index:2147483647;pointer-events:none';
const map={};els.forEach((e,i)=>{const c=code(i);map[c]=e;const r=e.getBoundingClientRect();const t=document.createElement('span');t.textContent=c.toUpperCase();t.dataset.c=c;t.style.cssText='position:fixed;left:'+Math.max(0,r.left)+'px;top:'+Math.max(0,r.top)+'px;background:#ffd84d;color:#111;font:700 11px/1.35 ui-monospace,monospace;padding:0 3px;border-radius:3px;box-shadow:0 1px 3px rgba(0,0,0,.4)';box.appendChild(t)});
document.documentElement.appendChild(box);let typed='';
const done=()=>{box.remove();removeEventListener('keydown',key,true);window.__hifiHints=null};
const key=ev=>{ev.preventDefault();ev.stopPropagation();if(ev.key==='Escape')return done();if(ev.key.length!==1)return;typed+=ev.key.toLowerCase();
for(const t of box.children)t.style.display=t.dataset.c.startsWith(typed)?'':'none';
const e=map[typed];if(e){done();e.focus();if(e.tagName!=='INPUT'&&e.tagName!=='TEXTAREA'&&e.tagName!=='SELECT')e.click()}
else if(!Object.keys(map).some(k=>k.startsWith(typed)))done()};
addEventListener('keydown',key,true);window.__hifiHints={remove:done};return els.length})())JS";

} // namespace

Browser::Browser(ui::Window& window, bool isPrivate)
    : m_window(window)
    , m_private(isPrivate)
{
    setMovesWindow(true);
    setTracksHover(true);
    if (m_private) {
        m_ownSession = std::make_unique<Session>();
        Space* s = m_ownSession->space(m_ownSession->currentSpace());
        s->name = "Private";
        s->icon = "P";
        s->tint = "graphite";
        s->profile = "private";
        s->locked = true;
    }
    m_space = session().currentSpace();

    m_shelf = addChild<ui::View>();
    m_shelf->setVisible(false);
    for (size_t i = 0; i < kMaxSplit; ++i) {
        ui::View* pane = addChild<ui::View>();
        pane->setClipsChildren(true);
        pane->setChildClipRadius(10);
        pane->setVisible(false);
        m_panes.push_back(pane);
    }
    m_askPanel = addChild<ui::View>();
    m_askPanel->setClipsChildren(true);
    m_askPanel->setChildClipRadius(10);
    m_askPanel->setVisible(false);
    m_takeover = addChild<TakeoverBar>(this);
    m_find = addChild<FindBar>(this);
    m_sidebar = addChild<Sidebar>(this);
    m_peek = addChild<ui::View>();
    m_peek->setClipsChildren(true);
    m_peek->setChildClipRadius(14);
    m_peek->setVisible(false);
    m_cards = addChild<CardStack>(this);
    m_overlay = addChild<Overlay>(this);
    m_command = addChild<CommandBar>(this);
    m_switcher = addChild<Switcher>(this);

    applySettings();
    // The tab the space was on.
    if (!m_private) {
        const int64_t active = session().active();
        const Tab* t = session().tab(active);
        if (t && t->space == m_space && !t->archived)
            m_current = active;
        else if (const auto mru = session().recentlyUsed(m_space); !mru.empty())
            m_current = mru.front();
    }
    m_pollTimer = base::EventLoop::current()->startTimer(std::chrono::milliseconds(400), true, [this] { pollPages(); });
    showPanes();
    updateTitle();
}

Browser::~Browser()
{
    base::EventLoop* loop = base::EventLoop::current();
    for (int t : {m_pollTimer, m_revealTimer, m_titleTimer})
        if (t >= 0)
            loop->stopTimer(t);
    // A private window's pages go with it; shared pages move to another window or close.
    if (m_private) {
        m_ownPages.clear();
        return;
    }
}

Session& Browser::session() { return m_private ? *m_ownSession : App::get().session; }
const Session& Browser::session() const { return m_private ? *m_ownSession : App::get().session; }

// ---- pages ----------------------------------------------------------------------------------------

WebArea* Browser::pageFor(int64_t tab) const
{
    if (m_private) {
        const auto it = m_ownPages.find(tab);
        return it == m_ownPages.end() ? nullptr : it->second;
    }
    return App::get().page(tab);
}

WebArea* Browser::currentPage() const { return m_current ? pageFor(m_current) : nullptr; }

WebArea* Browser::ensurePage(int64_t tab, bool load)
{
    const Tab* t = session().tab(tab);
    if (!t)
        return nullptr;
    WebArea* web = pageFor(tab);
    if (!web) {
        if (m_private) {
            WebArea::Options o;
            o.profile = "private";
            web = new WebArea(o);
            web->tabId = tab;
            web->lastUrl = t->url;
            web->lastTitle = t->title;
            App::get().wire(web, this, tab, true);
            m_ownPages[tab] = web;
            m_shelf->addChild(std::unique_ptr<ui::View>(web));
        } else {
            web = App::get().ensurePage(tab, this, false);
        }
    }
    if (web && load && !web->isAwake() && !t->url.empty()) {
        web->load(t->url);
        if (Tab* x = session().tab(tab))
            x->sleeping = false;
    }
    return web;
}

void Browser::adopt(WebArea* web)
{
    if (!web)
        return;
    ui::View* parent = web->parent();
    if (parent == m_shelf || std::find(m_panes.begin(), m_panes.end(), parent) != m_panes.end())
        return;
    std::unique_ptr<ui::View> owned;
    if (parent)
        owned = parent->takeChild(web);
    else
        owned.reset(web);
    m_shelf->addChild(std::move(owned));
}

void Browser::removePage(WebArea* web)
{
    if (!web)
        return;
    m_cards->dropPage(web);
    if (ui::View* parent = web->parent())
        parent->takeChild(web);  // the page is destroyed here
    else
        delete web;
}

std::vector<int64_t> Browser::shownTabs() const
{
    if (!m_current)
        return {};
    if (const Split* s = session().splitOf(m_current))
        return s->tabs;
    return {m_current};
}

bool Browser::shows(int64_t tab) const
{
    const auto t = shownTabs();
    return std::find(t.begin(), t.end(), tab) != t.end();
}

void Browser::showPanes()
{
    const std::vector<int64_t> shown = shownTabs();
    // Pages no longer shown go back to the shelf.
    for (ui::View* pane : m_panes) {
        std::vector<WebArea*> leaving;
        for (const auto& child : pane->children())
            if (auto* web = dynamic_cast<WebArea*>(child.get()))
                if (std::find(shown.begin(), shown.end(), web->tabId) == shown.end() || web->tabId == 0)
                    leaving.push_back(web);
        for (WebArea* web : leaving) {
            m_shelf->addChild(pane->takeChild(web));
            // Agents keep working in pages nobody looks at; others stop drawing.
            web->setShown(!m_private && App::get().isAgentTab(web->tabId));
        }
    }
    for (size_t i = 0; i < m_panes.size(); ++i) {
        ui::View* pane = m_panes[i];
        if (i >= shown.size()) {
            pane->setVisible(false);
            continue;
        }
        WebArea* web = ensurePage(shown[i], true);
        if (!web)
            continue;
        if (web->parent() != pane) {
            // Another pane may hold a page that belongs here; one page per pane.
            for (const auto& child : pane->children())
                if (auto* other = dynamic_cast<WebArea*>(child.get()); other && other != web) {
                    m_shelf->addChild(pane->takeChild(other));
                    break;
                }
            if (ui::View* parent = web->parent())
                pane->addChild(parent->takeChild(web));
            else
                pane->addChild(std::unique_ptr<ui::View>(web));
        }
        web->setShown(true);
        web->setVisible(true);
        pane->setVisible(true);
    }
    m_takeover->setSpace(!m_private && spaceIsAgents(m_space) ? m_space : std::string());
    if (m_find->isOpen())
        m_find->close();
    requestLayout();
    requestPaint();
    if (WebArea* web = currentPage(); web && !m_command->isOpen() && !m_switcher->isOpen())
        web->setFocus();
}

void Browser::pollPages()
{
    // Titles and addresses, from every page this window holds, into the session and history.
    std::vector<WebArea*> pages;
    for (const auto& child : m_shelf->children())
        if (auto* web = dynamic_cast<WebArea*>(child.get()))
            pages.push_back(web);
    for (ui::View* pane : m_panes)
        for (const auto& child : pane->children())
            if (auto* web = dynamic_cast<WebArea*>(child.get()))
                pages.push_back(web);
    bool changed = false;
    for (WebArea* web : pages) {
        if (!web->isAwake() || !web->tabId)
            continue;
        const std::string url = web->url();
        const std::string title = web->title();
        if (url == web->lastUrl && title == web->lastTitle)
            continue;
        const bool newPage = url != web->lastUrl;
        web->lastUrl = url;
        web->lastTitle = title;
        if (url.empty() || url == "about:blank")
            continue;
        session().setPage(web->tabId, url, title);
        if (!m_private && newPage)
            App::get().saveSession();
        pageChanged(web->tabId);
        changed = true;
    }
    if (changed) {
        m_sidebar->rebuild();
        updateTitle();
    }
    // The progress line in the address and the reload/stop button follow the page.
    if (WebArea* web = currentPage(); web && web->isAwake() && web->progress() < 1)
        m_sidebar->requestPaint();
}

void Browser::pageChanged(int64_t tab)
{
    const Tab* t = session().tab(tab);
    if (!t || m_private)
        return;
    App& app = App::get();
    const bool internal = t->url.rfind("hifi://", 0) == 0 || t->url.rfind("about:", 0) == 0 || t->url.rfind("file://", 0) == 0;
    if (!internal && !app.isAgentTab(tab) && !t->title.empty())
        app.history.record(t->url, t->title, app.now() / 1000);
    if (app.isAgentTab(tab)) {
        auto it = app.agents.find(t->space);
        if (it != app.agents.end()) {
            it->second.url = t->url;
            it->second.title = t->title;
            app.agentsChanged();
        }
    }
}

void Browser::updateTitle()
{
    std::string title;
    if (const Tab* t = session().tab(m_current))
        title = t->title.empty() ? hostOf(t->url) : t->title;
    if (title.empty())
        title = "New Tab";
    m_window.setTitle(title + (m_private ? " — Hi-Fi Private" : " — Hi-Fi"));
}

// ---- tabs -----------------------------------------------------------------------------------------

void Browser::activate(int64_t tab)
{
    const Tab* t = session().tab(tab);
    if (!t)
        return;
    if (t->space != m_space) {
        m_space = t->space;
        session().setCurrentSpace(m_space);
    }
    session().activate(tab, App::get().now());
    m_current = tab;
    if (Tab* x = session().tab(tab))
        x->sleeping = false;
    showPanes();
    m_sidebar->rebuild();
    updateTitle();
    if (!m_private)
        App::get().saveSession();
}

int64_t Browser::openTab(const std::string& url, bool background, int64_t after)
{
    std::string space = m_space;
    if (const Tab* opener = after ? session().tab(after) : nullptr)
        space = opener->space;
    // Hi-Fi's own pages and the user's links never open inside an agent space.
    if (!m_private && spaceIsAgents(space) && (url.rfind("hifi://", 0) == 0 || !after)) {
        for (const Space& s : session().spaces())
            if (s.owner == "user") {
                space = s.id;
                break;
            }
    }
    std::string target = url.empty() ? Settings::shared().value("homepage", "hifi://newtab") : url;
    if (m_private && target == "hifi://newtab")
        target = "hifi://newtab?private=1";
    const int64_t id = session().addTab(space, target, App::get().now(), after);
    if (background) {
        // A link opened in the background starts loading, but out of sight: hidden before its page
        // exists, so the engine never draws it at full size.
        if (WebArea* web = ensurePage(id, false)) {
            web->setShown(false);
            ensurePage(id, true);
        }
        m_sidebar->rebuild();
        showToast("Opened in the background");
    } else {
        activate(id);
    }
    if (!m_private)
        App::get().saveSession();
    return id;
}

void Browser::closeTab(int64_t tab)
{
    const Tab* t = session().tab(tab);
    if (!t)
        return;
    const std::string space = t->space;
    const bool wasCurrent = tab == m_current || shows(tab);
    int64_t next = 0;
    for (int64_t id : session().recentlyUsed(space))
        if (id != tab) {
            next = id;
            break;
        }
    if (m_private) {
        removePage(pageFor(tab));
        m_ownPages.erase(tab);
    } else {
        if (WebArea* web = pageFor(tab))
            m_cards->dropPage(web);
        App::get().closePage(tab);
    }
    session().closeTab(tab);
    if (wasCurrent) {
        m_current = 0;
        if (next && space == m_space)
            activate(next);
        else
            showPanes();
    }
    m_sidebar->rebuild();
    updateTitle();
    if (!m_private)
        App::get().saveSession();
}

void Browser::reopenClosed()
{
    const int64_t id = session().reopenClosed(App::get().now());
    if (id)
        activate(id);
    else
        showToast("No closed tabs to bring back");
}

void Browser::navigate(const std::string& input, bool newTab)
{
    std::string url = urlForInput(input, Settings::shared().value("search", configuredSearch()));
    if (Settings::shared().flag("https_only") && url.rfind("http://", 0) == 0 && url.find("://localhost") == std::string::npos &&
        url.find("://127.") == std::string::npos)
        url = "https://" + url.substr(7);
    if (newTab || !m_current || !session().tab(m_current)) {
        openTab(url);
        return;
    }
    Tab* t = session().tab(m_current);
    t->url = url;
    WebArea* web = ensurePage(m_current, false);
    if (web) {
        web->load(url);
        web->setFocus();
    }
    m_sidebar->rebuild();
}

void Browser::ask(const std::string& question, bool withPage)
{
    App& app = App::get();
    if (!app.aiOn() || m_private || !app.ai()) {
        navigate(question, !withPage);
        return;
    }
    const std::string conversation = app.ai()->ask(question, this, withPage ? m_current : 0);
    if (conversation.empty())
        return;
    if (withPage)
        openAskPanel(conversation);
    else
        navigate("hifi://answer?c=" + conversation, !m_current || !currentPage() ||
                                                        currentPage()->url().rfind("hifi://newtab", 0) != 0);
}

void Browser::showSpace(const std::string& id)
{
    if (m_private || !session().space(id))
        return;
    m_space = id;
    session().setCurrentSpace(id);
    const auto mru = session().recentlyUsed(id);
    m_current = 0;
    for (int64_t t : mru)
        if (const Tab* x = session().tab(t); x && !x->archived) {
            m_current = t;
            break;
        }
    if (m_current)
        session().activate(m_current, App::get().now());
    closePeek();
    showPanes();
    m_sidebar->rebuild();
    updateTitle();
    App::get().saveSession();
}

std::string Browser::currentSpace() const { return m_space; }

bool Browser::spaceIsAgents(const std::string& id) const
{
    const Space* s = session().space(id);
    return s && s->owner == "agent";
}

void Browser::forget(int64_t tab)
{
    if (m_private) {
        if (auto it = m_ownPages.find(tab); it != m_ownPages.end()) {
            removePage(it->second);
            m_ownPages.erase(it);
        }
    }
    if (tab == m_current || shows(tab)) {
        m_current = 0;
        for (int64_t id : session().recentlyUsed(m_space))
            if (id != tab) {
                if (const Tab* t = session().tab(id); t && !t->archived && t->space == m_space) {
                    m_current = id;
                    break;
                }
            }
        if (m_current)
            session().activate(m_current, App::get().now());
        showPanes();
    }
    m_sidebar->rebuild();
    updateTitle();
}

// ---- what floats over the page --------------------------------------------------------------------

void Browser::openCommandBar(bool newTab, const std::string& text)
{
    m_switcher->cancel();
    m_command->open(newTab, text);
    requestLayout();
}

void Browser::openSwitcher(bool backwards)
{
    if (m_switcher->isOpen()) {
        m_switcher->step(backwards);
        return;
    }
    m_switcher->open(backwards);
    requestLayout();
}

void Browser::peek(const std::string& url)
{
    if (!Settings::shared().flag("peek")) {
        openTab(url);
        return;
    }
    WebArea::Options o;
    o.profile = m_private ? "private" : App::get().profileFor(m_space);
    auto web = std::make_unique<WebArea>(o);
    App::get().wire(web.get(), this, 0, m_private);
    web->load(url);
    setPeekPage(std::move(web));
}

void Browser::setPeekPage(std::unique_ptr<WebArea> web)
{
    if (m_peekPage) {
        m_cards->dropPage(m_peekPage);
        m_peek->takeChild(m_peekPage);
    }
    m_peekPage = web.get();
    if (web)
        m_peek->addChild(std::move(web));
    m_peek->setVisible(m_peekPage != nullptr);
    requestLayout();
    requestPaint();
    if (m_peekPage)
        m_peekPage->setFocus();
}

void Browser::closePeek()
{
    if (!m_peekPage)
        return;
    setPeekPage(nullptr);
    if (WebArea* web = currentPage())
        web->setFocus();
}

bool Browser::peeking() const { return m_peekPage != nullptr; }

void Browser::promotePeek()
{
    if (!m_peekPage)
        return;
    const std::string url = m_peekPage->url();
    closePeek();
    openTab(url);
}

void Browser::showFind()
{
    if (!currentPage())
        return;
    m_find->open();
    requestLayout();
}

void Browser::askText(const std::string& title, const std::string& value, std::function<void(const std::string&)> done)
{
    m_command->prompt(title, value, std::move(done));
    requestLayout();
}

void Browser::showToast(const std::string& text) { m_overlay->toast(text); }

void Browser::showPermission(WebArea* web, const WebArea::Permission& p)
{
    // Agents never get the camera, the microphone, the screen or the location.
    if (!m_private && web && App::get().isAgentTab(web->tabId)) {
        p.answer(false);
        appendAudit({App::get().now(), App::get().session.tab(web->tabId) ? App::get().session.tab(web->tabId)->space : "",
                     "permission", p.kind + " for " + p.origin, "denied"});
        return;
    }
    m_cards->addPermission(web, p);
    requestLayout();
}

void Browser::showDialog(WebArea* web, const WebArea::Dialog& d)
{
    if (!m_private && web && App::get().isAgentTab(web->tabId)) {
        // An agent's page: answered for it, and noted.
        const std::string space = App::get().session.tab(web->tabId) ? App::get().session.tab(web->tabId)->space : "";
        d.answer(true, d.value);
        appendAudit({App::get().now(), space, "dialog", d.kind + ": " + d.message.substr(0, 200), "answered"});
        if (auto it = App::get().agents.find(space); it != App::get().agents.end()) {
            it->second.lastAction = "The page said: " + d.message.substr(0, 120);
            App::get().agentsChanged();
        }
        return;
    }
    m_cards->addDialog(web, d);
    requestLayout();
}

void Browser::showReview(const std::shared_ptr<PendingReview>& r)
{
    m_cards->addReview(r);
    requestLayout();
}

void Browser::reviewGone(uint64_t id)
{
    m_cards->removeReview(id);
    requestLayout();
}

void Browser::openAskPanel(const std::string& conversation)
{
    const std::string url = "hifi://answer?c=" + conversation;
    if (!m_askPage) {
        auto web = std::make_unique<WebArea>(WebArea::Options {});
        App::get().wire(web.get(), this, 0, false);
        m_askPage = web.get();
        m_askPanel->addChild(std::move(web));
    }
    m_askPage->load(url);
    m_askPanel->setVisible(true);
    requestLayout();
    m_sidebar->requestPaint();
}

void Browser::closeAskPanel()
{
    if (m_askPage) {
        m_askPanel->takeChild(m_askPage);
        m_askPage = nullptr;
    }
    m_askPanel->setVisible(false);
    requestLayout();
    m_sidebar->requestPaint();
}

bool Browser::askPanelOpen() const { return m_askPage != nullptr; }

void Browser::hoverPreview(int64_t tab, double y) { m_overlay->preview(tab, y); }

void Browser::hoverLink(const std::string& url) { m_overlay->link(url); }

// ---- the sidebar ------------------------------------------------------------------------------------

void Browser::toggleSidebar()
{
    m_sidebarHidden = !m_sidebarHidden;
    m_sidebarReveal = false;
    requestLayout();
    requestPaint();
}

bool Browser::sidebarShown() const { return !m_sidebarHidden || m_sidebarReveal; }

void Browser::refresh()
{
    m_sidebar->rebuild();
    m_takeover->requestPaint();
    updateTitle();
    requestPaint();
}

void Browser::applySettings()
{
    const std::string mode = Settings::shared().value("sidebar");
    m_sidebarHidden = mode == "hover" || mode == "hidden";
    m_sidebarReveal = false;
    m_sidebar->rebuild();
    requestLayout();
    requestPaint();
}

// ---- layout and drawing ------------------------------------------------------------------------------

ui::RectF Browser::contentRect() const
{
    const ui::RectF r = localRect();
    const double left = m_sidebarHidden ? kGap : Sidebar::kWidth;
    double right = r.width - kGap;
    if (m_askPage)
        right -= std::min(kAskWidth, r.width * 0.4) + kGap;
    double top = kGap;
    if (m_takeover->isVisible())
        top += TakeoverBar::kHeight + kGap;
    return {left, top, std::max(0.0, right - left), std::max(0.0, r.height - top - kGap)};
}

std::vector<ui::RectF> Browser::paneRects(const ui::RectF& a, size_t n, const std::string& layout) const
{
    std::vector<ui::RectF> out;
    if (n <= 1) {
        out.push_back(a);
        return out;
    }
    if (layout == "grid" && n >= 3) {
        const double w = (a.width - kGap) / 2, h = (a.height - kGap) / 2;
        for (size_t i = 0; i < n; ++i) {
            const size_t col = i % 2, row = i / 2;
            // Three panes: the third takes the whole bottom row.
            const double pw = n == 3 && i == 2 ? a.width : w;
            out.push_back({a.x + double(col) * (w + kGap), a.y + double(row) * (h + kGap), pw, h});
        }
        return out;
    }
    const bool rows = layout == "rows";
    const double size = ((rows ? a.height : a.width) - kGap * double(n - 1)) / double(n);
    for (size_t i = 0; i < n; ++i) {
        if (rows)
            out.push_back({a.x, a.y + double(i) * (size + kGap), a.width, size});
        else
            out.push_back({a.x + double(i) * (size + kGap), a.y, size, a.height});
    }
    return out;
}

void Browser::layout()
{
    const ui::RectF r = localRect();
    const bool inline_ = !m_sidebarHidden;
    if (inline_) {
        m_sidebar->setVisible(true);
        m_sidebar->setGeometry({0, 0, Sidebar::kWidth, r.height});
    } else {
        m_sidebar->setVisible(m_sidebarReveal);
        m_sidebar->setGeometry({kGap, kGap, Sidebar::kWidth - kGap, r.height - 2 * kGap});
    }
    const ui::RectF c = contentRect();
    m_takeover->setGeometry({c.x, kGap, c.width, TakeoverBar::kHeight});
    const auto shown = shownTabs();
    const Split* split = m_current ? session().splitOf(m_current) : nullptr;
    const auto rects = paneRects(c, std::max<size_t>(1, shown.size()), split ? split->layout : "columns");
    for (size_t i = 0; i < m_panes.size(); ++i) {
        if (i < rects.size())
            m_panes[i]->setGeometry(rects[i]);
        for (const auto& child : m_panes[i]->children())
            child->setGeometry({0, 0, m_panes[i]->geometry().width, m_panes[i]->geometry().height});
    }
    // Pages on the shelf keep the size they would be shown at, so they wake without a resize.
    for (const auto& child : m_shelf->children())
        child->setGeometry({0, 0, c.width, c.height});
    m_shelf->setGeometry(c);
    if (m_askPage) {
        const double w = std::min(kAskWidth, r.width * 0.4);
        m_askPanel->setGeometry({r.width - kGap - w, kGap, w, r.height - 2 * kGap});
        m_askPage->setGeometry({0, 0, w, r.height - 2 * kGap});
    }
    m_find->setGeometry({c.x + c.width - 372, c.y + 10, 360, 44});
    m_cards->setGeometry({c.x + c.width - CardStack::kWidth - 12, c.y + 12, CardStack::kWidth,
                          std::min(c.height - 24, std::max(1.0, m_cards->stackHeight() + 40))});
    // The stack measures its cards at its width; a second pass fits the height.
    m_cards->layout();
    m_cards->setGeometry({c.x + c.width - CardStack::kWidth - 12, c.y + 12, CardStack::kWidth,
                          std::min(c.height - 24, std::max(1.0, m_cards->stackHeight()))});
    if (m_peekPage) {
        const ui::RectF p {c.x + c.width * 0.08, c.y + c.height * 0.06, c.width * 0.84, c.height * 0.88};
        m_peek->setGeometry(p);
        m_peekPage->setGeometry({0, 0, p.width, p.height});
    }
    const double overlayLeft = inline_ ? Sidebar::kWidth : 0;
    m_overlay->setGeometry({overlayLeft, 0, r.width - overlayLeft, r.height});
    m_command->setGeometry(r);
    m_switcher->setGeometry(r);
}

void Browser::paint(ui::Painter& p)
{
    const draw::Palette& pal = draw::current();
    const ui::RectF r = localRect();
    ui::Color frame = pal.sidebar;
    if (const Space* s = session().space(m_space); s && !m_private)
        frame = draw::mix(pal.sidebar, draw::tint(s->tint), pal.dark ? 0.07 : 0.10);
    if (m_private)
        frame = pal.dark ? ui::Color::rgb(0x1d1626) : ui::Color::rgb(0x2a2236);
    p.fillRect(r, frame);
    draw::texture(p, r);
    const auto shown = shownTabs();
    for (size_t i = 0; i < m_panes.size() && i < shown.size(); ++i) {
        const ui::RectF g = m_panes[i]->geometry();
        p.drawShadow(g, 10, 6, pal.shadow.withAlpha(pal.dark ? 0.5 : 0.14), {0, 1});
        // The pane holding the current tab in a split is marked.
        if (shown.size() > 1 && shown[i] == m_current)
            p.strokeRoundedRect({g.x - 2, g.y - 2, g.width + 4, g.height + 4}, 12, pal.accent, 2);
    }
    if (m_askPage)
        p.drawShadow(m_askPanel->geometry(), 10, 6, pal.shadow.withAlpha(pal.dark ? 0.5 : 0.14), {0, 1});
    if (shown.empty()) {
        const ui::RectF c = contentRect();
        p.fillRoundedRect(c, 10, pal.window);
        draw::icon(p, "widget-add-linear", {c.x + c.width / 2 - 22, c.y + c.height / 2 - 60, 44, 44}, pal.sub);
        draw::text(p, m_private ? "A private window: nothing you do here is kept" : "No tab open in this space",
                   {c.x, c.y + c.height / 2 - 6, c.width, 26}, pal.font + 3, 650, pal.text, draw::Align::Center);
        draw::text(p, "Ctrl+T for a new tab · Ctrl+L to search or ask", {c.x, c.y + c.height / 2 + 22, c.width, 22}, pal.font,
                   500, pal.sub, draw::Align::Center);
    }
    if (m_peekPage) {
        p.fillRect(r, pal.shadow.withAlpha(pal.dark ? 0.45 : 0.22));
        const ui::RectF g = m_peek->geometry();
        p.drawShadow(g, 14, 22, pal.shadow, {0, 10});
        // "Open as tab" and "Close" over the card's top edge.
        const ui::RectF bar {g.x + g.width - 186, g.y - 38, 186, 30};
        p.fillRoundedRect(bar, 15, pal.card);
        draw::text(p, "Open as tab", {bar.x + 10, bar.y, 110, bar.height}, pal.font - 1, 600, pal.accent, draw::Align::Center);
        p.fillRect({bar.x + 124, bar.y + 7, 1, 16}, pal.line);
        draw::text(p, "Close", {bar.x + 128, bar.y, 54, bar.height}, pal.font - 1, 600, pal.text, draw::Align::Center);
    }
}

void Browser::hoverMove(const ui::PointerEvent& event)
{
    if (!m_sidebarHidden)
        return;
    base::EventLoop* loop = base::EventLoop::current();
    if (!m_sidebarReveal && event.position.x <= kGap + 2) {
        if (m_revealTimer < 0)
            m_revealTimer = loop->startTimer(std::chrono::milliseconds(120), false, [this] {
                m_revealTimer = -1;
                m_sidebarReveal = true;
                requestLayout();
                requestPaint();
            });
    } else if (m_sidebarReveal && event.position.x > Sidebar::kWidth + 24) {
        m_sidebarReveal = false;
        requestLayout();
        requestPaint();
    } else if (event.position.x > kGap + 2 && m_revealTimer >= 0) {
        loop->stopTimer(m_revealTimer);
        m_revealTimer = -1;
    }
}

void Browser::pointerLeave()
{
    if (m_revealTimer >= 0) {
        base::EventLoop::current()->stopTimer(m_revealTimer);
        m_revealTimer = -1;
    }
}

void Browser::pointerPress(const ui::PointerEvent& event)
{
    if (m_peekPage) {
        const ui::RectF g = m_peek->geometry();
        const ui::RectF bar {g.x + g.width - 186, g.y - 38, 186, 30};
        if (bar.contains(event.position)) {
            if (event.position.x < bar.x + 124)
                promotePeek();
            else
                closePeek();
            return;
        }
        if (!g.contains(event.position))
            closePeek();
        return;
    }
    // A click on a pane's frame in a split makes that pane's tab the current one.
    const auto shown = shownTabs();
    for (size_t i = 0; i < shown.size() && i < m_panes.size(); ++i) {
        const ui::RectF g = m_panes[i]->geometry();
        if (event.position.x >= g.x - kGap && event.position.x <= g.x + g.width + kGap && event.position.y >= g.y - kGap &&
            event.position.y <= g.y + g.height + kGap && shown[i] != m_current) {
            m_current = shown[i];
            session().activate(m_current, App::get().now());
            m_sidebar->rebuild();
            updateTitle();
            requestPaint();
            return;
        }
    }
}

bool Browser::keyPress(const ui::KeyEvent& event) { return shortcut(event); }

bool Browser::shortcut(const ui::KeyEvent& event)
{
    const std::string action = actionFor(App::get().bindings, event.modifiers, event.key);
    if (action.empty())
        return false;
    if (action == "escape") {
        if (m_switcher->isOpen())
            m_switcher->cancel();
        else if (m_command->isOpen())
            m_command->close();
        else if (m_peekPage)
            closePeek();
        else if (m_find->isOpen())
            m_find->close();
        else
            return false;  // the page has it
        requestLayout();
        return true;
    }
    if ((action == "switcher" || action == "switcher-back") && m_switcher->isOpen()) {
        m_switcher->step(action == "switcher-back");
        return true;
    }
    runAction(action);
    return true;
}

// ---- actions ----------------------------------------------------------------------------------------

void Browser::splitWith(int64_t other)
{
    if (!m_current || other == m_current || !session().tab(other))
        return;
    const Tab* a = session().tab(m_current);
    const Tab* b = session().tab(other);
    if (a->space != b->space) {
        showToast("Only tabs of one space can be split");
        return;
    }
    if (!session().split(m_current, other)) {
        showToast("A split holds at most four tabs");
        return;
    }
    if (const Split* s = session().splitOf(m_current); s && s->tabs.size() >= 3)
        session().setSplitLayout(m_current, "grid");
    showPanes();
    m_sidebar->rebuild();
    if (!m_private)
        App::get().saveSession();
}

void Browser::zap()
{
    WebArea* web = currentPage();
    if (!web || web->url().rfind("http", 0) != 0) {
        showToast("Zap works on web pages");
        return;
    }
    web->evaluate(zapPickerScript(), [](bool, std::string) {});
    showToast("Click what to hide on this site · Esc to stop");
}

void Browser::scrollPage(const std::string& how)
{
    WebArea* web = currentPage();
    if (!web)
        return;
    std::string js;
    if (how == "down")
        js = "scrollBy({top:80,behavior:'smooth'})";
    else if (how == "up")
        js = "scrollBy({top:-80,behavior:'smooth'})";
    else if (how == "half-down")
        js = "scrollBy({top:innerHeight/2,behavior:'smooth'})";
    else if (how == "half-up")
        js = "scrollBy({top:-innerHeight/2,behavior:'smooth'})";
    else if (how == "top")
        js = "scrollTo({top:0,behavior:'smooth'})";
    else if (how == "bottom")
        js = "scrollTo({top:document.documentElement.scrollHeight,behavior:'smooth'})";
    if (!js.empty())
        web->evaluate(js + ",0", [](bool, std::string) {});
}

void Browser::followHints()
{
    if (WebArea* web = currentPage())
        web->evaluate(kHintsScript, [this](bool ok, std::string count) {
            if (ok && count == "0")
                return;
            if (!ok)
                showToast("No links to follow here");
        });
}

void Browser::runAction(const std::string& action)
{
    App& app = App::get();
    WebArea* web = currentPage();
    Tab* tab = session().tab(m_current);
    const auto spaceIndex = [&](int n) {
        std::vector<std::string> ids;
        for (const Space& s : session().spaces())
            if (s.owner == "user")
                ids.push_back(s.id);
        if (n >= 0 && size_t(n) < ids.size())
            showSpace(ids[size_t(n)]);
    };
    const auto neighbour = [&](int delta) {
        const auto order = session().tabsIn(m_space);
        auto it = std::find(order.begin(), order.end(), m_current);
        if (order.empty())
            return;
        long i = it == order.end() ? 0 : long(it - order.begin()) + delta;
        i = (i + long(order.size())) % long(order.size());
        activate(order[size_t(i)]);
    };
    if (action == "command-bar")
        openCommandBar(false);
    else if (action == "new-tab")
        openCommandBar(true);
    else if (action == "close-tab") {
        if (m_peekPage)
            closePeek();
        else if (m_current)
            closeTab(m_current);
    } else if (action == "reopen-tab")
        reopenClosed();
    else if (action == "switcher")
        openSwitcher(false);
    else if (action == "switcher-back")
        openSwitcher(true);
    else if (action == "next-tab")
        neighbour(1);
    else if (action == "prev-tab")
        neighbour(-1);
    else if (action == "new-window")
        app.newWindow(false);
    else if (action == "private-window")
        app.newWindow(true);
    else if (action == "reload") {
        if (web) {
            if (!web->isAwake() && tab)
                web->load(tab->url);
            else
                web->reload();
        }
    } else if (action == "hard-reload") {
        if (web)
            web->reloadFromOrigin();
    } else if (action == "back") {
        if (m_peekPage)
            m_peekPage->back();
        else if (web)
            web->back();
    } else if (action == "forward") {
        if (web)
            web->forward();
    } else if (action == "find")
        showFind();
    else if (action == "find-next")
        m_find->next(false);
    else if (action == "toggle-sidebar")
        toggleSidebar();
    else if (action == "pin") {
        if (tab) {
            if (tab->pinned)
                session().unpin(m_current);
            else
                session().pin(m_current);
            m_sidebar->rebuild();
            if (!m_private)
                app.saveSession();
        }
    } else if (action == "bookmark") {
        if (tab && !m_private) {
            const bool added = app.bookmarks.toggle(tab->url, tab->title, app.now() / 1000);
            showToast(added ? "Bookmarked" : "Bookmark removed");
        }
    } else if (action == "split") {
        for (int64_t id : session().recentlyUsed(m_space))
            if (id != m_current && !shows(id)) {
                splitWith(id);
                return;
            }
        // No other tab: a new one beside this.
        if (m_current) {
            const int64_t keep = m_current;
            const int64_t id = session().addTab(m_space, m_private ? "hifi://newtab?private=1" : "hifi://newtab", app.now(), keep);
            session().split(keep, id);
            activate(id);
        }
    } else if (action == "unsplit") {
        if (m_current && session().splitOf(m_current)) {
            session().unsplit(m_current);
            showPanes();
            m_sidebar->rebuild();
            if (!m_private)
                app.saveSession();
        }
    } else if (action == "ask") {
        if (!app.aiOn() || m_private)
            showToast(m_private ? "The AI is off in private windows" : "The AI is off (Settings › AI)");
        else if (m_askPage)
            closeAskPanel();
        else
            openCommandBar(false, "");
    } else if (action == "tidy") {
        if (app.aiOn() && !m_private && app.ai())
            app.ai()->tidy(this, m_space);
        else
            runAction("tidy-site");
    } else if (action == "tidy-site") {
        const int n = session().tidy(m_space);
        m_sidebar->rebuild();
        showToast(n ? "Tidied into " + std::to_string(n) + (n == 1 ? " group" : " groups") : "Nothing to tidy");
        if (!m_private)
            app.saveSession();
    } else if (action == "history")
        openTab("hifi://history");
    else if (action == "downloads")
        openTab("hifi://downloads");
    else if (action == "settings")
        openTab("hifi://settings");
    else if (action == "archive")
        openTab("hifi://archive");
    else if (action == "agents")
        openTab("hifi://agents");
    else if (action == "boosts") {
        if (web && web->url().rfind("http", 0) == 0)
            openTab("hifi://boosts?site=" + siteOf(web->url()));
        else
            openTab("hifi://boosts");
    } else if (action == "zap")
        zap();
    else if (action == "copy-url") {
        if (web) {
            app.copyText(web->url());
            showToast("Address copied");
        }
    } else if (action == "mute") {
        if (tab) {
            tab->muted = !tab->muted;
            if (web)
                web->setMuted(tab->muted);
            showToast(tab->muted ? "Muted" : "Sound on");
            m_sidebar->requestPaint();
        }
    } else if (action == "zoom-in" || action == "zoom-out" || action == "zoom-reset") {
        if (web) {
            static const double steps[] = {0.5, 0.67, 0.75, 0.8, 0.9, 1.0, 1.1, 1.25, 1.5, 1.75, 2.0, 2.5, 3.0};
            double z = web->zoom();
            if (action == "zoom-reset")
                z = 1;
            else if (action == "zoom-in") {
                for (double s : steps)
                    if (s > z + 0.01) {
                        z = s;
                        break;
                    }
            } else {
                for (size_t i = std::size(steps); i-- > 0;)
                    if (steps[i] < z - 0.01) {
                        z = steps[i];
                        break;
                    }
            }
            web->setZoom(z);
            showToast(std::to_string(int(std::lround(z * 100))) + " %");
        }
    } else if (action == "fullscreen")
        m_window.setFullScreen(!m_window.states().fullScreen);
    else if (action == "pip") {
        if (web)
            web->evaluate(mediaCommandScript("pip"), [](bool, std::string) {});
    } else if (action.rfind("space-", 0) == 0 && action.size() == 7 && std::isdigit(static_cast<unsigned char>(action[6])))
        spaceIndex(action[6] - '1');
    else if (action == "space-next" || action == "space-prev") {
        const auto& spaces = session().spaces();
        auto it = std::find_if(spaces.begin(), spaces.end(), [&](const Space& s) { return s.id == m_space; });
        if (it != spaces.end()) {
            const long i = long(it - spaces.begin()) + (action == "space-next" ? 1 : -1);
            if (i >= 0 && size_t(i) < spaces.size())
                showSpace(spaces[size_t(i)].id);
        }
    } else if (action.rfind("tab-", 0) == 0) {
        const auto order = session().tabsIn(m_space);
        if (!order.empty()) {
            if (action == "tab-last")
                activate(order.back());
            else {
                const size_t n = size_t(std::max(1, std::atoi(action.c_str() + 4))) - 1;
                if (n < order.size())
                    activate(order[n]);
            }
        }
    } else if (action == "escape") {
        closePeek();
    } else if (action == "scroll-down")
        scrollPage("down");
    else if (action == "scroll-up")
        scrollPage("up");
    else if (action == "scroll-top")
        scrollPage("top");
    else if (action == "scroll-bottom")
        scrollPage("bottom");
    else if (action == "half-down")
        scrollPage("half-down");
    else if (action == "half-up")
        scrollPage("half-up");
    else if (action == "hint-links")
        followHints();
    else if (action == "peek-open")
        promotePeek();
    else if (action == "import")
        openTab("hifi://import");
    else if (action == "dictate") {
        if (app.ai())
            app.ai()->dictate(this);
    }
}

} // namespace hifi
