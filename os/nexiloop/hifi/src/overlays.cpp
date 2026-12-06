#include "overlays.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <set>

#include "ask_query.h"
#include "base/event_loop.h"
#include "browser.h"
#include "pages.h"
#include "ui/event.h"
#include "ui/keys.h"
#include "ui/painter.h"
#include "ui_draw.h"

namespace hifi {

namespace ui = cutefish::ui;
namespace base = cutefish::base;
using draw::Align;

namespace {

std::string lower(std::string s)
{
    for (char& c : s)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string trim(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos)
        return {};
    const size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

bool matches(const std::string& haystack, const std::string& needle)
{
    return lower(haystack).find(needle) != std::string::npos;
}

// Words that fit `width`, at most `maxLines` lines; the last is cut with an ellipsis.
std::vector<std::string> wrap(const std::string& text, double width, double size, int weight, size_t maxLines)
{
    std::vector<std::string> lines;
    std::string line;
    size_t i = 0;
    auto flush = [&] {
        lines.push_back(line);
        line.clear();
    };
    while (i < text.size()) {
        if (text[i] == '\n') {
            flush();
            ++i;
            continue;
        }
        size_t j = text.find_first_of(" \n", i);
        if (j == std::string::npos)
            j = text.size();
        const std::string word = text.substr(i, j - i);
        const std::string tryLine = line.empty() ? word : line + " " + word;
        if (!line.empty() && draw::textWidth(tryLine, size, weight) > width) {
            flush();
            line = word;
        } else {
            line = tryLine;
        }
        i = j < text.size() && text[j] == ' ' ? j + 1 : j;
        if (lines.size() >= maxLines)
            break;
    }
    if (!line.empty() && lines.size() < maxLines)
        lines.push_back(line);
    if (lines.size() >= maxLines && i < text.size() && !lines.empty())
        lines.back() += "…";
    return lines;
}

void button(ui::Painter& p, const ui::RectF& r, const std::string& label, bool primary, bool danger, bool hovered)
{
    const draw::Palette& pal = draw::current();
    ui::Color bg = primary ? (danger ? pal.danger : pal.accent) : pal.hover;
    if (hovered)
        bg = primary ? draw::mix(bg, ui::Color::rgb(0xffffff), 0.12) : pal.selected;
    p.fillRoundedRect(r, 8, bg);
    draw::text(p, label, r, pal.font, 600, primary ? pal.accentText : pal.text, Align::Center);
}

void cardBackground(ui::Painter& p, const ui::RectF& r)
{
    const draw::Palette& pal = draw::current();
    p.drawShadow(r, 14, 14, pal.shadow, {0, 6});
    p.fillRoundedRect(r, 14, pal.card);
    p.strokeRoundedRect(r, 14, pal.line, 1);
}

} // namespace

// ============================================================================================
// CommandBar

CommandBar::CommandBar(Browser* browser)
    : m_browser(browser)
    , m_field(addChild<KeyField>())
{
    setVisible(false);
    setTracksHover(true);
    m_field->setFrameVisible(false);
    m_field->setFontSize(17);
    m_field->setPlaceholder("Search, ask, or enter an address");
    m_field->onTextChanged = [this] { update(); };
    m_field->onAccepted = [this] { accept(m_selected, false); };
    m_field->onKey = [this](const ui::KeyEvent& e) { return key(e); };
}

std::vector<CommandBar::Result> CommandBar::results(const std::string& typed, const Session& session,
                                                    const std::string& space, const History& history,
                                                    const Bookmarks& bookmarks, bool ai, bool isPrivate, int64_t current)
{
    std::vector<Result> out;
    const std::string text = trim(typed);
    const std::string needle = lower(text);
    std::set<std::string> seen;
    const auto tabTitle = [](const Tab& t) { return t.title.empty() ? hostOf(t.url) : t.title; };
    if (text.empty()) {
        // The tabs used last, then what was visited lately.
        for (int64_t id : session.recentlyUsed(space)) {
            const Tab* t = session.tab(id);
            if (!t || id == current || out.size() >= 6)
                continue;
            out.push_back({"tab", tabTitle(*t), "Switch to tab · " + hostOf(t->url), t->url, {}, "square-top-down-linear", id});
            seen.insert(t->url);
        }
        if (!isPrivate)
            for (const Visit& v : history.recent(12)) {
                if (out.size() >= 9 || seen.count(v.url))
                    continue;
                seen.insert(v.url);
                out.push_back({"history", v.title.empty() ? hostOf(v.url) : v.title, hostOf(v.url), v.url, {}, "history-linear", 0});
            }
        return out;
    }
    const bool address = looksLikeAddress(text);
    const std::string search = configuredSearch();
    if (address) {
        const std::string url = urlForInput(text, search);
        out.push_back({"go", url, "Open", url, {}, "global-linear", 0});
        seen.insert(url);
    }
    std::string searchUrl = search;
    if (const size_t at = searchUrl.find("%s"); at != std::string::npos)
        searchUrl.replace(at, 2, percentEncode(text));
    out.push_back({"search", text, "Search the web", searchUrl, {}, "magnifer-linear", 0});
    if (ai && !isPrivate)
        out.push_back({"ask", text, address ? "Ask about this" : "Ask Hi-Fi", {}, {}, "magic-stick-3-linear", 0});
    // Open tabs, in every space this window shows.
    size_t tabs = 0;
    for (const Tab& t : session.tabs()) {
        if (t.archived || tabs >= 5)
            continue;
        if (!matches(t.title, needle) && !matches(t.url, needle))
            continue;
        const Space* sp = session.space(t.space);
        if (sp && sp->owner == "agent" && sp->locked)
            continue;
        std::string where = "Switch to tab";
        if (t.space != space && sp)
            where += " in " + sp->name;
        out.push_back({"tab", tabTitle(t), where + " · " + hostOf(t.url), t.url, {}, "square-top-down-linear", t.id});
        seen.insert(t.url);
        ++tabs;
    }
    if (!isPrivate) {
        size_t marks = 0;
        for (const Bookmark& b : bookmarks.list()) {
            if (marks >= 4 || seen.count(b.url))
                continue;
            if (!matches(b.title, needle) && !matches(b.url, needle))
                continue;
            out.push_back({"bookmark", b.title.empty() ? hostOf(b.url) : b.title, "Bookmark · " + hostOf(b.url), b.url, {}, "bookmark-linear", 0});
            seen.insert(b.url);
            ++marks;
        }
        for (const Visit& v : history.search(text, 12)) {
            if (out.size() >= 16 || seen.count(v.url))
                continue;
            seen.insert(v.url);
            out.push_back({"history", v.title.empty() ? hostOf(v.url) : v.title, hostOf(v.url), v.url, {}, "history-linear", 0});
        }
    }
    for (const auto& [url, label] : pageList()) {
        if (isPrivate && url != "hifi://newtab" && url != "hifi://settings")
            continue;
        if (matches(label, needle) || matches(url, needle))
            out.push_back({"page", label, url, url, {}, "widget-linear", 0});
    }
    size_t actions = 0;
    for (const ActionInfo& a : shortcutActions()) {
        if (actions >= 4)
            break;
        if (matches(a.label, needle) || matches(a.id, needle)) {
            out.push_back({"action", a.label, "Action", {}, a.id, "command-linear", 0});
            ++actions;
        }
    }
    if (out.size() > 18)
        out.resize(18);
    return out;
}

void CommandBar::open(bool newTab, const std::string& text)
{
    m_newTab = newTab;
    m_promptTitle.clear();
    m_promptDone = nullptr;
    m_field->setPlaceholder(newTab ? "Search, ask, or enter an address — opens a new tab" : "Search, ask, or enter an address");
    std::string start = text;
    if (start.empty() && !newTab)
        if (WebArea* web = m_browser->currentPage()) {
            const std::string url = web->url();
            if (url.rfind("hifi://newtab", 0) != 0 && url != "about:blank")
                start = url;
        }
    setVisible(true);
    m_field->setText(start);
    m_field->selectAll();
    m_field->setFocus();
    update();
    requestLayout();
}

void CommandBar::prompt(const std::string& title, const std::string& value, std::function<void(const std::string&)> done)
{
    m_promptTitle = title;
    m_promptDone = std::move(done);
    m_field->setPlaceholder(title);
    setVisible(true);
    m_field->setText(value);
    m_field->selectAll();
    m_field->setFocus();
    update();
    requestLayout();
}

void CommandBar::close()
{
    setVisible(false);
    m_promptDone = nullptr;
    m_promptTitle.clear();
    if (WebArea* web = m_browser->currentPage())
        web->setFocus();
}

void CommandBar::update()
{
    if (!m_promptTitle.empty()) {
        m_results = {{"prompt", m_promptTitle, "Enter to save, Esc to cancel", {}, {}, "pen-linear", 0}};
    } else {
        const App& app = App::get();
        m_results = results(m_field->text(), m_browser->session(), m_browser->currentSpace(), app.history, app.bookmarks,
                            app.aiOn(), m_browser->isPrivate(), m_browser->current());
    }
    m_selected = 0;
    // With nothing typed, Enter on an empty bar picks nothing until an arrow key is pressed.
    requestLayout();
    requestPaint();
}

bool CommandBar::key(const ui::KeyEvent& e)
{
    switch (e.key) {
    case ui::key::Escape:
        close();
        return true;
    case ui::key::Down:
    case ui::key::Tab:
        if (!m_results.empty()) {
            const bool back = e.key == ui::key::Tab && (e.modifiers & ui::ShiftModifier);
            m_selected = back ? (m_selected + m_results.size() - 1) % m_results.size() : (m_selected + 1) % m_results.size();
            requestPaint();
        }
        return true;
    case ui::key::Up:
        if (!m_results.empty()) {
            m_selected = (m_selected + m_results.size() - 1) % m_results.size();
            requestPaint();
        }
        return true;
    case ui::key::Return:
    case ui::key::KeypadEnter:
        accept(m_selected, (e.modifiers & ui::AltModifier) || (e.modifiers & ui::ControlModifier));
        return true;
    default:
        return false;
    }
}

void CommandBar::accept(size_t index, bool alternate)
{
    const std::string text = trim(m_field->text());
    if (m_promptDone) {
        auto done = std::move(m_promptDone);
        close();
        done(text);
        return;
    }
    if (index >= m_results.size()) {
        if (text.empty())
            return close();
        const bool newTab = m_newTab;
        close();
        m_browser->navigate(text, newTab);
        return;
    }
    const Result r = m_results[index];
    const bool newTab = m_newTab || alternate;
    close();
    if (r.kind == "tab") {
        if (const Tab* t = m_browser->session().tab(r.tab); t && t->space != m_browser->currentSpace())
            m_browser->showSpace(t->space);
        m_browser->activate(r.tab);
    } else if (r.kind == "ask") {
        m_browser->ask(r.title, !m_newTab);
    } else if (r.kind == "action") {
        m_browser->runAction(r.action);
    } else if (!r.url.empty()) {
        if (newTab)
            m_browser->openTab(r.url);
        else
            m_browser->navigate(r.url, false);
    }
}

ui::RectF CommandBar::card() const
{
    const ui::RectF r = localRect();
    const double w = std::min(660.0, r.width - 48);
    const double rows = double(std::min<size_t>(m_results.size(), 9));
    const double h = 60 + (rows > 0 ? rows * 44 + 12 : 0);
    return {(r.width - w) / 2, std::max(24.0, r.height * 0.16), w, h};
}

void CommandBar::layout()
{
    const ui::RectF c = card();
    m_field->setGeometry({c.x + 48, c.y + 8, c.width - 64, 44});
}

int CommandBar::rowAt(ui::PointF p) const
{
    const ui::RectF c = card();
    const double top = c.y + 66;
    if (p.x < c.x || p.x > c.x + c.width || p.y < top)
        return -1;
    const int i = int((p.y - top) / 44);
    return i >= 0 && size_t(i) < std::min<size_t>(m_results.size(), 9) ? i : -1;
}

void CommandBar::paint(ui::Painter& p)
{
    const draw::Palette& pal = draw::current();
    p.fillRect(localRect(), pal.shadow.withAlpha(pal.dark ? 0.35 : 0.12));
    const ui::RectF c = card();
    cardBackground(p, c);
    draw::icon(p, m_promptTitle.empty() ? "magnifer-linear" : "pen-linear", {c.x + 18, c.y + 20, 20, 20}, pal.sub);
    if (!m_results.empty())
        p.fillRect({c.x + 12, c.y + 60, c.width - 24, 1}, pal.line);
    double y = c.y + 66;
    for (size_t i = 0; i < m_results.size() && i < 9; ++i) {
        const Result& r = m_results[i];
        const ui::RectF row {c.x + 8, y, c.width - 16, 42};
        if (i == m_selected)
            p.fillRoundedRect(row, 9, pal.accent.withAlpha(pal.dark ? 0.32 : 0.16));
        else if (int(i) == m_hover)
            p.fillRoundedRect(row, 9, pal.hover);
        if (r.kind == "tab" || r.kind == "history" || r.kind == "bookmark" || r.kind == "go")
            draw::siteBadge(p, r.url, {row.x + 10, row.y + 11, 20, 20}, 5);
        else
            draw::icon(p, r.icon, {row.x + 12, row.y + 12, 18, 18}, r.kind == "ask" ? pal.accent : pal.sub);
        std::string title = r.title;
        if (r.kind == "search")
            title = "Search for “" + r.title + "”";
        else if (r.kind == "ask")
            title = "Ask “" + r.title + "”";
        const double detailW = std::min(220.0, draw::textWidth(r.detail, pal.font - 1, 500) + 8);
        draw::text(p, title, {row.x + 42, row.y, row.width - 56 - detailW, row.height}, pal.font + 1, 550, pal.text);
        draw::text(p, r.detail, {row.x + row.width - detailW - 10, row.y, detailW, row.height}, pal.font - 1, 500, pal.sub,
                   Align::Right);
        y += 44;
    }
}

void CommandBar::pointerPress(const ui::PointerEvent& event)
{
    const int i = rowAt(event.position);
    if (i >= 0) {
        accept(size_t(i), event.modifiers & ui::ControlModifier);
        return;
    }
    const ui::RectF c = card();
    if (event.position.x < c.x || event.position.x > c.x + c.width || event.position.y < c.y || event.position.y > c.y + c.height)
        close();
}

void CommandBar::hoverMove(const ui::PointerEvent& event)
{
    const int i = rowAt(event.position);
    if (i != m_hover) {
        m_hover = i;
        requestPaint();
    }
}

// ============================================================================================
// Switcher

Switcher::Switcher(Browser* browser)
    : m_browser(browser)
{
    setVisible(false);
    setTracksHover(true);
}

void Switcher::open(bool backwards)
{
    m_tabs = m_browser->session().recentlyUsed(m_browser->currentSpace());
    if (m_tabs.size() < 2) {
        m_tabs.clear();
        return;
    }
    if (m_tabs.size() > 12)
        m_tabs.resize(12);
    m_index = backwards ? m_tabs.size() - 1 : 1;
    setVisible(true);
    setFocus();
    requestPaint();
}

void Switcher::step(bool backwards)
{
    if (m_tabs.empty())
        return;
    m_index = backwards ? (m_index + m_tabs.size() - 1) % m_tabs.size() : (m_index + 1) % m_tabs.size();
    requestPaint();
}

void Switcher::commit()
{
    if (!isVisible())
        return;
    setVisible(false);
    if (m_index < m_tabs.size())
        m_browser->activate(m_tabs[m_index]);
    m_tabs.clear();
}

void Switcher::cancel()
{
    setVisible(false);
    m_tabs.clear();
    if (WebArea* web = m_browser->currentPage())
        web->setFocus();
}

std::vector<ui::RectF> Switcher::cells() const
{
    std::vector<ui::RectF> out;
    const ui::RectF r = localRect();
    const double w = 196, h = 150, gap = 14;
    const size_t perRow = std::max<size_t>(1, size_t((r.width - 80 + gap) / (w + gap)));
    const size_t n = m_tabs.size();
    const size_t rows = (n + perRow - 1) / perRow;
    const double totalH = double(rows) * (h + gap) - gap + 40;
    for (size_t i = 0; i < n; ++i) {
        const size_t row = i / perRow, col = i % perRow;
        const size_t inRow = std::min(perRow, n - row * perRow);
        const double rowW = double(inRow) * (w + gap) - gap;
        out.push_back({(r.width - rowW) / 2 + double(col) * (w + gap), (r.height - totalH) / 2 + 20 + double(row) * (h + gap), w, h});
    }
    return out;
}

void Switcher::paint(ui::Painter& p)
{
    const draw::Palette& pal = draw::current();
    const auto c = cells();
    if (c.empty())
        return;
    double x0 = c.front().x, y0 = c.front().y, x1 = 0, y1 = 0;
    for (const ui::RectF& r : c) {
        x0 = std::min(x0, r.x), y0 = std::min(y0, r.y);
        x1 = std::max(x1, r.x + r.width), y1 = std::max(y1, r.y + r.height);
    }
    const ui::RectF panel {x0 - 18, y0 - 18, x1 - x0 + 36, y1 - y0 + 36};
    p.fillRect(localRect(), pal.shadow.withAlpha(0.18));
    cardBackground(p, panel);
    const Session& s = m_browser->session();
    for (size_t i = 0; i < c.size(); ++i) {
        const ui::RectF& r = c[i];
        const Tab* t = s.tab(m_tabs[i]);
        if (!t)
            continue;
        if (i == m_index)
            p.fillRoundedRect({r.x - 6, r.y - 6, r.width + 12, r.height + 12}, 12, pal.accent.withAlpha(0.28));
        const ui::RectF pic {r.x, r.y, r.width, r.height - 30};
        WebArea* web = m_browser->pageFor(t->id);
        p.save();
        p.clipRoundedRect(pic, 9);
        p.fillRect(pic, pal.window);
        if (web && !web->picture().isNull()) {
            const ui::Image& img = web->picture();
            const double scale = std::max(pic.width / img.width(), pic.height / img.height());
            p.drawImage(img, {pic.x, pic.y, img.width() * scale, img.height() * scale});
        } else {
            draw::siteBadge(p, t->url, {pic.x + pic.width / 2 - 20, pic.y + pic.height / 2 - 20, 40, 40}, 10);
        }
        p.restore();
        p.strokeRoundedRect(pic, 9, pal.line, 1);
        draw::siteBadge(p, t->url, {r.x + 2, r.y + r.height - 23, 16, 16}, 4);
        draw::text(p, t->title.empty() ? hostOf(t->url) : t->title, {r.x + 24, r.y + r.height - 28, r.width - 26, 26}, pal.font - 1,
                   i == m_index ? 650 : 500, pal.text);
    }
}

void Switcher::pointerPress(const ui::PointerEvent& event)
{
    const auto c = cells();
    for (size_t i = 0; i < c.size(); ++i)
        if (c[i].contains(event.position)) {
            m_index = i;
            commit();
            return;
        }
    cancel();
}

void Switcher::hoverMove(const ui::PointerEvent& event)
{
    const auto c = cells();
    for (size_t i = 0; i < c.size(); ++i)
        if (c[i].contains(event.position) && i != m_index) {
            m_index = i;
            requestPaint();
        }
}

bool Switcher::keyPress(const ui::KeyEvent& event)
{
    switch (event.key) {
    case ui::key::Tab:
        step(event.modifiers & ui::ShiftModifier);
        return true;
    case ui::key::Right:
    case ui::key::Down:
        step(false);
        return true;
    case ui::key::Left:
    case ui::key::Up:
        step(true);
        return true;
    case ui::key::Return:
    case ui::key::KeypadEnter:
        commit();
        return true;
    case ui::key::Escape:
        cancel();
        return true;
    case ui::key::PageDown:
        step(false);
        return true;
    case ui::key::PageUp:
        step(true);
        return true;
    default:
        return true;
    }
}

bool Switcher::keyRelease(const ui::KeyEvent& event)
{
    // Control_L, Control_R: the switch happens when Ctrl is let go.
    if (event.key == 0xffe3 || event.key == 0xffe4) {
        commit();
        return true;
    }
    return false;
}

// ============================================================================================
// CardStack

CardStack::CardStack(Browser* browser)
    : m_browser(browser)
{
    setTracksHover(true);
    setVisible(false);
}

void CardStack::addPermission(WebArea* web, const WebArea::Permission& perm)
{
    Card c;
    c.key = m_next++;
    c.kind = "permission";
    c.web = web;
    c.origin = perm.origin;
    std::string host = hostOf(perm.origin);
    c.title = host + " wants to use your " + perm.kind;
    if (perm.kind == "notifications")
        c.title = host + " wants to show notifications";
    else if (perm.kind == "screen")
        c.title = host + " wants to see your screen";
    c.icon = perm.kind == "location"        ? "map-point-linear"
             : perm.kind == "notifications" ? "bell-linear"
             : perm.kind == "screen"        ? "monitor-linear"
             : perm.kind == "microphone"    ? "microphone-linear"
                                            : "camera-linear";
    c.detail = "Only for this site. You can change it later in Settings.";
    c.answer = [answer = perm.answer](bool allow, const std::string&) { answer(allow); };
    c.buttons = {{"Don't allow", "deny"}, {"Allow", "allow", true}};
    m_cards.push_back(std::move(c));
    setVisible(true);
    requestLayout();
    requestPaint();
}

void CardStack::addDialog(WebArea* web, const WebArea::Dialog& d)
{
    Card c;
    c.key = m_next++;
    c.kind = "dialog";
    c.web = web;
    c.origin = d.origin;
    c.title = hostOf(d.origin).empty() ? "This page says" : hostOf(d.origin) + " says";
    c.detail = d.message;
    c.icon = "chat-round-line-linear";
    c.answer = d.answer;
    if (d.kind == "alert") {
        c.buttons = {{"OK", "ok", true}};
    } else if (d.kind == "leave") {
        c.title = "Leave this page?";
        c.detail = d.message.empty() ? "Changes you made may not be saved." : d.message;
        c.buttons = {{"Stay", "cancel"}, {"Leave", "ok", true, true}};
    } else {
        c.buttons = {{"Cancel", "cancel"}, {"OK", "ok", true}};
    }
    if (d.kind == "prompt") {
        KeyField* f = addChild<KeyField>();
        f->setText(d.value);
        const uint64_t key = c.key;
        f->onAccepted = [this, key] {
            for (size_t i = 0; i < m_cards.size(); ++i)
                if (m_cards[i].key == key)
                    return finish(i, "ok");
        };
        c.fields.push_back({"", f});
    }
    m_cards.push_back(std::move(c));
    setVisible(true);
    requestLayout();
    requestPaint();
    if (!m_cards.back().fields.empty())
        m_cards.back().fields.front().second->setFocus();
}

void CardStack::addReview(const std::shared_ptr<PendingReview>& r)
{
    Card c;
    c.key = m_next++;
    c.kind = "review";
    c.review = r;
    c.title = r->review.title;
    c.detail = r->review.detail;
    const std::string kind = r->review.kind;
    c.icon = kind == "payment"    ? "card-linear"
             : kind == "deletion" ? "trash-bin-trash-linear"
             : kind == "message"  ? "letter-linear"
             : kind == "unclear"  ? "cursor-linear"
                                  : "shield-check-linear";
    const AgentSpace* agent = nullptr;
    if (auto it = App::get().agents.find(r->space); it != App::get().agents.end())
        agent = &it->second;
    c.origin = (agent ? agent->name : std::string("An agent")) + " · step " + (agent ? std::to_string(agent->step) : std::string("?"));
    for (const ReviewValue& v : r->review.values) {
        if (v.editable) {
            KeyField* f = addChild<KeyField>();
            f->setText(v.value);
            c.fields.push_back({v.label, f});
        } else {
            c.values.push_back({v.label, v.value});
        }
    }
    c.important = r->review.important;
    c.keep.assign(c.important.size(), false);
    if (!r->picture.empty())
        c.picture = ui::Image::fromFile(r->picture);
    std::string yes = "Allow";
    if (kind == "payment")
        yes = "Pay";
    else if (kind == "deletion")
        yes = r->review.count > 0 ? "Delete " + std::to_string(r->review.count) : "Delete";
    else if (kind == "message")
        yes = "Send";
    else if (kind == "submit")
        yes = "Submit";
    else if (kind == "unclear")
        yes = "Click it";
    c.buttons = {{"Deny", "deny"}, {"Take over", "takeover"}, {yes, "allow", true, kind == "deletion"}};
    m_cards.push_back(std::move(c));
    setVisible(true);
    requestLayout();
    requestPaint();
}

void CardStack::removeReview(uint64_t id)
{
    for (size_t i = 0; i < m_cards.size(); ++i)
        if (m_cards[i].review && m_cards[i].review->id == id) {
            for (auto& [label, f] : m_cards[i].fields)
                takeChild(f);
            m_cards.erase(m_cards.begin() + long(i));
            break;
        }
    setVisible(!m_cards.empty());
    requestLayout();
    requestPaint();
}

void CardStack::dropPage(WebArea* web)
{
    for (size_t i = m_cards.size(); i-- > 0;)
        if (m_cards[i].web == web) {
            if (m_cards[i].answer)
                m_cards[i].answer(false, {});
            for (auto& [label, f] : m_cards[i].fields)
                takeChild(f);
            m_cards.erase(m_cards.begin() + long(i));
        }
    setVisible(!m_cards.empty());
    requestLayout();
}

void CardStack::finish(size_t index, const std::string& id)
{
    if (index >= m_cards.size())
        return;
    Card c = std::move(m_cards[index]);
    m_cards.erase(m_cards.begin() + long(index));
    if (c.kind == "review") {
        std::map<std::string, std::string> values;
        for (const auto& [label, value] : c.values)
            values[label] = value;
        for (const auto& [label, f] : c.fields)
            values[label] = f->text();
        std::string kept;
        for (size_t i = 0; i < c.important.size(); ++i)
            if (c.keep[i])
                kept += c.important[i] + "\n";
        if (!kept.empty())
            values["keep"] = kept;
        const uint64_t rid = c.review->id;
        if (id == "takeover") {
            App::get().setAgentState(c.review->space, "user");
            App::get().answerReview(rid, false, values);
        } else {
            App::get().answerReview(rid, id == "allow", values);
        }
    } else if (c.answer) {
        std::string value;
        if (!c.fields.empty())
            value = c.fields.front().second->text();
        c.answer(id == "allow" || id == "ok", value);
    }
    for (auto& [label, f] : c.fields)
        takeChild(f);
    setVisible(!m_cards.empty());
    requestLayout();
    requestPaint();
    if (m_cards.empty())
        if (WebArea* web = m_browser->currentPage())
            web->setFocus();
}

void CardStack::measure(Card& c, double width)
{
    const draw::Palette& pal = draw::current();
    double h = 16 + 22 + 18;  // title and origin
    h += double(wrap(c.detail, width - 32, pal.font, 400, 8).size()) * (pal.font + 6) + (c.detail.empty() ? 0 : 6);
    h += double(c.values.size()) * 26;
    h += double(c.fields.size()) * (c.fields.size() == 1 && c.fields.front().first.empty() ? 40 : 56);
    if (!c.important.empty())
        h += 24 + double(c.important.size()) * 26;
    if (!c.picture.isNull()) {
        const double pw = width - 32;
        h += std::min(200.0, pw * c.picture.height() / std::max(1, c.picture.width())) + 10;
    }
    h += 14 + 34 + 14;  // the buttons
    c.height = h;
}

double CardStack::stackHeight() const
{
    double h = 0;
    for (const Card& c : m_cards)
        h += c.height + 10;
    return h;
}

void CardStack::layout()
{
    const draw::Palette& pal = draw::current();
    const double width = localRect().width;
    double y = 0;
    for (Card& c : m_cards) {
        measure(c, width);
        c.rect = {0, y, width, c.height};
        // Fields and buttons take their places.
        double fy = y + 56 + double(wrap(c.detail, width - 32, pal.font, 400, 8).size()) * (pal.font + 6) +
                    (c.detail.empty() ? 0 : 6) + double(c.values.size()) * 26;
        for (auto& [label, f] : c.fields) {
            if (!label.empty())
                fy += 18;
            f->setGeometry({16, fy, width - 32, 32});
            fy += label.empty() ? 40 : 38;
        }
        double bx = width - 16;
        const double by = y + c.height - 14 - 34;
        for (size_t i = c.buttons.size(); i-- > 0;) {
            Button& b = c.buttons[i];
            const double bw = std::max(76.0, draw::textWidth(b.label, pal.font, 600) + 28);
            b.rect = {bx - bw, by, bw, 34};
            bx -= bw + 8;
        }
        y += c.height + 10;
    }
}

void CardStack::paint(ui::Painter& p)
{
    const draw::Palette& pal = draw::current();
    for (const Card& c : m_cards) {
        const ui::RectF r = c.rect;
        cardBackground(p, r);
        const ui::Color iconColor = c.kind == "review" && c.review && c.review->review.kind == "deletion" ? pal.danger : pal.accent;
        p.fillRoundedRect({r.x + 16, r.y + 16, 32, 32}, 9, iconColor.withAlpha(0.14));
        draw::icon(p, c.icon, {r.x + 23, r.y + 23, 18, 18}, iconColor);
        draw::text(p, c.title, {r.x + 58, r.y + 12, r.width - 72, 22}, pal.font + 1, 650, pal.text);
        draw::text(p, c.origin, {r.x + 58, r.y + 32, r.width - 72, 18}, pal.font - 2, 500, pal.sub);
        double y = r.y + 56;
        for (const std::string& line : wrap(c.detail, r.width - 32, pal.font, 400, 8)) {
            draw::text(p, line, {r.x + 16, y, r.width - 32, pal.font + 6}, pal.font, 400, pal.text);
            y += pal.font + 6;
        }
        if (!c.detail.empty())
            y += 6;
        for (const auto& [label, value] : c.values) {
            draw::text(p, label, {r.x + 16, y, 120, 24}, pal.font - 1, 500, pal.sub);
            draw::text(p, value, {r.x + 140, y, r.width - 156, 24}, pal.font, 650, pal.text, Align::Right);
            y += 26;
        }
        for (const auto& [label, f] : c.fields) {
            if (!label.empty()) {
                draw::text(p, label + " — you can change it", {r.x + 16, y, r.width - 32, 18}, pal.font - 2, 500, pal.sub);
                y += 18;
            }
            p.fillRoundedRect({r.x + 12, y - 2, r.width - 24, 36}, 8, pal.hover);
            y += label.empty() ? 40 : 38;
        }
        if (!c.important.empty()) {
            draw::text(p, "Set aside — not deleted unless you tick them:", {r.x + 16, y, r.width - 32, 22}, pal.font - 1, 600,
                       pal.danger);
            y += 24;
            for (size_t i = 0; i < c.important.size(); ++i) {
                const ui::RectF box {r.x + 18, y + 5, 16, 16};
                p.fillRoundedRect(box, 4, c.keep[i] ? pal.danger : pal.hover);
                if (c.keep[i])
                    draw::icon(p, "check-read-linear", {box.x + 2, box.y + 2, 12, 12}, pal.accentText);
                draw::text(p, c.important[i], {r.x + 42, y, r.width - 58, 26}, pal.font - 1, 500, pal.text);
                y += 26;
            }
        }
        if (!c.picture.isNull()) {
            const double pw = r.width - 32;
            const double ph = std::min(200.0, pw * c.picture.height() / std::max(1, c.picture.width()));
            const double scale = std::min(pw / c.picture.width(), ph / c.picture.height());
            const double iw = c.picture.width() * scale, ih = c.picture.height() * scale;
            const ui::RectF pic {r.x + 16 + (pw - iw) / 2, y + 4, iw, ih};
            p.save();
            p.clipRoundedRect(pic, 8);
            p.drawImage(c.picture, pic);
            p.restore();
            p.strokeRoundedRect(pic, 8, pal.line, 1);
        }
        for (const Button& b : c.buttons)
            button(p, b.rect, b.label, b.primary, b.danger, m_hoverCard == c.key && m_hoverButton == b.id);
    }
}

void CardStack::pointerPress(const ui::PointerEvent& event)
{
    const draw::Palette& pal = draw::current();
    for (size_t i = 0; i < m_cards.size(); ++i) {
        Card& c = m_cards[i];
        if (!c.rect.contains(event.position))
            continue;
        for (const Button& b : c.buttons)
            if (b.rect.contains(event.position))
                return finish(i, b.id);
        if (!c.important.empty()) {
            double y = c.rect.y + 56 + double(wrap(c.detail, c.rect.width - 32, pal.font, 400, 8).size()) * (pal.font + 6) +
                       (c.detail.empty() ? 0 : 6) + double(c.values.size()) * 26;
            for (const auto& [label, f] : c.fields)
                y += label.empty() ? 40 : 56;
            y += 24;
            for (size_t k = 0; k < c.important.size(); ++k, y += 26)
                if (event.position.y >= y && event.position.y < y + 26) {
                    c.keep[k] = !c.keep[k];
                    requestPaint();
                    return;
                }
        }
        return;
    }
}

void CardStack::hoverMove(const ui::PointerEvent& event)
{
    std::string button;
    uint64_t card = 0;
    for (const Card& c : m_cards)
        for (const Button& b : c.buttons)
            if (b.rect.contains(event.position)) {
                button = b.id;
                card = c.key;
            }
    if (button != m_hoverButton || card != m_hoverCard) {
        m_hoverButton = button;
        m_hoverCard = card;
        setCursorShape(button.empty() ? ui::CursorShape::Default : ui::CursorShape::Pointer);
        requestPaint();
    }
}

void CardStack::pointerLeave()
{
    m_hoverButton.clear();
    m_hoverCard = 0;
    requestPaint();
}

// ============================================================================================
// FindBar

FindBar::FindBar(Browser* browser)
    : m_browser(browser)
    , m_field(addChild<KeyField>())
{
    setVisible(false);
    m_field->setFrameVisible(false);
    m_field->setPlaceholder("Find on page");
    m_field->onTextChanged = [this] {
        if (WebArea* web = m_browser->currentPage())
            web->find(m_field->text());
    };
    m_field->onKey = [this](const ui::KeyEvent& e) {
        if (e.key == ui::key::Escape) {
            close();
            return true;
        }
        if (e.key == ui::key::Return || e.key == ui::key::KeypadEnter) {
            next(e.modifiers & ui::ShiftModifier);
            return true;
        }
        return false;
    };
}

void FindBar::open()
{
    setVisible(true);
    m_field->selectAll();
    m_field->setFocus();
    if (!m_field->text().empty())
        if (WebArea* web = m_browser->currentPage())
            web->find(m_field->text());
}

void FindBar::close()
{
    setVisible(false);
    if (WebArea* web = m_browser->currentPage()) {
        web->find({});
        web->setFocus();
    }
}

void FindBar::next(bool backwards)
{
    if (!isVisible())
        return open();
    if (WebArea* web = m_browser->currentPage())
        web->find(m_field->text(), backwards);
}

void FindBar::layout()
{
    const ui::RectF r = localRect();
    m_field->setGeometry({34, 6, r.width - 34 - 92, r.height - 12});
}

void FindBar::paint(ui::Painter& p)
{
    const draw::Palette& pal = draw::current();
    const ui::RectF r = localRect();
    cardBackground(p, r);
    draw::icon(p, "magnifer-linear", {r.x + 12, r.y + (r.height - 16) / 2, 16, 16}, pal.sub);
    const double bx = r.width - 88;
    draw::icon(p, "alt-arrow-up-linear", {bx + 6, r.y + (r.height - 16) / 2, 16, 16}, pal.text);
    draw::icon(p, "alt-arrow-down-linear", {bx + 34, r.y + (r.height - 16) / 2, 16, 16}, pal.text);
    draw::icon(p, "close-circle-linear", {bx + 62, r.y + (r.height - 16) / 2, 16, 16}, pal.sub);
}

void FindBar::pointerPress(const ui::PointerEvent& event)
{
    const double bx = localRect().width - 88;
    if (event.position.x >= bx && event.position.x < bx + 28)
        next(true);
    else if (event.position.x >= bx + 28 && event.position.x < bx + 56)
        next(false);
    else if (event.position.x >= bx + 56)
        close();
}

// ============================================================================================
// Overlay

Overlay::Overlay(Browser* browser)
    : m_browser(browser)
{
}

Overlay::~Overlay()
{
    if (m_toastTimer >= 0)
        base::EventLoop::current()->stopTimer(m_toastTimer);
}

void Overlay::preview(int64_t tab, double y)
{
    if (tab == m_previewTab && std::abs(y - m_previewY) < 1)
        return;
    m_previewTab = tab;
    m_previewY = y;
    requestPaint();
}

void Overlay::link(const std::string& url)
{
    if (url == m_link)
        return;
    m_link = url;
    requestPaint();
}

void Overlay::toast(const std::string& text)
{
    m_toast = text;
    if (m_toastTimer >= 0)
        base::EventLoop::current()->stopTimer(m_toastTimer);
    m_toastTimer = base::EventLoop::current()->startTimer(std::chrono::milliseconds(2600), false, [this] {
        m_toastTimer = -1;
        m_toast.clear();
        requestPaint();
    });
    requestPaint();
}

void Overlay::paint(ui::Painter& p)
{
    const draw::Palette& pal = draw::current();
    const ui::RectF r = localRect();
    if (m_previewTab) {
        if (const Tab* t = m_browser->session().tab(m_previewTab)) {
            const double w = 300;
            WebArea* web = m_browser->pageFor(m_previewTab);
            const bool pic = web && !web->picture().isNull();
            const double h = pic ? 230 : 64;
            const ui::RectF card {10, std::clamp(m_previewY - 10, 8.0, std::max(8.0, r.height - h - 8)), w, h};
            cardBackground(p, card);
            if (pic) {
                const ui::Image& img = web->picture();
                const ui::RectF area {card.x + 8, card.y + 8, w - 16, h - 64};
                const double scale = std::max(area.width / img.width(), area.height / img.height());
                p.save();
                p.clipRoundedRect(area, 8);
                p.drawImage(img, {area.x, area.y, img.width() * scale, img.height() * scale});
                p.restore();
            }
            draw::siteBadge(p, t->url, {card.x + 12, card.y + h - 46, 18, 18}, 4);
            draw::text(p, t->title.empty() ? hostOf(t->url) : t->title, {card.x + 38, card.y + h - 52, w - 50, 22}, pal.font, 600,
                       pal.text);
            std::string sub = hostOf(t->url);
            if (!web || !web->isAwake())
                sub += " · asleep";
            draw::text(p, sub, {card.x + 38, card.y + h - 30, w - 50, 18}, pal.font - 2, 500, pal.sub);
        }
    }
    if (!m_link.empty()) {
        const double w = std::min(r.width * 0.6, draw::textWidth(m_link, pal.font - 1, 500) + 20);
        const ui::RectF pill {8, r.height - 34, w, 26};
        p.fillRoundedRect(pill, 8, pal.card);
        p.strokeRoundedRect(pill, 8, pal.line, 1);
        draw::text(p, m_link, {pill.x + 10, pill.y, pill.width - 20, pill.height}, pal.font - 1, 500, pal.sub);
    }
    if (!m_toast.empty()) {
        const double w = std::min(r.width - 40, draw::textWidth(m_toast, pal.font, 600) + 36);
        const ui::RectF pill {(r.width - w) / 2, r.height - 64, w, 36};
        p.drawShadow(pill, 18, 10, pal.shadow, {0, 4});
        p.fillRoundedRect(pill, 18, pal.dark ? ui::Color::rgb(0xf2f2f5) : ui::Color::rgb(0x1c1c1f));
        draw::text(p, m_toast, pill, pal.font, 600, pal.dark ? ui::Color::rgb(0x111114) : ui::Color::rgb(0xf5f5f7), Align::Center);
    }
}

// ============================================================================================
// TakeoverBar

TakeoverBar::TakeoverBar(Browser* browser)
    : m_browser(browser)
{
    setTracksHover(true);
    setVisible(false);
}

void TakeoverBar::setSpace(const std::string& space)
{
    m_space = space;
    setVisible(!space.empty());
    requestPaint();
}

std::vector<TakeoverBar::Hit> TakeoverBar::buttons() const
{
    const ui::RectF r = localRect();
    std::vector<Hit> out;
    const auto it = App::get().agents.find(m_space);
    const bool user = it != App::get().agents.end() && it->second.state == "user";
    double x = r.width - 10;
    for (const char* id : {"stop", user ? "handback" : "takeover", "activity"}) {
        const double w = std::string(id) == "activity" ? 34 : std::string(id) == "stop" ? 70 : 104;
        out.push_back({id, {x - w, 6, w, r.height - 12}});
        x -= w + 8;
    }
    return out;
}

void TakeoverBar::paint(ui::Painter& p)
{
    const draw::Palette& pal = draw::current();
    const ui::RectF r = localRect();
    const auto it = App::get().agents.find(m_space);
    if (it == App::get().agents.end())
        return;
    const AgentSpace& a = it->second;
    const Space* sp = m_browser->session().space(m_space);
    const ui::Color tint = draw::tint(sp ? sp->tint : "teal");
    p.fillRect(r, draw::mix(pal.window, tint, pal.dark ? 0.16 : 0.10));
    p.fillRect({0, r.height - 1, r.width, 1}, pal.line);
    const bool running = a.state == "running";
    p.fillEllipse({14, r.height / 2 - 5, 10, 10}, a.needsYou ? draw::tint("amber") : running ? tint : pal.sub);
    std::string head = a.name.empty() ? "Agent" : a.name;
    std::string state = a.state == "user" ? "You have control" : a.needsYou ? "Waiting for you" : a.state;
    if (!state.empty())
        state[0] = char(std::toupper(static_cast<unsigned char>(state[0])));
    if (a.steps > 0)
        state += " · step " + std::to_string(a.step) + " of " + std::to_string(a.steps);
    else if (a.step > 0)
        state += " · step " + std::to_string(a.step);
    const auto hits = buttons();
    const double right = hits.empty() ? r.width : hits.back().rect.x - 10;
    const double headW = std::min(160.0, draw::textWidth(head, pal.font, 700) + 4);
    draw::text(p, head, {32, 0, headW, r.height}, pal.font, 700, pal.text);
    const double stateW = std::min(220.0, draw::textWidth(state, pal.font - 1, 600) + 4);
    draw::text(p, state, {40 + headW, 0, stateW, r.height}, pal.font - 1, 600, a.needsYou ? draw::tint("amber") : tint);
    const std::string what = !a.lastAction.empty() ? a.lastAction : a.task;
    draw::text(p, what, {52 + headW + stateW, 0, std::max(0.0, right - 52 - headW - stateW), r.height}, pal.font - 1, 500, pal.sub);
    if (a.steps > 0)
        p.fillRect({0, r.height - 2, r.width * std::clamp(double(a.step) / a.steps, 0.0, 1.0), 2}, tint);
    for (const Hit& h : hits) {
        if (h.id == "activity") {
            if (m_hover == h.id)
                p.fillRoundedRect(h.rect, 7, pal.hover);
            draw::icon(p, "list-check-linear", {h.rect.x + 9, h.rect.y + (h.rect.height - 16) / 2, 16, 16}, pal.text);
            continue;
        }
        const bool primary = h.id != "stop";
        button(p, h.rect, h.id == "stop" ? "Stop" : h.id == "handback" ? "Hand back" : "Take over", primary, false, m_hover == h.id);
    }
}

void TakeoverBar::pointerPress(const ui::PointerEvent& event)
{
    for (const Hit& h : buttons())
        if (h.rect.contains(event.position)) {
            if (h.id == "takeover")
                App::get().setAgentState(m_space, "user");
            else if (h.id == "handback")
                App::get().setAgentState(m_space, "running");
            else if (h.id == "stop")
                App::get().setAgentState(m_space, "paused");
            else if (h.id == "activity")
                m_browser->openTab("hifi://agents?space=" + m_space, false);
            requestPaint();
            return;
        }
}

void TakeoverBar::hoverMove(const ui::PointerEvent& event)
{
    std::string id;
    for (const Hit& h : buttons())
        if (h.rect.contains(event.position))
            id = h.id;
    if (id != m_hover) {
        m_hover = id;
        setCursorShape(id.empty() ? ui::CursorShape::Default : ui::CursorShape::Pointer);
        requestPaint();
    }
}

} // namespace hifi
