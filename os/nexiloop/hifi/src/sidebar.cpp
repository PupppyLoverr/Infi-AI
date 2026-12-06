#include "sidebar.h"

#include <algorithm>
#include <chrono>
#include <cmath>

#include "base/event_loop.h"
#include "browser.h"
#include "pages.h"
#include "ui/event.h"
#include "ui/menu.h"
#include "ui/painter.h"
#include "ui/window.h"
#include "ui_draw.h"
#include "web_area.h"

namespace hifi {

namespace ui = cutefish::ui;
namespace base = cutefish::base;
using draw::Align;

namespace {
constexpr double kControls = 44;   // the window's buttons and back/forward/reload
constexpr double kAddress = 40;    // the address pill
constexpr double kSpaces = 46;     // the spaces at the bottom
constexpr double kIndent = 14;

std::string titleOf(const Tab& t)
{
    if (!t.title.empty())
        return t.title;
    if (t.url.empty() || t.url == "about:blank")
        return "New Tab";
    if (const std::string page = pageName(t.url); !page.empty()) {
        for (const auto& [url, label] : pageList())
            if (pageName(url) == page)
                return label;
    }
    return hostOf(t.url);
}
} // namespace

Sidebar::Sidebar(Browser* browser)
    : m_browser(browser)
{
    setTracksHover(true);
    setMovesWindow(true);
    setClipsChildren(true);
}

Sidebar::~Sidebar()
{
    if (m_previewTimer >= 0)
        base::EventLoop::current()->stopTimer(m_previewTimer);
}

ui::RectF Sidebar::listRect() const
{
    const ui::RectF r = localRect();
    return {0, kControls + kAddress + 6, r.width, std::max(0.0, r.height - kControls - kAddress - 6 - kSpaces)};
}

ui::RectF Sidebar::spacesRect() const
{
    const ui::RectF r = localRect();
    return {0, r.height - kSpaces, r.width, kSpaces};
}

std::vector<std::pair<std::string, ui::RectF>> Sidebar::spaceButtons() const
{
    std::vector<std::pair<std::string, ui::RectF>> out;
    const ui::RectF s = spacesRect();
    const auto& spaces = m_browser->session().spaces();
    const double d = 26, gap = 6;
    const double room = s.width - 2 * 40;  // downloads and archive on the left, + on the right
    const double total = double(spaces.size()) * (d + gap) - gap;
    double x = s.x + 40 + std::max(0.0, (room - total) / 2);
    for (const Space& sp : spaces) {
        if (x + d > s.x + s.width - 40)
            break;
        out.push_back({sp.id, {x, s.y + (s.height - d) / 2, d, d}});
        x += d + gap;
    }
    return out;
}

void Sidebar::addTabRow(int64_t tab, int depth, double& y, bool pinned)
{
    const double h = draw::current().row;
    m_rows.push_back({Kind::Tab, tab, {}, depth, {8, y, geometry().width - 16, h}, pinned});
    y += h + 2;
}

void Sidebar::addFolderRows(const std::string& space, const std::string& parent, int depth, double& y)
{
    const Session& s = m_browser->session();
    const double h = draw::current().row;
    for (const Folder& f : s.folders()) {
        if (f.space != space || f.parent != parent)
            continue;
        m_rows.push_back({Kind::Folder, 0, f.id, depth, {8, y, geometry().width - 16, h}, true});
        y += h + 2;
        if (!f.open)
            continue;
        for (const Tab& t : s.tabs())
            if (t.space == space && t.pinned && t.folder == f.id && !t.archived)
                addTabRow(t.id, depth + 1, y, true);
        addFolderRows(space, f.id, depth + 1, y);
    }
}

void Sidebar::rebuild()
{
    m_rows.clear();
    const Session& s = m_browser->session();
    const std::string space = m_browser->currentSpace();
    const double h = draw::current().row;
    double y = 0;
    // The space's name.
    m_rows.push_back({Kind::PinnedHeader, 0, space, 0, {8, y, geometry().width - 16, 26}, true});
    y += 28;
    // Pinned: loose ones, then folders.
    for (const Tab& t : s.tabs())
        if (t.space == space && t.pinned && t.folder.empty() && !t.archived)
            addTabRow(t.id, 0, y, true);
    addFolderRows(space, {}, 0, y);
    // The line, "New Tab", then the tabs.
    m_rows.push_back({Kind::Divider, 0, {}, 0, {8, y + 2, geometry().width - 16, 22}, false});
    y += 26;
    m_rows.push_back({Kind::NewTab, 0, {}, 0, {8, y, geometry().width - 16, h}, false});
    y += h + 2;
    std::string group;
    for (int64_t id : s.tabsIn(space)) {
        const Tab* t = s.tab(id);
        if (!t || t->pinned)
            continue;
        if (t->group != group) {
            group = t->group;
            if (!group.empty()) {
                m_rows.push_back({Kind::GroupHeader, 0, group, 0, {8, y, geometry().width - 16, h - 4}, false});
                y += h - 2;
            }
        }
        if (!group.empty()) {
            const Group* g = s.group(group);
            if (g && !g->open)
                continue;
        }
        addTabRow(id, group.empty() ? 0 : 1, y, false);
    }
    m_contentHeight = y + 8;
    m_scroll = std::clamp(m_scroll, 0.0, std::max(0.0, m_contentHeight - listRect().height));
    requestPaint();
}

void Sidebar::paint(ui::Painter& p)
{
    const draw::Palette& pal = draw::current();
    const ui::RectF r = localRect();
    const Session& s = m_browser->session();
    const Space* space = s.space(m_browser->currentSpace());
    // The sidebar takes the space's tint.
    ui::Color bg = pal.sidebar;
    if (space)
        bg = draw::mix(pal.sidebar, draw::tint(space->tint), pal.dark ? 0.07 : 0.10);
    if (m_browser->isPrivate())
        bg = pal.dark ? ui::Color::rgb(0x1d1626) : ui::Color::rgb(0x2a2236);
    p.fillRect(r, bg);
    draw::texture(p, r);
    const ui::Color text = m_browser->isPrivate() ? ui::Color::rgb(0xefe9f7) : pal.text;
    const ui::Color sub = m_browser->isPrivate() ? ui::Color::rgb(0xb3a8c4) : pal.sub;

    // ---- the window's buttons and back / forward / reload
    const ui::Window& w = m_browser->window();
    const bool active = w.isActive();
    const uint32_t dots[3] = {0xff5f57, 0xfebc2e, 0x28c840};
    for (int i = 0; i < 3; ++i) {
        const ui::RectF d {14.0 + i * 20, 16, 12, 12};
        p.fillEllipse(d, active || m_hoverHit == Hit::WindowClose || m_hoverHit == Hit::WindowMin || m_hoverHit == Hit::WindowMax
                                 ? ui::Color::rgb(dots[i])
                                 : pal.line);
    }
    WebArea* page = m_browser->currentPage();
    const auto navButton = [&](Hit hit, const char* iconName, double x, bool enabled) {
        const ui::RectF b {x, 9, 26, 26};
        if (m_hoverHit == hit && enabled)
            p.fillRoundedRect(b, 7, pal.hover);
        draw::icon(p, iconName, {b.x + 5, b.y + 5, 16, 16}, enabled ? text : sub.withAlpha(0.4));
    };
    navButton(Hit::Back, "alt-arrow-left-linear", r.width - 96, page && page->canGoBack());
    navButton(Hit::Forward, "alt-arrow-right-linear", r.width - 68, page && page->canGoForward());
    navButton(Hit::Reload, page && page->progress() < 1 ? "close-square-linear" : "refresh-linear", r.width - 40, page != nullptr);

    // ---- the address
    const ui::RectF a {8, kControls, r.width - 16, kAddress - 6};
    p.fillRoundedRect(a, 10, m_hoverHit == Hit::Row && m_hover == -2 ? pal.selected : draw::mix(bg, pal.card, pal.dark ? 0.35 : 0.55));
    std::string shown = "Search or enter an address";
    const Tab* cur = s.tab(m_browser->current());
    const std::string url = page ? page->url() : cur ? cur->url : std::string();
    if (!url.empty() && url != "about:blank" && url.rfind("hifi://newtab", 0) != 0)
        shown = url.rfind("hifi://", 0) == 0 ? url : hostOf(url);
    const bool secure = url.rfind("https://", 0) == 0 || url.rfind("hifi://", 0) == 0;
    draw::icon(p, secure ? "lock-keyhole-linear" : "global-linear", {a.x + 9, a.y + 9, 16, 16}, sub);
    double right = a.x + a.width - 6;
    if (App::get().aiOn() && !m_browser->isPrivate()) {
        const ui::RectF b {right - 24, a.y + 5, 24, 24};
        if (m_hoverHit == Hit::Ask)
            p.fillRoundedRect(b, 6, pal.hover);
        draw::icon(p, "magic-stick-3-linear", {b.x + 4, b.y + 4, 16, 16}, m_browser->askPanelOpen() ? pal.accent : sub);
        right -= 26;
    }
    if (!url.empty() && url.rfind("http", 0) == 0) {
        const ui::RectF b {right - 24, a.y + 5, 24, 24};
        if (m_hoverHit == Hit::Boost)
            p.fillRoundedRect(b, 6, pal.hover);
        const bool boosted = App::get().boosts.find(siteOf(url)) != nullptr;
        draw::icon(p, "palette-linear", {b.x + 4, b.y + 4, 16, 16}, boosted ? pal.accent : sub);
        right -= 26;
    }
    draw::text(p, shown, {a.x + 32, a.y, right - a.x - 36, a.height}, pal.font, 500, url.empty() ? sub : text);
    if (page && page->progress() < 1 && page->progress() > 0)
        p.fillRoundedRect({a.x + 10, a.y + a.height - 3, (a.width - 20) * page->progress(), 2}, 1, pal.accent);

    // ---- the list
    const ui::RectF list = listRect();
    p.save();
    p.clip(list);
    p.translate({0, list.y - m_scroll});
    for (size_t i = 0; i < m_rows.size(); ++i) {
        const Row& row = m_rows[i];
        if (row.rect.y + row.rect.height < m_scroll || row.rect.y > m_scroll + list.height)
            continue;
        const ui::RectF rr = row.rect;
        const bool hovered = int(i) == m_hover && !m_dragging;
        const double indent = row.depth * kIndent;
        switch (row.kind) {
        case Kind::PinnedHeader: {
            std::string name = space ? space->name : "Space";
            if (space && !space->icon.empty())
                name = space->icon + "  " + name;
            draw::text(p, name, {rr.x + 6, rr.y, rr.width - 12, rr.height}, pal.font - 1, 650, sub);
            if (space && space->owner == "agent") {
                const auto it = App::get().agents.find(space->id);
                if (it != App::get().agents.end()) {
                    const AgentSpace& ag = it->second;
                    std::string st = ag.state == "user" ? "you have control" : ag.state;
                    if (ag.steps > 0)
                        st += " · " + std::to_string(ag.step) + "/" + std::to_string(ag.steps);
                    const double tw = draw::textWidth(st, pal.font - 2, 600);
                    const ui::RectF pill {rr.x + rr.width - tw - 18, rr.y + 4, tw + 12, rr.height - 8};
                    p.fillRoundedRect(pill, pill.height / 2, draw::tint(ag.state == "failed" ? "rose" : ag.state == "user" ? "amber" : space->tint).withAlpha(0.18));
                    draw::text(p, st, pill, pal.font - 2, 600, draw::tint(ag.state == "failed" ? "rose" : ag.state == "user" ? "amber" : space->tint), Align::Center);
                }
            }
            break;
        }
        case Kind::Folder: {
            const Folder* f = s.folder(row.id);
            if (!f)
                break;
            if (hovered)
                p.fillRoundedRect(rr, 8, pal.hover);
            draw::icon(p, f->open ? "alt-arrow-down-linear" : "alt-arrow-right-linear", {rr.x + 4 + indent, rr.y + (rr.height - 12) / 2, 12, 12}, sub);
            draw::icon(p, "folder-linear", {rr.x + 18 + indent, rr.y + (rr.height - 16) / 2, 16, 16}, text);
            draw::text(p, f->name, {rr.x + 40 + indent, rr.y, rr.width - 46 - indent, rr.height}, pal.font, 550, text);
            break;
        }
        case Kind::Tab: {
            const Tab* t = s.tab(row.tab);
            if (!t)
                break;
            const bool isCurrent = t->id == m_browser->current();
            const bool inView = m_browser->shows(t->id);
            if (isCurrent) {
                p.drawShadow(rr, 8, 3, pal.shadow.withAlpha(pal.dark ? 0.3 : 0.12), {0, 1});
                p.fillRoundedRect(rr, 8, pal.selected);
            } else if (inView) {
                p.fillRoundedRect(rr, 8, pal.selected.withAlpha(0.6));
            } else if (hovered) {
                p.fillRoundedRect(rr, 8, pal.hover);
            }
            const double ix = rr.x + 8 + indent;
            draw::siteBadge(p, t->url, {ix, rr.y + (rr.height - 16) / 2, 16, 16}, 4);
            WebArea* web = m_browser->pageFor(t->id);
            const bool asleep = !web || !web->isAwake();
            double tr = rr.x + rr.width - 6;
            if (hovered) {
                draw::icon(p, row.pinned ? "minus-square-linear" : "close-square-linear", {tr - 20, rr.y + (rr.height - 16) / 2, 16, 16}, sub);
                tr -= 22;
            }
            if (web && (web->playingAudio() || t->muted)) {
                draw::icon(p, t->muted ? "volume-cross-linear" : "volume-loud-linear", {tr - 18, rr.y + (rr.height - 14) / 2, 14, 14},
                           t->muted ? sub : pal.accent);
                tr -= 20;
            }
            if (s.splitOf(t->id)) {
                draw::icon(p, "widget-4-linear", {tr - 16, rr.y + (rr.height - 12) / 2, 12, 12}, sub);
                tr -= 16;
            }
            ui::Color tc = asleep && !isCurrent ? sub : text;
            draw::text(p, titleOf(*t), {ix + 24, rr.y, tr - ix - 28, rr.height}, pal.font, isCurrent ? 600 : 500, tc);
            break;
        }
        case Kind::Divider: {
            p.fillRect({rr.x + 6, rr.y + rr.height / 2, rr.width - 60, 1}, pal.line);
            const bool any = std::any_of(s.tabs().begin(), s.tabs().end(), [&](const Tab& t) {
                return t.space == m_browser->currentSpace() && !t.pinned && !t.archived;
            });
            if (any)
                draw::text(p, "Clear", {rr.x + rr.width - 50, rr.y, 46, rr.height}, pal.font - 2, 600,
                           m_hoverHit == Hit::Clear ? pal.accent : sub, Align::Right);
            break;
        }
        case Kind::NewTab:
            if (hovered)
                p.fillRoundedRect(rr, 8, pal.hover);
            draw::icon(p, "add-circle-linear", {rr.x + 8, rr.y + (rr.height - 16) / 2, 16, 16}, sub);
            draw::text(p, "New Tab", {rr.x + 32, rr.y, rr.width - 40, rr.height}, pal.font, 500, sub);
            break;
        case Kind::GroupHeader: {
            const Group* g = s.group(row.id);
            if (!g)
                break;
            if (hovered)
                p.fillRoundedRect(rr, 8, pal.hover);
            const ui::Color c = draw::tint(g->tint);
            p.fillRoundedRect({rr.x + 4, rr.y + 3, 3, rr.height - 6}, 1.5, c);
            draw::icon(p, g->open ? "alt-arrow-down-linear" : "alt-arrow-right-linear", {rr.x + 12, rr.y + (rr.height - 12) / 2, 12, 12}, sub);
            int count = 0;
            for (const Tab& t : s.tabs())
                count += t.group == g->id && !t.archived;
            draw::text(p, g->name, {rr.x + 28, rr.y, rr.width - 64, rr.height}, pal.font - 1, 650, c);
            draw::text(p, std::to_string(count), {rr.x + rr.width - 34, rr.y, 28, rr.height}, pal.font - 2, 600, sub, Align::Right);
            break;
        }
        case Kind::Controls:
        case Kind::Address:
        case Kind::Empty:
            break;
        }
    }
    // Where a dragged tab would land.
    if (m_dragging) {
        const ui::PointF at {m_dragAt.x, m_dragAt.y - list.y + m_scroll};
        for (const Row& row : m_rows)
            if (at.y >= row.rect.y && at.y < row.rect.y + row.rect.height) {
                if (row.kind == Kind::Folder || row.kind == Kind::GroupHeader)
                    p.strokeRoundedRect(row.rect, 8, pal.accent, 2);
                else
                    p.fillRect({row.rect.x, row.rect.y - 1, row.rect.width, 2}, pal.accent);
            }
    }
    p.restore();
    // The dragged tab follows the pointer.
    if (m_dragging) {
        if (const Tab* t = s.tab(m_dragTab)) {
            const ui::RectF g {m_dragAt.x - 80, m_dragAt.y - 14, 180, 28};
            p.drawShadow(g, 8, 6, pal.shadow);
            p.fillRoundedRect(g, 8, pal.card);
            draw::siteBadge(p, t->url, {g.x + 8, g.y + 6, 16, 16}, 4);
            draw::text(p, titleOf(*t), {g.x + 30, g.y, g.width - 36, g.height}, pal.font, 550, pal.text);
        }
    }

    // ---- the spaces
    const ui::RectF sr = spacesRect();
    p.fillRect({sr.x + 10, sr.y, sr.width - 20, 1}, pal.line);
    const auto corner = [&](Hit hit, const char* iconName, double x, bool lit) {
        const ui::RectF b {x, sr.y + 10, 26, 26};
        if (m_hoverHit == hit)
            p.fillRoundedRect(b, 7, pal.hover);
        draw::icon(p, iconName, {b.x + 5, b.y + 5, 16, 16}, lit ? pal.accent : sub);
    };
    if (!m_browser->isPrivate()) {
        corner(Hit::Downloads, "download-minimalistic-linear", 8, false);
        for (const auto& [id, rect] : spaceButtons()) {
            const Space* sp = s.space(id);
            if (!sp)
                continue;
            const bool on = id == m_browser->currentSpace();
            const ui::Color c = draw::tint(sp->tint);
            if (on)
                p.fillEllipse(rect, c.withAlpha(0.22));
            else if (m_hoverHit == Hit::Space && m_hoverSpace == id)
                p.fillEllipse(rect, pal.hover);
            const std::string label = !sp->icon.empty() ? sp->icon : sp->name.empty() ? "·" : sp->name.substr(0, 1);
            if (sp->owner == "agent") {
                draw::icon(p, "cpu-linear", {rect.x + 5, rect.y + 5, 16, 16}, on ? c : sub);
                const auto it = App::get().agents.find(id);
                if (it != App::get().agents.end() && (it->second.state == "running" || it->second.needsYou))
                    p.fillEllipse({rect.x + rect.width - 8, rect.y, 8, 8}, it->second.needsYou ? draw::tint("amber") : c);
            } else {
                draw::text(p, label, rect, pal.font, 700, on ? c : sub, Align::Center);
            }
        }
        corner(Hit::AddSpace, "add-circle-linear", sr.width - 34, false);
    } else {
        draw::icon(p, "ghost-linear", {12, sr.y + 15, 16, 16}, sub);
        draw::text(p, "Private window — nothing is kept", {34, sr.y, sr.width - 40, sr.height}, pal.font - 1, 550, sub);
    }
}

Sidebar::HitResult Sidebar::hitTest(ui::PointF pt) const
{
    HitResult h;
    const ui::RectF r = localRect();
    if (pt.y < kControls) {
        for (int i = 0; i < 3; ++i)
            if (std::hypot(pt.x - (20.0 + i * 20), pt.y - 22) < 9)
                return {i == 0 ? Hit::WindowClose : i == 1 ? Hit::WindowMin : Hit::WindowMax, -1, {}};
        if (pt.y > 8 && pt.y < 36) {
            if (pt.x >= r.width - 96 && pt.x < r.width - 70)
                return {Hit::Back, -1, {}};
            if (pt.x >= r.width - 68 && pt.x < r.width - 42)
                return {Hit::Forward, -1, {}};
            if (pt.x >= r.width - 40 && pt.x < r.width - 14)
                return {Hit::Reload, -1, {}};
        }
        return h;
    }
    if (pt.y < kControls + kAddress) {
        const double right = r.width - 14;
        if (App::get().aiOn() && !m_browser->isPrivate()) {
            if (pt.x >= right - 24 && pt.x < right)
                return {Hit::Ask, -1, {}};
            WebArea* web = m_browser->currentPage();
            if (web && web->url().rfind("http", 0) == 0 && pt.x >= right - 50 && pt.x < right - 26)
                return {Hit::Boost, -1, {}};
        } else if (WebArea* web = m_browser->currentPage(); web && web->url().rfind("http", 0) == 0 && pt.x >= right - 24 && pt.x < right) {
            return {Hit::Boost, -1, {}};
        }
        return {Hit::Row, -2, {}};
    }
    const ui::RectF sr = spacesRect();
    if (pt.y >= sr.y) {
        if (m_browser->isPrivate())
            return h;
        if (pt.x < 36)
            return {Hit::Downloads, -1, {}};
        if (pt.x > sr.width - 36)
            return {Hit::AddSpace, -1, {}};
        for (const auto& [id, rect] : spaceButtons())
            if (pt.x >= rect.x - 3 && pt.x < rect.x + rect.width + 3)
                return {Hit::Space, -1, id};
        return h;
    }
    const ui::RectF list = listRect();
    const ui::PointF at {pt.x, pt.y - list.y + m_scroll};
    for (size_t i = 0; i < m_rows.size(); ++i) {
        const Row& row = m_rows[i];
        if (at.y < row.rect.y || at.y >= row.rect.y + row.rect.height || at.x < row.rect.x || at.x >= row.rect.x + row.rect.width)
            continue;
        if (row.kind == Kind::Divider)
            return {at.x > row.rect.x + row.rect.width - 50 ? Hit::Clear : Hit::None, int(i), {}};
        if (row.kind == Kind::Tab) {
            const double rx = row.rect.x + row.rect.width;
            if (at.x >= rx - 26)
                return {Hit::Close, int(i), {}};
            WebArea* web = m_browser->pageFor(row.tab);
            const Tab* t = m_browser->session().tab(row.tab);
            if (((web && web->playingAudio()) || (t && t->muted)) && at.x >= rx - 48)
                return {Hit::Mute, int(i), {}};
        }
        if ((row.kind == Kind::Folder || row.kind == Kind::GroupHeader) && at.x < row.rect.x + 30 + row.depth * kIndent)
            return {Hit::Chevron, int(i), {}};
        return {Hit::Row, int(i), {}};
    }
    return h;
}

void Sidebar::hoverMove(const ui::PointerEvent& event)
{
    const HitResult h = hitTest(event.position);
    const int row = h.row;
    if (row != m_hover || h.hit != m_hoverHit || h.space != m_hoverSpace) {
        m_hover = row;
        m_hoverHit = h.hit;
        m_hoverSpace = h.space;
        requestPaint();
        // A tab held under the pointer shows its picture beside the sidebar.
        if (m_previewTimer >= 0)
            base::EventLoop::current()->stopTimer(m_previewTimer);
        m_previewTimer = -1;
        m_browser->hoverPreview(0, 0);
        if (row >= 0 && size_t(row) < m_rows.size() && m_rows[size_t(row)].kind == Kind::Tab &&
            Settings::shared().flag("hover_previews") && m_rows[size_t(row)].tab != m_browser->current()) {
            const int64_t tab = m_rows[size_t(row)].tab;
            const double y = m_rows[size_t(row)].rect.y + listRect().y - m_scroll;
            m_previewTimer = base::EventLoop::current()->startTimer(std::chrono::milliseconds(550), false, [this, tab, y] {
                m_previewTimer = -1;
                m_browser->hoverPreview(tab, y);
            });
        }
    }
    setCursorShape(h.hit == Hit::None ? ui::CursorShape::Default : ui::CursorShape::Pointer);
}

void Sidebar::pointerLeave()
{
    m_hover = -1;
    m_hoverHit = Hit::None;
    if (m_previewTimer >= 0)
        base::EventLoop::current()->stopTimer(m_previewTimer);
    m_previewTimer = -1;
    m_browser->hoverPreview(0, 0);
    requestPaint();
}

bool Sidebar::scroll(const ui::ScrollEvent& event)
{
    // Sideways swipes go through the spaces.
    if (std::abs(event.deltaX) > std::abs(event.deltaY) && !m_browser->isPrivate()) {
        m_swipe += event.deltaX;
        if (std::abs(m_swipe) > 80 || event.value120X != 0) {
            const auto& spaces = m_browser->session().spaces();
            auto it = std::find_if(spaces.begin(), spaces.end(), [&](const Space& s) { return s.id == m_browser->currentSpace(); });
            if (it != spaces.end()) {
                const long i = long(it - spaces.begin()) + (m_swipe > 0 || event.value120X > 0 ? 1 : -1);
                if (i >= 0 && size_t(i) < spaces.size())
                    m_browser->showSpace(spaces[size_t(i)].id);
            }
            m_swipe = 0;
        }
        if (event.stop)
            m_swipe = 0;
        return true;
    }
    m_scroll = std::clamp(m_scroll + event.deltaY, 0.0, std::max(0.0, m_contentHeight - listRect().height));
    requestPaint();
    return true;
}

void Sidebar::pointerPress(const ui::PointerEvent& event)
{
    m_press = -1;
    const HitResult h = hitTest(event.position);
    Session& s = m_browser->session();
    if (event.button == ui::MouseButton::Right) {
        if (h.hit == Hit::Space)
            return spaceMenu(h.space, event.position);
        if (h.row >= 0 && size_t(h.row) < m_rows.size()) {
            const Row& row = m_rows[size_t(h.row)];
            if (row.kind == Kind::Tab)
                return tabMenu(row.tab, event.position);
            if (row.kind == Kind::Folder)
                return folderMenu(row.id, event.position);
            if (row.kind == Kind::GroupHeader)
                return groupMenu(row.id, event.position);
            if (row.kind == Kind::PinnedHeader)
                return areaMenu(event.position, true);
        }
        if (event.position.y > listRect().y && event.position.y < spacesRect().y)
            return areaMenu(event.position, false);
        return;
    }
    if (event.button == ui::MouseButton::Middle) {
        if (h.row >= 0 && size_t(h.row) < m_rows.size() && m_rows[size_t(h.row)].kind == Kind::Tab)
            m_browser->closeTab(m_rows[size_t(h.row)].tab);
        return;
    }
    ui::Window& w = m_browser->window();
    switch (h.hit) {
    case Hit::WindowClose:
        if (w.onCloseRequested)
            w.onCloseRequested();
        return;
    case Hit::WindowMin: w.minimize(); return;
    case Hit::WindowMax: w.setMaximized(!w.states().maximized); return;
    case Hit::Back: m_browser->runAction("back"); return;
    case Hit::Forward: m_browser->runAction("forward"); return;
    case Hit::Reload: {
        WebArea* web = m_browser->currentPage();
        if (web && web->progress() < 1)
            web->stop();
        else
            m_browser->runAction("reload");
        return;
    }
    case Hit::Ask:
        m_browser->runAction("ask");
        return;
    case Hit::Boost:
        if (WebArea* web = m_browser->currentPage())
            m_browser->openTab("hifi://boosts?site=" + siteOf(web->url()));
        return;
    case Hit::Downloads: m_browser->openTab("hifi://downloads"); return;
    case Hit::Archive: m_browser->openTab("hifi://archive"); return;
    case Hit::Agents: m_browser->openTab("hifi://agents"); return;
    case Hit::Space: m_browser->showSpace(h.space); return;
    case Hit::AddSpace:
        m_browser->askText("Name of the new space", "", [this](const std::string& name) {
            if (name.empty())
                return;
            Session& ses = m_browser->session();
            const auto& t = tints();
            const std::string id = ses.addSpace(name, t[ses.spaces().size() % t.size()]);
            App::get().saveSession();
            m_browser->showSpace(id);
        });
        return;
    case Hit::Clear: {
        // Unpinned tabs go to the archive (Ctrl+Shift+A brings them back).
        std::vector<int64_t> gone;
        for (const Tab& t : s.tabs())
            if (t.space == m_browser->currentSpace() && !t.pinned && !t.archived && !s.splitOf(t.id))
                gone.push_back(t.id);
        for (int64_t id : gone) {
            if (Tab* t = s.tab(id)) {
                t->archived = true;
                t->archivedAt = App::get().now();
            }
            if (!m_browser->isPrivate())
                App::get().closePage(id);
            m_browser->forget(id);
        }
        App::get().saveSession();
        m_browser->showToast(std::to_string(gone.size()) + " tabs archived");
        m_browser->refresh();
        return;
    }
    case Hit::Close: {
        const Row& row = m_rows[size_t(h.row)];
        if (row.pinned) {
            // A pinned tab is not closed: its page goes to sleep, back at its pinned address.
            s.resetPinned(row.tab);
            if (WebArea* web = m_browser->pageFor(row.tab)) {
                web->sleep();
                if (const Tab* t = s.tab(row.tab))
                    web->lastUrl = t->url;
            }
            if (row.tab == m_browser->current()) {
                const auto mru = s.recentlyUsed(m_browser->currentSpace());
                for (int64_t id : mru)
                    if (id != row.tab) {
                        m_browser->activate(id);
                        break;
                    }
            }
            m_browser->refresh();
        } else {
            m_browser->closeTab(row.tab);
        }
        return;
    }
    case Hit::Mute: {
        const Row& row = m_rows[size_t(h.row)];
        if (Tab* t = s.tab(row.tab)) {
            t->muted = !t->muted;
            if (WebArea* web = m_browser->pageFor(row.tab))
                web->setMuted(t->muted);
        }
        requestPaint();
        return;
    }
    case Hit::Chevron: {
        const Row& row = m_rows[size_t(h.row)];
        if (row.kind == Kind::Folder) {
            if (const Folder* f = s.folder(row.id))
                s.setFolderOpen(row.id, !f->open);
        } else if (const Group* g = s.group(row.id)) {
            s.setGroupOpen(row.id, !g->open);
        }
        App::get().saveSession();
        rebuild();
        return;
    }
    case Hit::Row:
        if (h.row == -2) {
            m_browser->openCommandBar(false);
            return;
        }
        m_press = h.row;
        m_pressAt = event.position;
        if (size_t(h.row) < m_rows.size()) {
            const Row& row = m_rows[size_t(h.row)];
            if (row.kind == Kind::Tab) {
                // Shift-click: Peek; Ctrl-click: split with the current tab.
                if (event.modifiers & ui::ShiftModifier) {
                    if (const Tab* t = s.tab(row.tab))
                        m_browser->peek(t->url);
                    m_press = -1;
                } else if (event.modifiers & ui::ControlModifier) {
                    m_browser->splitWith(row.tab);
                    m_press = -1;
                }
            } else if (row.kind == Kind::NewTab) {
                m_browser->openCommandBar(true);
                m_press = -1;
            } else if (row.kind == Kind::Folder || row.kind == Kind::GroupHeader) {
                if (row.kind == Kind::Folder) {
                    if (const Folder* f = s.folder(row.id))
                        s.setFolderOpen(row.id, !f->open);
                } else if (const Group* g = s.group(row.id)) {
                    s.setGroupOpen(row.id, !g->open);
                }
                App::get().saveSession();
                rebuild();
                m_press = -1;
            }
        }
        return;
    default:
        return;
    }
}

void Sidebar::pointerMove(const ui::PointerEvent& event)
{
    if (m_press < 0 || size_t(m_press) >= m_rows.size())
        return;
    const Row& row = m_rows[size_t(m_press)];
    if (row.kind != Kind::Tab)
        return;
    if (!m_dragging && std::hypot(event.position.x - m_pressAt.x, event.position.y - m_pressAt.y) > 5) {
        m_dragging = true;
        m_dragTab = row.tab;
        m_browser->hoverPreview(0, 0);
    }
    if (m_dragging) {
        m_dragAt = event.position;
        // Near the ends of the list it scrolls.
        const ui::RectF list = listRect();
        if (event.position.y < list.y + 20)
            m_scroll = std::max(0.0, m_scroll - 6);
        else if (event.position.y > list.y + list.height - 20)
            m_scroll = std::min(std::max(0.0, m_contentHeight - list.height), m_scroll + 6);
        requestPaint();
    }
}

void Sidebar::pointerRelease(const ui::PointerEvent& event)
{
    if (m_dragging) {
        m_dragging = false;
        drop(m_dragTab, event.position);
        m_press = -1;
        return;
    }
    if (m_press >= 0 && size_t(m_press) < m_rows.size() && m_rows[size_t(m_press)].kind == Kind::Tab)
        m_browser->activate(m_rows[size_t(m_press)].tab);
    m_press = -1;
}

void Sidebar::drop(int64_t tab, ui::PointF p)
{
    Session& s = m_browser->session();
    // Onto a space at the bottom: the tab moves there.
    if (p.y >= spacesRect().y) {
        for (const auto& [id, rect] : spaceButtons())
            if (p.x >= rect.x - 3 && p.x < rect.x + rect.width + 3 && id != m_browser->currentSpace()) {
                const Space* sp = s.space(id);
                if (sp && sp->owner == "agent") {
                    m_browser->showToast("Tabs cannot be given to an agent space");
                    break;
                }
                s.moveToSpace(tab, id);
                if (tab == m_browser->current())
                    m_browser->forget(tab);
                App::get().saveSession();
                m_browser->showToast("Moved to " + (sp ? sp->name : std::string("the space")));
                break;
            }
        m_browser->refresh();
        return;
    }
    const ui::RectF list = listRect();
    const ui::PointF at {p.x, p.y - list.y + m_scroll};
    const std::vector<int64_t> order = s.tabsIn(m_browser->currentSpace());
    const auto indexOf = [&](int64_t id) { return size_t(std::find(order.begin(), order.end(), id) - order.begin()); };
    for (const Row& row : m_rows) {
        if (at.y < row.rect.y || at.y >= row.rect.y + row.rect.height)
            continue;
        switch (row.kind) {
        case Kind::Folder:
            s.moveToFolder(tab, row.id);
            break;
        case Kind::PinnedHeader:
            s.pin(tab);
            break;
        case Kind::GroupHeader:
            if (const Tab* t = s.tab(tab); t && t->pinned)
                s.unpin(tab);
            s.setGroup(tab, row.id);
            break;
        case Kind::Divider:
        case Kind::NewTab:
            if (const Tab* t = s.tab(tab); t && t->pinned)
                s.unpin(tab);
            s.setGroup(tab, {});
            for (size_t i = 0; i < order.size(); ++i)
                if (const Tab* t = s.tab(order[i]); t && !t->pinned) {
                    s.move(tab, i);
                    break;
                }
            break;
        case Kind::Tab:
            if (row.tab != tab)
                s.move(tab, indexOf(row.tab));
            break;
        default:
            break;
        }
        break;
    }
    // Below every row: the end of the list, unpinned.
    if (!m_rows.empty() && at.y >= m_rows.back().rect.y + m_rows.back().rect.height) {
        if (const Tab* t = s.tab(tab); t && t->pinned)
            s.unpin(tab);
        s.setGroup(tab, {});
        s.move(tab, order.size() - 1);
    }
    App::get().saveSession();
    m_browser->refresh();
}

// ---- menus ---------------------------------------------------------------------------------------

void Sidebar::tabMenu(int64_t tab, ui::PointF at)
{
    Session& s = m_browser->session();
    const Tab* t = s.tab(tab);
    if (!t)
        return;
    m_menu = std::make_unique<ui::Menu>();
    ui::Menu& m = *m_menu;
    Browser* b = m_browser;
    m.addItem("Open in Peek", [b, url = t->url] { b->peek(url); });
    if (tab != b->current())
        m.addItem("Split with current tab", [b, tab] { b->splitWith(tab); });
    if (s.splitOf(tab))
        m.addItem("Leave split view", [b, tab] {
            b->session().unsplit(tab);
            App::get().saveSession();
            b->activate(tab);
        });
    m.addSeparator();
    if (t->pinned) {
        m.addItem("Unpin", [b, tab] {
            b->session().unpin(tab);
            App::get().saveSession();
            b->refresh();
        });
        if (t->url != t->pinnedUrl && !t->pinnedUrl.empty())
            m.addItem("Go back to the pinned address", [b, tab] {
                b->session().resetPinned(tab);
                if (const Tab* x = b->session().tab(tab))
                    if (WebArea* web = b->pageFor(tab))
                        web->load(x->url);
                b->refresh();
            });
        ui::Menu* folders = m.addSubmenu("Move to folder");
        folders->addItem("No folder", [b, tab] {
            b->session().moveToFolder(tab, {});
            App::get().saveSession();
            b->refresh();
        });
        for (const Folder& f : s.folders())
            if (f.space == t->space)
                folders->addItem(s.folderPath(f.id), [b, tab, id = f.id] {
                    b->session().moveToFolder(tab, id);
                    App::get().saveSession();
                    b->refresh();
                });
    } else {
        m.addItem("Pin", [b, tab] {
            b->session().pin(tab);
            App::get().saveSession();
            b->refresh();
        });
        ui::Menu* groups = m.addSubmenu("Add to group");
        groups->addItem("New group…", [b, tab] {
            b->askText("Name of the group", "", [b, tab](const std::string& name) {
                if (name.empty())
                    return;
                Session& ses = b->session();
                const Tab* x = ses.tab(tab);
                if (!x)
                    return;
                const auto& t = tints();
                ses.addGroup(x->space, name, t[(ses.groups().size() + 1) % t.size()], {tab});
                App::get().saveSession();
                b->refresh();
            });
        });
        for (const Group& g : s.groups())
            if (g.space == t->space)
                groups->addItem(g.name, [b, tab, id = g.id] {
                    b->session().setGroup(tab, id);
                    App::get().saveSession();
                    b->refresh();
                });
        if (!t->group.empty())
            m.addItem("Remove from group", [b, tab] {
                b->session().setGroup(tab, {});
                App::get().saveSession();
                b->refresh();
            });
    }
    if (!b->isPrivate()) {
        ui::Menu* spaces = m.addSubmenu("Move to space");
        for (const Space& sp : s.spaces())
            if (sp.id != t->space && sp.owner == "user")
                spaces->addItem(sp.name, [b, tab, id = sp.id] {
                    b->session().moveToSpace(tab, id);
                    b->forget(tab);
                    App::get().saveSession();
                    b->refresh();
                });
    }
    m.addSeparator();
    m.addItem(t->muted ? "Unmute" : "Mute", [b, tab] {
        if (Tab* x = b->session().tab(tab)) {
            x->muted = !x->muted;
            if (WebArea* web = b->pageFor(tab))
                web->setMuted(x->muted);
        }
        b->refresh();
    });
    m.addItem("Copy address", [url = t->url] { App::get().copyText(url); });
    m.addItem("Duplicate", [b, url = t->url, tab] { b->openTab(url, true, tab); });
    if (WebArea* web = b->pageFor(tab); web && web->isAwake() && tab != b->current())
        m.addItem("Put to sleep", [b, tab] {
            if (WebArea* w = b->pageFor(tab))
                w->sleep();
            if (Tab* x = b->session().tab(tab))
                x->sleeping = true;
            b->refresh();
        });
    if (!b->isPrivate() && !t->pinned)
        m.addItem("Archive", [b, tab] {
            if (Tab* x = b->session().tab(tab)) {
                x->archived = true;
                x->archivedAt = App::get().now();
            }
            App::get().closePage(tab);
            b->forget(tab);
            App::get().saveSession();
            b->refresh();
        });
    m.addSeparator();
    m.addItem("Close", [b, tab] { b->closeTab(tab); }, "Ctrl+W");
    m.addItem("Close other tabs", [b, tab] {
        std::vector<int64_t> others;
        for (const Tab& x : b->session().tabs())
            if (x.space == b->currentSpace() && x.id != tab && !x.pinned && !x.archived)
                others.push_back(x.id);
        for (int64_t id : others)
            b->closeTab(id);
    });
    m.popup(&m_browser->window(), mapToWindow(at));
}

void Sidebar::folderMenu(const std::string& folder, ui::PointF at)
{
    m_menu = std::make_unique<ui::Menu>();
    Browser* b = m_browser;
    m_menu->addItem("Rename…", [b, folder] {
        const Folder* f = b->session().folder(folder);
        b->askText("Name of the folder", f ? f->name : "", [b, folder](const std::string& name) {
            if (!name.empty() && b->session().renameFolder(folder, name)) {
                App::get().saveSession();
                b->refresh();
            }
        });
    });
    m_menu->addItem("New folder inside…", [b, folder] {
        b->askText("Name of the folder", "", [b, folder](const std::string& name) {
            if (name.empty())
                return;
            b->session().addFolder(b->currentSpace(), name, folder);
            App::get().saveSession();
            b->refresh();
        });
    });
    m_menu->addItem("Open all", [b, folder] {
        for (const Tab& t : b->session().tabs())
            if (t.folder == folder && t.pinned)
                b->ensurePage(t.id);
        b->refresh();
    });
    m_menu->addSeparator();
    m_menu->addItem("Delete folder (keeps its tabs)", [b, folder] {
        b->session().removeFolder(folder);
        App::get().saveSession();
        b->refresh();
    });
    m_menu->popup(&m_browser->window(), mapToWindow(at));
}

void Sidebar::groupMenu(const std::string& group, ui::PointF at)
{
    m_menu = std::make_unique<ui::Menu>();
    Browser* b = m_browser;
    const Group* g = b->session().group(group);
    if (!g)
        return;
    m_menu->addItem("Rename…", [b, group] {
        const Group* x = b->session().group(group);
        b->askText("Name of the group", x ? x->name : "", [b, group](const std::string& name) {
            const Group* y = b->session().group(group);
            if (!name.empty() && y && b->session().renameGroup(group, name, y->tint)) {
                App::get().saveSession();
                b->refresh();
            }
        });
    });
    ui::Menu* colours = m_menu->addSubmenu("Colour");
    for (const std::string& t : tints())
        colours->addItem(t, [b, group, t] {
            if (const Group* x = b->session().group(group)) {
                b->session().renameGroup(group, x->name, t);
                App::get().saveSession();
                b->refresh();
            }
        });
    m_menu->addItem("Ungroup", [b, group] {
        b->session().removeGroup(group);
        App::get().saveSession();
        b->refresh();
    });
    m_menu->addItem("Close the group's tabs", [b, group] {
        std::vector<int64_t> ids;
        for (const Tab& t : b->session().tabs())
            if (t.group == group)
                ids.push_back(t.id);
        for (int64_t id : ids)
            b->closeTab(id);
        b->session().removeGroup(group);
        App::get().saveSession();
        b->refresh();
    });
    m_menu->popup(&m_browser->window(), mapToWindow(at));
}

void Sidebar::spaceMenu(const std::string& space, ui::PointF at)
{
    m_menu = std::make_unique<ui::Menu>();
    Browser* b = m_browser;
    const Space* sp = b->session().space(space);
    if (!sp)
        return;
    if (sp->owner == "agent") {
        m_menu->addItem("Agent spaces…", [b] { b->openTab("hifi://agents"); });
        m_menu->addItem("Close this agent space", [space] { App::get().closeAgentSpace(space); });
        m_menu->popup(&m_browser->window(), mapToWindow(at));
        return;
    }
    m_menu->addItem("Rename…", [b, space] {
        const Space* x = b->session().space(space);
        b->askText("Name of the space", x ? x->name : "", [b, space](const std::string& name) {
            if (Space* y = b->session().space(space); y && !name.empty()) {
                y->name = name;
                App::get().saveSession();
                b->refresh();
            }
        });
    });
    m_menu->addItem("Icon…", [b, space] {
        const Space* x = b->session().space(space);
        b->askText("An emoji or a letter for the space", x ? x->icon : "", [b, space](const std::string& icon) {
            if (Space* y = b->session().space(space)) {
                y->icon = icon.substr(0, 8);
                App::get().saveSession();
                b->refresh();
            }
        });
    });
    ui::Menu* colours = m_menu->addSubmenu("Colour");
    for (const std::string& t : tints())
        colours->addItem(t, [b, space, t] {
            if (Space* y = b->session().space(space)) {
                y->tint = t;
                App::get().saveSession();
                b->refresh();
            }
        });
    ui::Menu* profile = m_menu->addSubmenu("Logins and cookies");
    profile->addItem(sp->profile == "default" ? "✓ Shared with other spaces" : "Shared with other spaces", [b, space] {
        if (Space* y = b->session().space(space)) {
            y->profile = "default";
            App::get().saveSession();
            b->showToast("New pages in this space use the shared logins");
        }
    });
    profile->addItem(sp->profile != "default" ? "✓ Its own" : "Its own", [b, space] {
        if (Space* y = b->session().space(space)) {
            y->profile = "space-" + space;
            App::get().saveSession();
            b->showToast("New pages in this space keep logins of their own");
        }
    });
    m_menu->addSeparator();
    m_menu->addItem("Delete space…", [b, space] {
        b->askText("Type DELETE to close this space and all its tabs", "", [b, space](const std::string& answer) {
            if (answer != "DELETE")
                return;
            std::vector<int64_t> ids;
            for (const Tab& t : b->session().tabs())
                if (t.space == space)
                    ids.push_back(t.id);
            for (int64_t id : ids) {
                App::get().closePage(id);
                b->forget(id);
            }
            if (b->session().removeSpace(space)) {
                App::get().saveSession();
                b->showSpace(b->session().currentSpace());
            }
        });
    });
    m_menu->popup(&m_browser->window(), mapToWindow(at));
}

void Sidebar::areaMenu(ui::PointF at, bool pinned)
{
    m_menu = std::make_unique<ui::Menu>();
    Browser* b = m_browser;
    m_menu->addItem("New tab", [b] { b->openCommandBar(true); }, "Ctrl+T");
    m_menu->addItem("New folder…", [b] {
        b->askText("Name of the folder", "", [b](const std::string& name) {
            if (name.empty())
                return;
            b->session().addFolder(b->currentSpace(), name);
            App::get().saveSession();
            b->refresh();
        });
    });
    if (!pinned) {
        m_menu->addItem("Tidy tabs by site", [b] { b->runAction("tidy-site"); });
        if (App::get().aiOn() && !b->isPrivate())
            m_menu->addItem("Tidy tabs by topic", [b] { b->runAction("tidy"); });
    }
    m_menu->addItem("Reopen closed tab", [b] { b->reopenClosed(); }, "Ctrl+Shift+T");
    if (!b->isPrivate()) {
        m_menu->addSeparator();
        m_menu->addItem("Archive", [b] { b->openTab("hifi://archive"); });
        m_menu->addItem("Agent spaces", [b] { b->openTab("hifi://agents"); });
        m_menu->addItem("Settings", [b] { b->openTab("hifi://settings"); });
    }
    m_menu->popup(&m_browser->window(), mapToWindow(at));
}

} // namespace hifi
