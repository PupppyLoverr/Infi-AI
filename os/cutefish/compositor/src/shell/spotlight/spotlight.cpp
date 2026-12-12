// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/spotlight/spotlight.h"

#include <sys/stat.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>

#include "base/dbus.h"
#include "base/desktop_entry.h"
#include "base/logging.h"
#include "base/timer.h"
#include "shell/common/app_launcher.h"
#include "shell/common/applications.h"
#include "shell/common/file_theme_icon.h"
#include "shell/island/island_kit.h"
#include "shell/nexiloop/liquid_glass.h"
#include "shell/nexiloop/nexiloop_config.h"
#include "shell/shell_data.h"
#include "shell/shell_window.h"
#include "shell/spotlight/spotlight_calc.h"
#include "shell/spotlight/spotlight_data.h"
#include "shell/spotlight/spotlight_index.h"
#include "ui/animation.h"
#include "ui/event.h"
#include "ui/keys.h"
#include "ui/painter.h"
#include "ui/text_field.h"
#include "ui/theme.h"
#include "ui/view.h"
#include "wm/window.h"

namespace cutefish::shell {

namespace dbus = base::dbus;
namespace fs = std::filesystem;
namespace kit = island;
using spotlight::FileIndex;

static const base::LogCategory cfSpotlight("nexiloop.shell.spotlight");

// ---- The design ------------------------------------------------------------
// One surface, three parts, all squircles (continuous corners), never a pill or a circle:
//   [ field slab ............ ] [key][key][key][key]
//   [ results card: sections | preview ]
// The slab leads with a scope badge; the keys carry their label and a number; the card has a
// footer of key hints. Glass is the compositor's standard backdrop glass (one shared blur).
namespace {

constexpr double kPad = 28;       // room around the glass for its shadow
constexpr double kContentW = 804; // field + keys, and the card below
constexpr double kFieldH = 62;
constexpr double kKey = 62;
constexpr double kKeyGap = 10;
constexpr int kKeys = int(Spotlight::Filter::Ask);
constexpr double kGap = 12;
constexpr double kListW = 388;
constexpr double kRowH = 52;
constexpr double kHeaderH = 30;
constexpr double kListMaxH = 380;
constexpr double kListMinH = 132;
constexpr double kFooterH = 36;
constexpr double kCardPad = 8;
constexpr double kFieldR = 24;
constexpr double kKeyR = 22;
constexpr double kCardR = 28;
constexpr double kRowR = 17;
constexpr double kFieldW = kContentW - kKeys * kKey - kKeys * kKeyGap;

std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
    return s;
}

std::string homeDirectory()
{
    const char *h = getenv("HOME");
    return h && *h ? h : "/tmp";
}

std::string formatBytes(double bytes)
{
    const char *units[] = {"B", "KB", "MB", "GB", "TB"};
    int u = 0;
    while (bytes >= 1000 && u < 4) {
        bytes /= 1000;
        ++u;
    }
    char buf[32];
    std::snprintf(buf, sizeof buf, u == 0 ? "%.0f %s" : "%.1f %s", bytes, units[u]);
    return buf;
}

std::string formatTime(time_t t)
{
    char buf[48];
    std::tm tm {};
    localtime_r(&t, &tm);
    std::strftime(buf, sizeof buf, "%-d %b %Y, %H:%M", &tm);
    return buf;
}

std::string extensionOf(const std::string &name)
{
    const size_t dot = name.rfind('.');
    return dot == std::string::npos || dot == 0 ? std::string() : lower(name.substr(dot + 1));
}

std::string themeIconForFile(const std::string &name, bool directory)
{
    if (directory)
        return "folder";
    static const std::map<std::string, std::string> byExtension = {
            {"png", "image-x-generic"},  {"jpg", "image-x-generic"},   {"jpeg", "image-x-generic"},
            {"gif", "image-x-generic"},  {"webp", "image-x-generic"},  {"bmp", "image-x-generic"},
            {"svg", "image-x-generic"},  {"pdf", "application-pdf"},   {"zip", "package-x-generic"},
            {"gz", "package-x-generic"}, {"xz", "package-x-generic"},  {"tar", "package-x-generic"},
            {"deb", "package-x-generic"}, {"mp3", "audio-x-generic"},  {"flac", "audio-x-generic"},
            {"wav", "audio-x-generic"},  {"ogg", "audio-x-generic"},   {"mp4", "video-x-generic"},
            {"mkv", "video-x-generic"},  {"webm", "video-x-generic"},  {"mov", "video-x-generic"},
            {"doc", "x-office-document"}, {"docx", "x-office-document"}, {"odt", "x-office-document"},
            {"xls", "x-office-spreadsheet"}, {"xlsx", "x-office-spreadsheet"}, {"csv", "x-office-spreadsheet"},
            {"ppt", "x-office-presentation"}, {"pptx", "x-office-presentation"},
    };
    auto it = byExtension.find(extensionOf(name));
    return it == byExtension.end() ? "text-x-generic" : it->second;
}

bool isImageFile(const std::string &name)
{
    static const std::set<std::string> exts = {"png", "jpg", "jpeg", "gif", "webp", "bmp"};
    return exts.count(extensionOf(name)) > 0;
}

// Colours of the kinds, shared by the row chips and the preview.
ui::Color kindColor(int kind)
{
    switch (kind) {
    case 0: return ui::Color::rgb(0x30D158); // calc
    case 1: return ui::Color::rgb(0x0A84FF); // app
    case 2: return ui::Color::rgb(0x8E8E93); // setting
    case 3: return ui::Color::rgb(0x64B5F6); // file
    case 4: return ui::Color::rgb(0xBF5AF2); // action
    case 5: return ui::Color::rgb(0xFF9F0A); // clipboard
    default: return ui::Color::rgb(0x66E1C4); // ask / web
    }
}

enum Group { GCalc, GApps, GSettings, GFiles, GActions, GClipboard, GElsewhere, GCount };

int groupOf(Spotlight::Kind kind)
{
    switch (kind) {
    case Spotlight::Kind::Calc: return GCalc;
    case Spotlight::Kind::App: return GApps;
    case Spotlight::Kind::Setting: return GSettings;
    case Spotlight::Kind::File: return GFiles;
    case Spotlight::Kind::Action: return GActions;
    case Spotlight::Kind::Clipboard: return GClipboard;
    default: return GElsewhere;
    }
}

const char *groupTitle(int g)
{
    static const char *t[] = {"Calculator", "Applications", "Settings", "Files & Folders", "Actions", "Clipboard",
                              "Search elsewhere"};
    return t[g];
}


} // namespace

struct Spotlight::Preview {
    enum class Type { None, App, Image, Text, Folder, File, Action, Setting, Calc, Clipboard, Ask } type = Type::None;
    std::string title, kind, icon, imagePath, big;
    bool glyph = false;
    std::vector<std::pair<std::string, std::string>> meta;
    std::vector<std::string> lines;
};

using Preview = Spotlight::Preview;

// ---- Ranking ---------------------------------------------------------------

int Spotlight::match(const std::string &queryIn, const std::string &textIn)
{
    if (queryIn.empty())
        return 1;
    return FileIndex::rank(lower(queryIn), lower(textIn));
}

const std::vector<std::string> &Spotlight::filterNames()
{
    static const std::vector<std::string> names = {"All", "Apps", "Files", "Actions", "Clipboard", "Ask"};
    return names;
}

// ---- Views -----------------------------------------------------------------

class SpotlightField : public ui::TextField
{
public:
    explicit SpotlightField(Spotlight *spotlight)
        : m_spotlight(spotlight)
    {
    }

    bool keyPress(const ui::KeyEvent &event) override
    {
        const bool ctrl = event.modifiers & (ui::ControlModifier | ui::SuperModifier);
        const bool shift = event.modifiers & ui::ShiftModifier;
        switch (event.key) {
        case ui::key::Escape:
            m_spotlight->hide();
            return true;
        case ui::key::Down:
            m_spotlight->moveSelection(1);
            return true;
        case ui::key::Up:
            m_spotlight->moveSelection(-1);
            return true;
        case ui::key::PageDown:
            m_spotlight->moveSelection(5);
            return true;
        case ui::key::PageUp:
            m_spotlight->moveSelection(-5);
            return true;
        case ui::key::Tab:
            if (ctrl)
                m_spotlight->moveSection(shift ? -1 : 1);
            else
                m_spotlight->cycleFilter(shift ? -1 : 1);
            return true;
        case ui::key::Return:
        case ui::key::KeypadEnter:
            ctrl ? m_spotlight->reveal() : m_spotlight->activate();
            return true;
        case ui::key::BackSpace:
            if (text().empty() && m_spotlight->filter() != Spotlight::Filter::All) {
                m_spotlight->setFilter(Spotlight::Filter::All);
                return true;
            }
            break;
        default:
            break;
        }
        if (ctrl && event.key >= '1' && event.key <= '6') {
            m_spotlight->setFilter(Spotlight::Filter(event.key - '1'));
            return true;
        }
        return ui::TextField::keyPress(event);
    }

private:
    Spotlight *m_spotlight;
};

// The scrolling sections. Rows are painted here; app and file icons are theme icons, which are
// views, so they live here as clipped children that follow the rows.
class SpotlightList : public ui::View
{
public:
    struct Row {
        bool header = false;
        int result = -1;
        int group = 0;
        double y = 0, h = 0;
    };

    SpotlightList()
    {
        setClipsChildren(true);
        setChildClipRadius(kRowR);
    }

    void setRows(std::vector<Row> rows, double contentHeight)
    {
        m_rows = std::move(rows);
        m_contentHeight = contentHeight;
    }
    const std::vector<Row> &rows() const { return m_rows; }
    double contentHeight() const { return m_contentHeight; }
    double scroll() const { return m_scroll; }
    void setScroll(double s) { m_scroll = s; }
    double highlightY() const { return m_highlight; }
    void setHighlightY(double y) { m_highlight = y; }
    void setHover(int row) { m_hover = row; }
    int hover() const { return m_hover; }

    double rowTop(int result) const
    {
        for (const Row &r : m_rows)
            if (!r.header && r.result == result)
                return r.y;
        return 0;
    }
    int rowAt(double y) const
    {
        for (size_t i = 0; i < m_rows.size(); ++i)
            if (!m_rows[i].header && y >= m_rows[i].y && y < m_rows[i].y + m_rows[i].h)
                return m_rows[i].result;
        return -1;
    }

    // Assigns the icon views to the rows in sight.
    void placeIcons(const std::vector<Spotlight::Result> &results)
    {
        while (m_icons.size() < 12)
            m_icons.push_back(addChild<FileThemeIcon>(std::string(), 34));
        size_t slot = 0;
        const double h = localRect().height;
        for (const Row &r : m_rows) {
            if (r.header || r.y + r.h < m_scroll - 4 || r.y > m_scroll + h + 4)
                continue;
            const Spotlight::Result &res = results[size_t(r.result)];
            if (res.glyph || res.icon.empty() || slot >= m_icons.size())
                continue;
            FileThemeIcon *icon = m_icons[slot++];
            if (icon->iconName() != res.icon)
                icon->setIconName(res.icon);
            icon->setGeometry({kCardPad + 4, r.y - m_scroll + (r.h - 34) / 2, 34, 34});
            icon->setVisible(true);
        }
        for (; slot < m_icons.size(); ++slot)
            m_icons[slot]->setVisible(false);
    }

    std::function<void(int result)> onActivate;
    std::function<void(int result)> onHover;
    std::function<bool(double dy)> onScroll;
    std::function<void(ui::Painter &)> onPaint; // set by the owner

    bool acceptsPointer() const override { return true; }
    void pointerPress(const ui::PointerEvent &e) override
    {
        const int r = rowAt(e.position.y + m_scroll);
        if (r >= 0 && onActivate)
            onActivate(r);
    }
    void hoverMove(const ui::PointerEvent &e) override
    {
        const int r = rowAt(e.position.y + m_scroll);
        if (r != m_hover) {
            m_hover = r;
            requestPaint();
        }
    }
    void pointerLeave() override
    {
        m_hover = -1;
        requestPaint();
    }
    bool scroll(const ui::ScrollEvent &e) override { return onScroll && onScroll(e.deltaY); }

protected:
    void paint(ui::Painter &p) override
    {
        if (onPaint)
            onPaint(p);
    }

private:
    std::vector<Row> m_rows;
    double m_contentHeight = 0;
    double m_scroll = 0;
    double m_highlight = 0;
    int m_hover = -1;
    std::vector<FileThemeIcon *> m_icons;
};

class PaintView : public ui::View
{
public:
    std::function<void(ui::Painter &)> onPaint;

protected:
    void paint(ui::Painter &p) override
    {
        if (onPaint)
            onPaint(p);
    }
};

class SpotlightView : public ui::View
{
public:
    struct Geometry {
        ui::RectF field;
        ui::RectF keys[kKeys];
        bool card = false;
        ui::RectF cardRect, list, preview, footer;
        double width = 0, height = 0;
    };

    explicit SpotlightView(Spotlight *spotlight)
        : m_spotlight(spotlight)
    {
        m_panel = addChild<PaintView>();
        static_cast<PaintView *>(m_panel)->onPaint = [this](ui::Painter &p) { paintPanel(p); };
        m_field = m_panel->addChild<SpotlightField>(spotlight);
        m_field->setPlaceholder("Search apps, files, settings, math…");
        m_field->setFrameVisible(false);
        m_field->setFontSize(18);
        m_field->setTextMargins(0, 0);
        m_field->onTextChanged = [this] { m_spotlight->setQuery(m_field->text()); };
        m_list = m_panel->addChild<SpotlightList>();
        m_list->onActivate = [this](int r) { m_spotlight->activate(r); };
        m_list->onScroll = [this](double dy) {
            const double maxScroll = std::max(0.0, m_list->contentHeight() - m_list->localRect().height);
            setScrollTarget(std::clamp(m_scrollTarget + dy, 0.0, maxScroll), true);
            return true;
        };
        m_list->onPaint = [this](ui::Painter &p) { paintList(p); };
        m_previewIcon = m_panel->addChild<FileThemeIcon>(std::string(), 72);
        m_previewIcon->setVisible(false);

        m_openAnim = std::make_unique<ui::Animation>(window());
        m_openAnim->setDuration(std::chrono::milliseconds(170));
        m_openAnim->setEasing(ui::Animation::Easing::OutCubic);
        m_openAnim->onUpdate = [this](double v) { setOpenProgress(v); };
        m_moveAnim = std::make_unique<ui::Animation>(window());
        m_moveAnim->setDuration(std::chrono::milliseconds(120));
        m_moveAnim->setEasing(ui::Animation::Easing::OutCubic);
        m_moveAnim->onUpdate = [this](double v) {
            m_list->setHighlightY(m_hlFrom + (m_hlTo - m_hlFrom) * v);
            m_list->setScroll(m_scrollFrom + (m_scrollTo - m_scrollFrom) * v);
            m_list->placeIcons(m_spotlight->results());
            m_list->requestPaint();
        };
    }

    SpotlightField *field() const { return m_field; }

    // ---- state pushed by Spotlight

    void setPreview(Preview preview)
    {
        m_preview = std::move(preview);
        const bool themed = !m_preview.big.empty() && !m_preview.glyph;
        if (themed && m_preview.big != m_previewIcon->iconName())
            m_previewIcon->setIconName(m_preview.big);
        m_previewIconWanted = themed;
        layoutPreviewIcon();
        m_panel->requestPaint();
    }

    void refresh(bool resetScroll)
    {
        const auto &results = m_spotlight->results();
        std::vector<SpotlightList::Row> rows;
        double y = 0;
        int lastGroup = -1;
        for (size_t i = 0; i < results.size(); ++i) {
            const int g = groupOf(results[i].kind);
            if (g != lastGroup) {
                rows.push_back({true, int(i), g, y, kHeaderH});
                y += kHeaderH;
                lastGroup = g;
            }
            rows.push_back({false, int(i), g, y, kRowH});
            y += kRowH;
        }
        y += 4;
        m_list->setRows(std::move(rows), y);
        m_geo = computeGeometry();
        if (resetScroll) {
            m_scrollTarget = 0;
            m_list->setScroll(0);
        }
        moveHighlight(false);
        m_list->requestPaint();
        m_panel->requestPaint();
    }

    // Highlight and scroll to the selected result.
    void moveHighlight(bool animate)
    {
        const int sel = m_spotlight->selection();
        const auto &rows = m_list->rows();
        double top = 0;
        double headerAbove = 0;
        for (size_t i = 0; i < rows.size(); ++i) {
            if (!rows[i].header && rows[i].result == sel) {
                top = rows[i].y;
                if (i > 0 && rows[i - 1].header)
                    headerAbove = kHeaderH;
                break;
            }
        }
        const double viewH = m_geo.list.height;
        double target = m_list->scroll();
        if (top - headerAbove < target)
            target = top - headerAbove;
        else if (top + kRowH > target + viewH - 4)
            target = top + kRowH - viewH + 4;
        const double maxScroll = std::max(0.0, m_list->contentHeight() - viewH);
        target = std::clamp(target, 0.0, maxScroll);
        m_scrollTarget = target;
        if (!animate || !m_spotlight->isShown()) {
            m_moveAnim->stop();
            m_list->setHighlightY(top);
            m_list->setScroll(target);
            m_list->placeIcons(m_spotlight->results());
            m_list->requestPaint();
            return;
        }
        m_hlFrom = m_list->highlightY();
        m_hlTo = top;
        m_scrollFrom = m_list->scroll();
        m_scrollTo = target;
        m_moveAnim->stop();
        m_moveAnim->start();
    }

    void setScrollTarget(double target, bool animate)
    {
        m_scrollTarget = target;
        m_hlFrom = m_list->highlightY();
        m_hlTo = m_hlFrom;
        m_scrollFrom = m_list->scroll();
        m_scrollTo = target;
        if (!animate) {
            m_list->setScroll(target);
            m_list->placeIcons(m_spotlight->results());
            m_list->requestPaint();
            return;
        }
        m_moveAnim->stop();
        m_moveAnim->start();
    }

    // The open animation: rises 8 px, grows from 97%, fades in; the keys follow one after another.
    void playOpen(bool animate)
    {
        if (animate) {
            setOpenProgress(0);
            m_openAnim->stop();
            m_openAnim->start();
        } else {
            m_openAnim->stop();
            setOpenProgress(1);
        }
    }

    double openProgress() const { return m_open; }

    // The window-coordinate rectangles of the glass, at the animation's current transform.
    std::vector<render::BackdropItem> glassItems() const
    {
        std::vector<render::BackdropItem> items;
        auto push = [&](const ui::RectF &r, double radius, double opacity) {
            render::BackdropItem item;
            const ui::RectF m = mapRect(r);
            item.rect = {m.x, m.y, m.width, m.height};
            item.radius = radius * m_scale;
            item.opacity = float(opacity);
            items.push_back(item);
        };
        push(m_geo.field, kFieldR, m_open);
        for (int i = 0; i < kKeys; ++i)
            push(m_geo.keys[i], kKeyR, keyProgress(i));
        if (m_geo.card)
            push(m_geo.cardRect, kCardR, m_open);
        return items;
    }

    const Geometry &geometry() const { return m_geo; }
    base::Size windowSize() const
    {
        const Geometry g = computeGeometry();
        return base::Size(int(std::ceil(g.width)), int(std::ceil(g.height)));
    }

    // ---- ui::View

    void layout() override
    {
        m_geo = computeGeometry();
        const ui::RectF all = localRect();
        m_panel->setGeometry(all);
        // Scope badge and magnifier come first; the text follows.
        const double textX = m_geo.field.x + 62 + badgeWidth();
        m_field->setGeometry({textX, m_geo.field.y + 10, m_geo.field.x + m_geo.field.width - 64 - textX,
                              m_geo.field.height - 20});
        m_list->setGeometry(m_geo.list);
        layoutPreviewIcon();
        m_list->placeIcons(m_spotlight->results());
    }

    bool acceptsPointer() const override { return true; }

    void pointerPress(const ui::PointerEvent &e) override
    {
        const ui::PointF pt = unmap(e.position);
        for (int i = 0; i < kKeys; ++i)
            if (m_geo.keys[i].contains(pt)) {
                m_spotlight->toggleFilter(Spotlight::Filter(i + 1));
                return;
            }
        if (m_spotlight->filter() != Spotlight::Filter::All && badgeRect().contains(pt)) {
            m_spotlight->setFilter(Spotlight::Filter::All);
            return;
        }
        const bool inside = m_geo.field.contains(pt) || (m_geo.card && m_geo.cardRect.contains(pt));
        if (!inside)
            m_spotlight->hide();
    }

    void hoverMove(const ui::PointerEvent &e) override
    {
        const ui::PointF pt = unmap(e.position);
        int hover = -1;
        for (int i = 0; i < kKeys; ++i)
            if (m_geo.keys[i].contains(pt))
                hover = i;
        if (hover != m_hoverKey) {
            m_hoverKey = hover;
            m_panel->requestPaint();
        }
    }

    void pointerLeave() override
    {
        m_hoverKey = -1;
        m_panel->requestPaint();
    }

private:
    friend class Spotlight;

    // The panel view carries the open animation, so everything in it (text field and icons
    // included) fades and scales as one.
    void setOpenProgress(double v)
    {
        m_open = v;
        m_scale = 0.97 + 0.03 * v;
        m_rise = (1 - v) * -9;
        m_panel->setOpacity(std::min(1.0, v * 1.15));
        m_panel->setTransform({{0, m_rise}, m_scale});
        m_spotlight->applyGlassFromView();
        m_panel->requestPaint();
    }
    double keyProgress(int i) const
    {
        // Each key starts 16% later than the one before it.
        const double start = 0.10 * i;
        return std::clamp((m_open - start) / (1 - start), 0.0, 1.0);
    }

    ui::RectF mapRect(const ui::RectF &r) const
    {
        const ui::PointF c {m_geo.width / 2, m_geo.height / 2};
        return {c.x + (r.x - c.x) * m_scale, c.y + (r.y - c.y) * m_scale + m_rise, r.width * m_scale,
                r.height * m_scale};
    }
    ui::PointF unmap(ui::PointF p) const
    {
        const ui::PointF c {m_geo.width / 2, m_geo.height / 2};
        return {c.x + (p.x - c.x) / m_scale, c.y + (p.y - m_rise - c.y) / m_scale};
    }

    ui::RectF badgeRect() const
    {
        return {m_geo.field.x + 50, m_geo.field.y + (m_geo.field.height - 30) / 2, badgeWidth() - 8, 30};
    }
    double badgeWidth() const
    {
        if (m_spotlight->filter() == Spotlight::Filter::All)
            return 0;
        const std::string &name = Spotlight::filterNames()[size_t(m_spotlight->filter())];
        return kit::textWidth(name, 11.5, 600) + 34;
    }

    Geometry computeGeometry() const
    {
        Geometry g;
        g.field = {kPad, kPad, kFieldW, kFieldH};
        for (int i = 0; i < kKeys; ++i)
            g.keys[i] = {kPad + kFieldW + kKeyGap + i * (kKey + kKeyGap), kPad, kKey, kKey};
        g.width = kPad * 2 + kContentW;
        g.height = kPad * 2 + kFieldH;
        g.card = m_spotlight->m_filter != Spotlight::Filter::All || !m_spotlight->m_query.empty();
        if (g.card) {
            const double contentH = m_list ? m_list->contentHeight() : 0;
            const double listH = std::clamp(contentH, kListMinH, kListMaxH);
            const double cardH = kCardPad + listH + kCardPad + kFooterH;
            g.cardRect = {kPad, kPad + kFieldH + kGap, kContentW, cardH};
            g.list = {g.cardRect.x + 4, g.cardRect.y + kCardPad, kListW, listH};
            g.preview = {g.cardRect.x + kListW + 10, g.cardRect.y, kContentW - kListW - 10, cardH - kFooterH};
            g.footer = {g.cardRect.x, g.cardRect.y + cardH - kFooterH, kContentW, kFooterH};
            g.height += kGap + cardH;
        }
        return g;
    }

    void layoutPreviewIcon()
    {
        if (!m_previewIconWanted || !m_geo.card || m_preview.type == Preview::Type::None) {
            m_previewIcon->setVisible(false);
            return;
        }
        m_previewIcon->setGeometry({m_geo.preview.x + 24, m_geo.preview.y + 24, 72, 72});
        m_previewIcon->setVisible(true);
    }

    void paintList(ui::Painter &p);
    void paintPanel(ui::Painter &p);
    void paintPreview(ui::Painter &p);

    Spotlight *m_spotlight;
    ui::View *m_panel = nullptr;
    SpotlightField *m_field = nullptr;
    SpotlightList *m_list = nullptr;
    FileThemeIcon *m_previewIcon = nullptr;
    bool m_previewIconWanted = false;
    Preview m_preview;
    Geometry m_geo;
    std::unique_ptr<ui::Animation> m_openAnim, m_moveAnim;
    double m_open = 1, m_scale = 1, m_rise = 0;
    double m_hlFrom = 0, m_hlTo = 0, m_scrollFrom = 0, m_scrollTo = 0, m_scrollTarget = 0;
    int m_hoverKey = -1;
};

// ---- Painting --------------------------------------------------------------

namespace {

struct Palette {
    bool dark;
    ui::Color text, dim, faint, accent, white, slab, hair;
};

Palette palette()
{
    Palette c;
    c.dark = ui::Theme::current().darkMode;
    c.text = c.dark ? ui::Color::rgb(0xF5F5F7) : ui::Color::rgb(0x16181D);
    c.dim = c.text.withAlpha(0.60);
    c.faint = c.text.withAlpha(0.38);
    c.accent = ui::Color::rgb(0x2F7BFF);
    c.white = ui::Color::rgb(0xFFFFFF);
    c.slab = c.dark ? ui::Color::rgb(0xFFFFFF).withAlpha(0.07) : ui::Color::rgb(0xFFFFFF).withAlpha(0.42);
    c.hair = c.dark ? ui::Color::rgb(0xFFFFFF).withAlpha(0.14) : ui::Color::rgb(0x000000).withAlpha(0.10);
    return c;
}

std::string homeShortened(const std::string &dir)
{
    const std::string home = homeDirectory();
    if (dir.compare(0, home.size(), home) == 0)
        return "~" + dir.substr(home.size());
    return dir;
}

void keycap(ui::Painter &p, const Palette &c, ui::RectF box, const std::string &label, double size = 9.5)
{
    p.fillRoundedRect(box, 6.5, c.text.withAlpha(c.dark ? 0.12 : 0.08), ui::Corners::Continuous);
    kit::text(p, label, box, size, 600, c.dim, kit::Align::Center);
}

} // namespace

void SpotlightView::paintPanel(ui::Painter &p)
{
    const Palette c = palette();
    const Geometry &g = m_geo;
    const auto shadow = [&](const ui::RectF &r, double radius) {
        p.drawOuterShadow(r, radius, ui::Corners::Continuous, 14, ui::Color::rgb(0x000000).withAlpha(c.dark ? 0.38 : 0.20),
                          {0, 9});
    };
    shadow(g.field, kFieldR);
    for (int i = 0; i < kKeys; ++i)
        shadow(g.keys[i], kKeyR);
    if (g.card)
        shadow(g.cardRect, kCardR);

    // ---- The field slab: an inset plate in the glass, a lit upper edge, the scope badge.
    p.fillRoundedRect(g.field.adjusted(6, 6, -6, -6), kFieldR - 6, c.slab, ui::Corners::Continuous);
    p.strokeRoundedRect(g.field.adjusted(0.5, 0.5, -0.5, -0.5), kFieldR, c.white.withAlpha(c.dark ? 0.20 : 0.55), 1,
                        ui::Corners::Continuous);
    kit::icon(p, "magnifer-linear", {g.field.x + 22, g.field.y + (g.field.height - 22) / 2, 22, 22},
              m_spotlight->m_query.empty() ? c.dim : c.accent);
    if (m_spotlight->m_filter != Spotlight::Filter::All) {
        const ui::RectF badge = badgeRect();
        p.fillRoundedRect(badge, 10, c.accent.withAlpha(c.dark ? 0.30 : 0.18), ui::Corners::Continuous);
        p.strokeRoundedRect(badge, 10, c.accent.withAlpha(0.55), 1, ui::Corners::Continuous);
        kit::text(p, Spotlight::filterNames()[size_t(m_spotlight->m_filter)],
                  {badge.x + 11, badge.y, badge.width - 22, badge.height}, 11.5, 600,
                  c.dark ? ui::Color::rgb(0xBBD4FF) : ui::Color::rgb(0x1B55C9));
    }
    keycap(p, c, {g.field.x + g.field.width - 52, g.field.y + (g.field.height - 20) / 2, 36, 20}, "esc");

    static const char *labels[kKeys] = {"Apps", "Files", "Actions", "Clipboard", "Ask"};
    static const char *glyphs[kKeys] = {"widget-4-linear", "folder-linear", "magic-stick-3-linear",
                                        "clipboard-text-linear", "chat-round-line-linear"};
    for (int i = 0; i < kKeys; ++i) {
        const ui::RectF k = g.keys[i];
        const bool on = int(m_spotlight->m_filter) == i + 1;
        if (on) {
            p.fillRoundedRect(k.adjusted(3, 3, -3, -3), kKeyR - 3, c.accent.withAlpha(c.dark ? 0.92 : 0.95),
                              ui::Corners::Continuous);
        } else if (m_hoverKey == i) {
            p.fillRoundedRect(k.adjusted(3, 3, -3, -3), kKeyR - 3, c.text.withAlpha(c.dark ? 0.12 : 0.09),
                              ui::Corners::Continuous);
        }
        p.strokeRoundedRect(k.adjusted(0.5, 0.5, -0.5, -0.5), kKeyR, c.white.withAlpha(c.dark ? 0.18 : 0.5), 1,
                            ui::Corners::Continuous);
        const ui::Color ink = on ? c.white : c.text.withAlpha(0.88);
        kit::icon(p, glyphs[i], {k.x + (k.width - 24) / 2, k.y + 11, 24, 24}, ink);
        kit::text(p, labels[i], {k.x, k.y + 38, k.width, 16}, 10, 600, on ? c.white : c.dim, kit::Align::Center);
    }

    if (!g.card)
        return;

    // ---- The card: sections | preview, then the key hints.
    p.strokeRoundedRect(g.cardRect.adjusted(0.5, 0.5, -0.5, -0.5), kCardR, c.white.withAlpha(c.dark ? 0.16 : 0.5), 1,
                        ui::Corners::Continuous);
    p.drawVerticalLine(g.preview.x - 5, g.cardRect.y + 14, g.preview.height - 28, c.hair);
    p.drawHorizontalLine(g.footer.x + 18, g.footer.y, g.footer.width - 36, c.hair);
    paintPreview(p);

    // Hints: the keys that work right now.
    const auto &results = m_spotlight->results();
    const int sel = m_spotlight->selection();
    std::string verb = "Open";
    bool file = false;
    if (sel >= 0 && sel < int(results.size())) {
        switch (results[size_t(sel)].kind) {
        case Spotlight::Kind::Calc:
        case Spotlight::Kind::Clipboard: verb = "Copy"; break;
        case Spotlight::Kind::Action: verb = "Run"; break;
        case Spotlight::Kind::Ask: verb = "Ask"; break;
        case Spotlight::Kind::File: file = true; break;
        default: break;
        }
    }
    std::vector<std::pair<std::string, std::string>> hints = {{"Up/Down", "Select"}, {"Enter", verb}};
    if (file)
        hints.push_back({"Ctrl+Enter", "Reveal in Files"});
    hints.push_back({"Ctrl+Tab", "Next section"});
    hints.push_back({"Esc", "Close"});
    double x = g.footer.x + 22;
    const double cy = g.footer.y + (g.footer.height - 20) / 2;
    for (const auto &h : hints) {
        const double kw = kit::textWidth(h.first, 9.5, 600) + 14;
        keycap(p, c, {x, cy, kw, 20}, h.first);
        x += kw + 6;
        const double lw = kit::textWidth(h.second, 10.5, 500);
        kit::text(p, h.second, {x, cy, lw + 2, 20}, 10.5, 500, c.dim);
        x += lw + 18;
    }
}

void SpotlightView::paintList(ui::Painter &p)
{
    const Palette c = palette();
    const auto &results = m_spotlight->results();
    const double w = m_list->localRect().width;
    const double scroll = m_list->scroll();
    const int sel = m_spotlight->selection();

    if (results.empty()) {
        std::string title, sub;
        if (m_spotlight->m_query.empty()) {
            switch (m_spotlight->m_filter) {
            case Spotlight::Filter::Files:
                title = "Search your files";
                sub = m_spotlight->m_index && m_spotlight->m_index->ready()
                        ? "Type a name. " + std::to_string(m_spotlight->m_index->size()) + " items in Home."
                        : "Indexing your files in the background…";
                break;
            case Spotlight::Filter::Ask:
                title = "Ask in Hi-Fi";
                sub = "Type a question to open it in the browser.";
                break;
            case Spotlight::Filter::Clipboard:
                title = "Nothing copied yet";
                sub = "Things you copy show up here.";
                break;
            default:
                title = "Type to search";
                sub = "";
                break;
            }
        } else {
            title = "No results for “" + m_spotlight->m_query + "”";
            sub = "Try fewer letters, or another key above.";
        }
        kit::text(p, title, {16, 38, w - 32, 22}, 13.5, 600, c.text, kit::Align::Center);
        kit::text(p, sub, {16, 62, w - 32, 18}, 11, 400, c.dim, kit::Align::Center);
        return;
    }

    // The highlight slides between rows; it is one rounded plate with a lit edge.
    if (sel >= 0 && sel < int(results.size())) {
        const ui::RectF plate {4, m_list->highlightY() - scroll + 2, w - 8, kRowH - 4};
        p.fillRoundedRect(plate, kRowR, c.accent.withAlpha(c.dark ? 0.34 : 0.20), ui::Corners::Continuous);
        p.strokeRoundedRect(plate.adjusted(0.5, 0.5, -0.5, -0.5), kRowR, c.accent.withAlpha(c.dark ? 0.75 : 0.55), 1,
                            ui::Corners::Continuous);
    }

    const double viewH = m_list->localRect().height;
    for (const SpotlightList::Row &r : m_list->rows()) {
        const double y = r.y - scroll;
        if (y + r.h < 0 || y > viewH)
            continue;
        if (r.header) {
            kit::text(p, groupTitle(r.group), {16, y + 10, w - 32, 16}, 10.5, 700, c.faint);
            continue;
        }
        const Spotlight::Result &res = results[size_t(r.result)];
        const bool selected = r.result == sel;
        if (!selected && r.result == m_list->hover())
            p.fillRoundedRect({4, y + 2, w - 8, kRowH - 4}, kRowR, c.text.withAlpha(c.dark ? 0.08 : 0.06),
                              ui::Corners::Continuous);
        // The icon: theme icons are child views; glyph rows draw a tinted chip.
        const ui::RectF chip {kCardPad + 4, y + (kRowH - 34) / 2, 34, 34};
        if (res.glyph || res.icon.empty()) {
            const ui::Color tone = kindColor(int(res.kind));
            p.fillRoundedRect(chip, 11, tone.withAlpha(c.dark ? 0.26 : 0.20), ui::Corners::Continuous);
            if (res.kind == Spotlight::Kind::Calc)
                kit::text(p, "=", chip, 19, 700, c.dark ? tone : ui::Color::rgb(0x137A35), kit::Align::Center);
            else if (!res.icon.empty())
                kit::icon(p, res.icon, chip.adjusted(7, 7, -7, -7), c.dark ? ui::Color::rgb(0xFFFFFF) : tone);
        }
        const double textX = chip.x + 34 + 12;
        const double right = selected ? 56 : 12;
        kit::fitText(p, res.title, {textX, y + 8, w - textX - right, 20}, 13.5, 11, 500, c.text);
        kit::text(p, res.subtitle, {textX, y + 28, w - textX - right, 16}, 10.5, 400, c.dim);
        if (selected)
            keycap(p, c, {w - 12 - 36, y + (kRowH - 20) / 2, 36, 20}, "Enter", 9);
    }
}

void SpotlightView::paintPreview(ui::Painter &p)
{
    const Palette c = palette();
    const ui::RectF pv = m_geo.preview;
    const double x = pv.x + 24, w = pv.width - 48;
    const Preview &pr = m_preview;
    if (pr.type == Preview::Type::None) {
        // Nothing selected: a cheat sheet of what the field understands.
        kit::text(p, "Try", {x, pv.y + 26, w, 18}, 11, 700, c.faint);
        static const char *tips[][2] = {{"12 * (3 + 4)", "Maths"},
                                        {"5 km to mi", "Unit conversion"},
                                        {"dark mode", "Switch the look"},
                                        {"wifi", "Open a Settings pane"},
                                        {"report.pdf", "Find a file"}};
        double y = pv.y + 52;
        for (const auto &t : tips) {
            kit::text(p, t[0], {x, y, w, 20}, 13, 600, c.text);
            kit::text(p, t[1], {x, y + 19, w, 16}, 10.5, 400, c.dim);
            y += 46;
        }
        return;
    }
    double y = pv.y + 24;
    if (pr.type == Preview::Type::Calc) {
        kit::text(p, pr.kind, {x, y, w, 16}, 10.5, 700, c.faint);
        kit::fitText(p, pr.title, {x, y + 28, w, 60}, 42, 18, 600, c.text);
        kit::text(p, pr.lines.empty() ? "" : pr.lines[0], {x, y + 94, w, 20}, 12.5, 400, c.dim);
        keycap(p, c, {x, y + 130, 36, 20}, "Enter");
        kit::text(p, "copies the answer", {x + 44, y + 130, w - 44, 20}, 10.5, 500, c.dim);
        return;
    }
    // Header: icon + title + kind.
    bool imageShown = false;
    if (pr.type == Preview::Type::Image) {
        const ui::RasterImage *img = kit::picture(pr.imagePath, 640);
        const ui::RectF box {x, y, w, 168};
        if (img) {
            p.save();
            p.clipRoundedRect(box, 16, ui::Corners::Continuous);
            kit::drawCover(p, *img, box);
            p.restore();
            p.strokeRoundedRect(box.adjusted(0.5, 0.5, -0.5, -0.5), 16, c.hair, 1, ui::Corners::Continuous);
            imageShown = true;
            y += 168 + 16;
        }
    }
    if (!imageShown) {
        const ui::RectF art {x, y, 72, 72};
        if (pr.glyph || pr.big.empty()) {
            const ui::Color tone = kindColor(pr.type == Preview::Type::Action ? 4 : pr.type == Preview::Type::Setting ? 2 : 6);
            p.fillRoundedRect(art, 22, tone.withAlpha(c.dark ? 0.26 : 0.2), ui::Corners::Continuous);
            if (!pr.big.empty())
                kit::icon(p, pr.big, art.adjusted(18, 18, -18, -18), c.dark ? ui::Color::rgb(0xFFFFFF) : tone);
        }
        // (A theme icon is the child view m_previewIcon, placed over `art`.)
        kit::fitText(p, pr.title, {x + 72 + 16, y + 10, w - 88, 24}, 16.5, 12, 650, c.text);
        kit::text(p, pr.kind, {x + 72 + 16, y + 38, w - 88, 18}, 11, 500, c.dim);
        y += 72 + 18;
    } else {
        kit::fitText(p, pr.title, {x, y, w, 22}, 15, 12, 650, c.text);
        kit::text(p, pr.kind, {x, y + 22, w, 16}, 11, 500, c.dim);
        y += 46;
    }
    p.drawHorizontalLine(x, y - 6, w, c.hair);
    y += 6;
    for (const auto &m : pr.meta) {
        kit::text(p, m.first, {x, y, 76, 16}, 10.5, 600, c.faint);
        kit::fitText(p, m.second, {x + 82, y, w - 82, 16}, 11, 9, 400, c.text.withAlpha(0.92));
        y += 21;
    }
    if (!pr.lines.empty()) {
        y += 6;
        const bool listing = pr.type == Preview::Type::Folder;
        const double room = pv.y + pv.height - 18 - y;
        const double lineH = listing ? 19 : 15.5;
        const int maxLines = std::max(0, int(room / lineH));
        if (maxLines > 0 && !listing) {
            const ui::RectF box {x - 10, y - 4, w + 20, std::min(room + 4, double(maxLines) * lineH + 12)};
            p.fillRoundedRect(box, 12, c.text.withAlpha(c.dark ? 0.07 : 0.05), ui::Corners::Continuous);
        }
        for (int i = 0; i < maxLines && i < int(pr.lines.size()); ++i) {
            kit::text(p, pr.lines[size_t(i)], {x, y + i * lineH, w, lineH}, listing ? 11 : 9.5, 400,
                      listing ? c.dim : c.text.withAlpha(0.8));
        }
    }
}

// ---- Spotlight -------------------------------------------------------------

Spotlight::Spotlight(Shell *shell, Sources sources)
    : m_shell(shell)
    , m_sources(std::move(sources))
{
    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Picker);
    auto view = std::make_unique<SpotlightView>(this);
    m_view = view.get();
    m_window->setContentView(std::move(view));
    m_window->onKeyboardFocusChanged = [this](bool focused) {
        if (focused) {
            m_hadKeyboard = true;
            m_view->field()->setFocus();
        } else if (m_hadKeyboard && isShown()) {
            m_hadKeyboard = false;
            hide();
        }
    };
    m_window->onCloseRequested = [this] { hide(); };
    m_window->onFrameProduced = [this] {
        if (!m_awaitingFrame || !isShown())
            return;
        m_awaitingFrame = false;
        m_lastOpenMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - m_shownAt).count();
        CF_INFO(cfSpotlight) << "spotlight: first frame " << m_lastOpenMs << " ms after show()";
    };
    // The file index: a low-priority thread that starts a few seconds after the session does.
    if (nexiloop::Config::instance().flag("Spotlight/Files", true)) {
        m_index = std::make_unique<FileIndex>(homeDirectory());
        const char *delay = getenv("NEXILOOP_SPOTLIGHT_INDEX_DELAY_MS");
        m_index->start(delay ? atoi(delay) : 8000);
    }
    m_view->refresh(true);
    resizeWindow();
    // Test harness: NEXILOOP_SPOTLIGHT_SCRIPT=<file> is polled for lines (show, hide, type <text>,
    // filter <name>, key <name>, setdir <path>), each run once and the file then emptied. The
    // headless compositor has no session bus, so this is how it is driven there.
    if (const char *script = getenv("NEXILOOP_SPOTLIGHT_SCRIPT")) {
        m_script = std::make_unique<base::Timer>();
        m_script->setInterval(std::chrono::milliseconds(250));
        const std::string path = script;
        m_script->onTimeout = [this, path] {
            std::ifstream in(path);
            std::vector<std::string> lines;
            for (std::string line; std::getline(in, line);)
                if (!line.empty())
                    lines.push_back(line);
            in.close();
            if (lines.empty())
                return;
            std::ofstream(path, std::ios::trunc).close();
            for (const std::string &line : lines)
                runScriptLine(line);
        };
        m_script->start();
    }
    m_subscriptions.push_back(m_shell->outputsChanged.connect([this] {
        if (isShown())
            place();
    }));
    // A new application appears while the panel is open: results follow.
    m_subscriptions.push_back(m_shell->applications().changed.connect([this] {
        if (isShown())
            search();
    }));
}

Spotlight::~Spotlight()
{
    m_subscriptions.clear();
    if (m_service && m_shell->bus())
        m_shell->bus()->releaseName("org.nexiloop.Spotlight");
    m_service.reset();
    m_window.reset();
}

bool Spotlight::registerService()
{
    if (m_service)
        return true;
    dbus::Connection *bus = m_shell->bus();
    if (!bus)
        return false;
    auto object = std::make_unique<dbus::Object>(bus, "/Spotlight", "org.nexiloop.Spotlight");
    object->addMethod("show", [this] { show(); });
    object->addMethod("hide", [this] { hide(); });
    object->addMethod("toggle", [this] { toggle(); });
    object->addMethod("search",
                      [this](const std::string &query) {
                          show();
                          m_view->field()->setText(query);
                          setQuery(query);
                      },
                      dbus::ArgumentNames {{"query"}, {}});
    object->addMethod("setFilter",
                      [this](const std::string &name) {
                          const auto &names = filterNames();
                          for (size_t i = 0; i < names.size(); ++i)
                              if (lower(names[i]) == lower(name))
                                  setFilter(Filter(i));
                      },
                      dbus::ArgumentNames {{"filter"}, {}});
    object->addMethod("results", [this] {
        std::string out;
        for (const Result &r : m_results)
            out += std::to_string(int(r.kind)) + "\t" + r.title + "\t" + r.target + "\n";
        return out;
    });
    object->addMethod("activate", [this](int32_t index) { activate(index); }, dbus::ArgumentNames {{"index"}, {}});
    object->addMethod("key", [this](const std::string &name) {
        if (name == "down") moveSelection(1);
        else if (name == "up") moveSelection(-1);
        else if (name == "tab") moveSection(1);
        else if (name == "shift-tab") moveSection(-1);
        else if (name == "enter") activate();
        else if (name == "ctrl-enter") reveal();
        else if (name == "escape") hide();
    }, dbus::ArgumentNames {{"key"}, {}});
    // For measurement: the milliseconds the last open took to its first frame, and the index size.
    object->addMethod("stats", [this] {
        return "open_ms=" + std::to_string(m_lastOpenMs) +
                " indexed=" + std::to_string(m_index ? m_index->size() : 0) +
                " ready=" + std::to_string(m_index && m_index->ready() ? 1 : 0) + "\n";
    });
    if (!object->publish() || !bus->requestName("org.nexiloop.Spotlight", dbus::Connection::DoNotQueue)) {
        CF_WARNING(cfSpotlight) << "Cannot own org.nexiloop.Spotlight";
        return false;
    }
    m_service = std::move(object);
    return true;
}

void Spotlight::runScriptLine(const std::string &line)
{
    const size_t sp = line.find(' ');
    const std::string cmd = line.substr(0, sp);
    const std::string arg = sp == std::string::npos ? std::string() : line.substr(sp + 1);
    if (cmd == "show") {
        show();
    } else if (cmd == "hide") {
        hide();
    } else if (cmd == "type") {
        if (!isShown())
            show();
        m_view->field()->setText(arg);
        setQuery(arg);
    } else if (cmd == "filter") {
        if (!isShown())
            show();
        for (size_t i = 0; i < filterNames().size(); ++i)
            if (lower(filterNames()[i]) == lower(arg))
                setFilter(Filter(i));
    } else if (cmd == "key") {
        if (arg == "down") moveSelection(1);
        else if (arg == "up") moveSelection(-1);
        else if (arg == "tab") moveSection(1);
        else if (arg == "shift-tab") moveSection(-1);
        else if (arg == "enter") activate();
        else if (arg == "ctrl-enter") reveal();
    } else if (cmd == "stats") {
        std::ofstream("/tmp/spotlight-stats.txt", std::ios::app) << "open_ms=" << m_lastOpenMs
                << " indexed=" << (m_index ? m_index->size() : 0) << "\n";
    }
}

bool Spotlight::isShown() const
{
    return m_window->isShown();
}

void Spotlight::show()
{
    if (isShown())
        return;
    m_shownAt = std::chrono::steady_clock::now();
    m_awaitingFrame = true;
    m_hadKeyboard = false;
    // A fresh panel each time: empty field, all kinds.
    m_query.clear();
    m_filter = Filter::All;
    m_selection = 0;
    m_view->field()->setText("");
    search();
    place();
    m_view->playOpen(!getenv("NEXILOOP_REDUCE_MOTION"));
    m_window->show();
    // The keyboard goes to the field at once (the window's focus callback does it again when the
    // compositor hands the focus over).
    m_view->field()->setFocus();
}

void Spotlight::hide()
{
    m_hadKeyboard = false;
    m_awaitingFrame = false;
    m_window->hide();
}

void Spotlight::toggle()
{
    isShown() ? hide() : show();
}

void Spotlight::resizeWindow()
{
    const base::Size size = m_view->windowSize();
    m_window->setSize(size);
}

void Spotlight::place()
{
    resizeWindow();
    const Shell::Output *output = m_shell->output({});
    const base::Rect area = output ? m_shell->workArea(*output) : base::Rect(0, 0, 1920, 1080);
    const base::Size size = m_window->size();
    // The field sits a fifth of the way down, whatever the card below does.
    m_window->setPosition(base::Point(area.x() + (area.width() - size.width()) / 2,
                                      area.y() + int(area.height() * 0.17) - int(kPad)));
    applyGlassFromView();
}

void Spotlight::applyGlassFromView()
{
    const bool dark = ui::Theme::current().darkMode;
    const double tint = dark ? 0.11 : 0.95;
    const render::GlassParams glass =
            nexiloop::applyMaterial(popupGlass(tint, tint, tint * 1.04, dark ? 0.50 : 0.52), "Spotlight");
    m_window->setBackgroundBlurItems(m_view->glassItems(), glass);
    // Only the glass takes the pointer; the margin that holds the shadow is click-through.
    const auto &g = m_view->geometry();
    std::vector<base::Rect> input;
    const auto add = [&](const ui::RectF &r) {
        input.push_back(base::Rect(int(std::floor(r.x)), int(std::floor(r.y)), int(std::ceil(r.width)),
                                   int(std::ceil(r.height))));
    };
    add(g.field);
    for (const auto &k : g.keys)
        add(k);
    if (g.card)
        add(g.cardRect);
    m_window->setInputRegion(base::Region::fromRects(input));
}

void Spotlight::setQuery(const std::string &query)
{
    if (query == m_query && !m_results.empty())
        return;
    m_query = query;
    m_selection = 0;
    search();
}

void Spotlight::setFilter(Filter filter)
{
    m_filter = filter;
    m_selection = 0;
    search();
    m_view->layout();
}

void Spotlight::toggleFilter(Filter filter)
{
    setFilter(m_filter == filter ? Filter::All : filter);
}

void Spotlight::cycleFilter(int step)
{
    const int n = int(filterNames().size());
    setFilter(Filter(((int(m_filter) + step) % n + n) % n));
}

void Spotlight::moveSelection(int step)
{
    if (m_results.empty())
        return;
    const int n = int(m_results.size());
    // Moves by one wrap around; page jumps stop at the ends.
    m_selection = std::abs(step) == 1 ? ((m_selection + step) % n + n) % n : std::clamp(m_selection + step, 0, n - 1);
    m_view->setPreview(buildPreview(m_selection));
    m_view->moveHighlight(true);
    m_view->m_panel->requestPaint();
}

void Spotlight::moveSection(int step)
{
    if (m_results.empty())
        return;
    const int n = int(m_results.size());
    const int g = groupOf(m_results[size_t(m_selection)].kind);
    int i = m_selection;
    if (step > 0) {
        while (i < n && groupOf(m_results[size_t(i)].kind) == g)
            ++i;
        if (i >= n)
            i = 0; // wraps to the first section
    } else {
        // To the start of this section, or of the previous one if already there.
        while (i > 0 && groupOf(m_results[size_t(i - 1)].kind) == g)
            --i;
        if (i == m_selection) {
            if (i == 0) {
                i = n - 1;
            } else {
                --i;
            }
            const int pg = groupOf(m_results[size_t(i)].kind);
            while (i > 0 && groupOf(m_results[size_t(i - 1)].kind) == pg)
                --i;
        }
    }
    m_selection = i;
    m_view->setPreview(buildPreview(m_selection));
    m_view->moveHighlight(true);
    m_view->m_panel->requestPaint();
}

// ---- Search ----------------------------------------------------------------

void Spotlight::search()
{
    const bool all = m_filter == Filter::All;
    const bool hasQuery = !m_query.empty();
    std::vector<Result> found;
    nexiloop::Config &config = nexiloop::Config::instance();

    // Calculator and conversions.
    if (hasQuery && all) {
        if (auto calc = spotlight::evaluate(m_query)) {
            Result r;
            r.kind = Kind::Calc;
            r.title = calc->value;
            r.subtitle = calc->expression;
            r.target = calc->value;
            r.glyph = true;
            r.score = 100000;
            found.push_back(std::move(r));
        }
    }
    // Applications.
    if (all || m_filter == Filter::Apps) {
        for (const DesktopEntryPtr &entry : m_shell->applications().applications()) {
            if (!entry || entry->noDisplay || entry->hidden)
                continue;
            int score = 0;
            if (hasQuery) {
                score = match(m_query, entry->name) * 2;
                for (const std::string &k : entry->keywords)
                    score = std::max(score, match(m_query, k));
                score = std::max(score, match(m_query, entry->genericName));
                score = std::max(score, match(m_query, entry->comment) / 4);
            } else if (m_filter == Filter::Apps) {
                score = 1000 - int(lower(entry->name)[0]); // A-Z
            }
            if (score <= 0)
                continue;
            Result r;
            r.kind = Kind::App;
            r.title = entry->name;
            r.subtitle = entry->genericName.empty() ? (entry->comment.empty() ? "Application" : entry->comment)
                                                    : entry->genericName;
            r.icon = entry->icon.empty() ? "application-x-executable" : entry->icon;
            r.target = entry->id;
            r.score = score + 60;
            found.push_back(std::move(r));
        }
    }
    // Settings panes and actions.
    if (all || m_filter == Filter::Actions) {
        for (const spotlight::PaneDef &pane : spotlight::paneDefs()) {
            int score = 0;
            if (hasQuery) {
                score = std::max(match(m_query, pane.title) * 2, match(m_query, pane.keywords));
                if (lower(m_query) == "settings" || lower(m_query) == "preferences")
                    score = std::max(score, 250);
            } else if (m_filter == Filter::Actions) {
                score = 500 - int(pane.title[0]);
            }
            if (score <= 0)
                continue;
            Result r {Kind::Setting, pane.title, "Settings", pane.glyph, pane.name, score + 20};
            r.glyph = true;
            found.push_back(std::move(r));
        }
        for (const spotlight::ActionDef &a : spotlight::actionDefs()) {
            std::string title = a.title;
            if (std::string(a.id) == "darkmode")
                title = ui::Theme::current().darkMode ? "Switch to Light Mode" : "Switch to Dark Mode";
            int score = 0;
            if (hasQuery) {
                score = std::max(match(m_query, title) * 2, match(m_query, a.title) * 2);
                score = std::max(score, match(m_query, a.keywords));
            } else if (m_filter == Filter::Actions) {
                score = 800 - int(title[0]);
            }
            if (score <= 0)
                continue;
            Result r {Kind::Action, title, "Action", a.glyph, a.id, score + 40};
            r.glyph = true;
            found.push_back(std::move(r));
        }
    }
    // Files and folders, from the index; two letters at least.
    if (m_index && ((all && m_query.size() >= 2) || (m_filter == Filter::Files && hasQuery))) {
        for (const FileIndex::Hit &h : m_index->search(m_query, all ? 24 : 60)) {
            const size_t slash = h.path.rfind('/');
            Result r;
            r.kind = Kind::File;
            r.title = h.path.substr(slash + 1);
            r.subtitle = homeShortened(h.path.substr(0, slash));
            r.icon = themeIconForFile(r.title, h.directory);
            r.target = h.path;
            r.directory = h.directory;
            r.score = h.score / 4;
            found.push_back(std::move(r));
        }
    }
    // Clipboard.
    if ((all && hasQuery) || m_filter == Filter::Clipboard) {
        const auto items = m_sources.clipboard ? m_sources.clipboard() : std::vector<std::string> {};
        for (size_t i = 0; i < items.size(); ++i) {
            const int score = hasQuery ? match(m_query, items[i]) : 500 - int(i);
            if (score <= 0)
                continue;
            std::string title = items[i].substr(0, 160);
            std::replace(title.begin(), title.end(), '\n', ' ');
            Result r {Kind::Clipboard, title, "Copied text", "clipboard-text-linear", std::to_string(i),
                      score - 10 - int(i)};
            r.glyph = true;
            found.push_back(std::move(r));
        }
    }
    // Per-section caps in All; a filtered key shows many.
    static const size_t caps[GCount] = {1, 5, 3, 6, 4, 3, 2};
    std::vector<Result> kept;
    std::vector<int> best(GCount, -1);
    {
        std::stable_sort(found.begin(), found.end(), [](const Result &a, const Result &b) { return a.score > b.score; });
        size_t counts[GCount] = {};
        for (Result &r : found) {
            const int g = groupOf(r.kind);
            if (counts[g]++ >= (all ? caps[g] : size_t(80)))
                continue;
            best[g] = std::max(best[g], r.score);
            kept.push_back(std::move(r));
        }
    }
    // The elsewhere section: Ask, and the web when it has been switched on.
    if (hasQuery && (all || m_filter == Filter::Ask)) {
        Result ask {Kind::Ask, "Ask Hi-Fi about “" + m_query + "”", "Open in Hi-Fi and ask the agent",
                    "magic-stick-3-linear", m_query, 0};
        ask.glyph = true;
        kept.push_back(std::move(ask));
        if (all && config.flag("Spotlight/WebSearch", false)) {
            std::string url = config.value("Spotlight/WebUrl", "https://duckduckgo.com/?q=%s");
            std::string enc;
            for (unsigned char ch : m_query) {
                if (std::isalnum(ch) || ch == '-' || ch == '_' || ch == '.' || ch == '~') {
                    enc += char(ch);
                } else {
                    char hex[4];
                    std::snprintf(hex, sizeof hex, "%%%02X", ch);
                    enc += hex;
                }
            }
            const size_t at = url.find("%s");
            if (at != std::string::npos)
                url.replace(at, 2, enc);
            Result web {Kind::Web, "Search the web for “" + m_query + "”", "Opens in your browser", "magnifer-linear", url, 0};
            web.glyph = true;
            kept.push_back(std::move(web));
        }
        best[GElsewhere] = -2;
    }
    // Sections in order of their best hit; the calculator first, elsewhere last.
    std::vector<int> order;
    for (int g = 0; g < GCount; ++g)
        if (best[g] != -1)
            order.push_back(g);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        const auto key = [&](int g) { return g == GCalc ? 1000000 : g == GElsewhere ? -1000000 : best[g]; };
        return key(a) > key(b);
    });
    m_results.clear();
    for (int g : order)
        for (Result &r : kept)
            if (groupOf(r.kind) == g)
                m_results.push_back(r);

    m_selection = std::clamp(m_selection, 0, std::max(0, int(m_results.size()) - 1));
    m_view->setPreview(buildPreview(m_selection));
    m_view->refresh(true);
    if (isShown()) {
        place();
        m_view->layout();
    } else {
        resizeWindow();
    }
    m_view->m_panel->requestPaint();
}

// ---- Preview ---------------------------------------------------------------

Preview Spotlight::buildPreview(int index) const
{
    Preview pr;
    if (index < 0 || index >= int(m_results.size()))
        return pr;
    const Result &r = m_results[size_t(index)];
    pr.title = r.title;
    pr.big = r.icon;
    pr.glyph = r.glyph;
    switch (r.kind) {
    case Kind::Calc:
        pr.type = Preview::Type::Calc;
        pr.kind = r.subtitle.find(" to ") != std::string::npos ? "CONVERSION" : "ANSWER";
        pr.lines = {r.subtitle};
        break;
    case Kind::App: {
        pr.type = Preview::Type::App;
        pr.kind = "Application";
        if (DesktopEntryPtr e = m_shell->applications().byId(r.target)) {
            if (!e->comment.empty())
                pr.meta.push_back({"About", e->comment});
            if (!e->genericName.empty())
                pr.meta.push_back({"Kind", e->genericName});
            if (!e->categories.empty()) {
                std::string cats;
                for (size_t i = 0; i < e->categories.size() && i < 3; ++i)
                    cats += (i ? ", " : "") + e->categories[i];
                pr.meta.push_back({"Category", cats});
            }
            std::string exec = e->exec;
            pr.meta.push_back({"Opens", exec});
            pr.meta.push_back({"Source", e->path.empty() ? e->id : homeShortened(e->path)});
        }
        break;
    }
    case Kind::Setting:
        pr.type = Preview::Type::Setting;
        pr.kind = "Settings pane";
        for (const spotlight::PaneDef &d : spotlight::paneDefs())
            if (r.target == d.name)
                pr.meta.push_back({"Covers", d.keywords});
        pr.meta.push_back({"Opens", "Settings, straight to " + r.title});
        break;
    case Kind::Action:
        pr.type = Preview::Type::Action;
        pr.kind = "Action";
        for (const spotlight::ActionDef &d : spotlight::actionDefs())
            if (r.target == d.id)
                pr.meta.push_back({"Does", d.help});
        break;
    case Kind::Clipboard:
        pr.type = Preview::Type::Clipboard;
        pr.kind = "Clipboard · text";
        {
            const auto items = m_sources.clipboard ? m_sources.clipboard() : std::vector<std::string> {};
            const size_t row = size_t(std::atoi(r.target.c_str()));
            if (row < items.size()) {
                const std::string &t = items[row];
                pr.meta.push_back({"Length", std::to_string(t.size()) + " characters"});
                size_t from = 0;
                while (from <= t.size() && pr.lines.size() < 40) {
                    size_t nl = t.find('\n', from);
                    pr.lines.push_back(t.substr(from, nl == std::string::npos ? std::string::npos : nl - from).substr(0, 90));
                    if (nl == std::string::npos)
                        break;
                    from = nl + 1;
                }
            }
        }
        pr.title = "Copied text";
        pr.big = "clipboard-text-linear";
        pr.glyph = true;
        break;
    case Kind::Ask:
    case Kind::Web:
        pr.type = Preview::Type::Ask;
        pr.kind = r.kind == Kind::Web ? "Web search" : "Ask";
        pr.meta.push_back({"Query", m_query});
        pr.meta.push_back({"Opens", r.kind == Kind::Web ? "Your default browser" : "Hi-Fi and its agent"});
        break;
    case Kind::File: {
        struct stat st {};
        const bool ok = stat(r.target.c_str(), &st) == 0;
        pr.kind = r.directory ? "Folder" : "File";
        pr.meta.push_back({"Where", homeShortened(r.target.substr(0, r.target.rfind('/')))});
        if (ok) {
            if (!r.directory)
                pr.meta.push_back({"Size", formatBytes(double(st.st_size))});
            pr.meta.push_back({"Modified", formatTime(st.st_mtime)});
        }
        if (r.directory) {
            pr.type = Preview::Type::Folder;
            std::error_code ec;
            int total = 0;
            for (fs::directory_iterator it(r.target, fs::directory_options::skip_permission_denied, ec), end;
                 !ec && it != end; it.increment(ec)) {
                const std::string name = it->path().filename().string();
                if (name.empty() || name[0] == '.')
                    continue;
                ++total;
                if (pr.lines.size() < 12)
                    pr.lines.push_back(name + (it->is_directory(ec) ? "/" : ""));
            }
            pr.meta.push_back({"Contains", std::to_string(total) + (total == 1 ? " item" : " items")});
            std::sort(pr.lines.begin(), pr.lines.end());
        } else if (isImageFile(r.title)) {
            pr.type = Preview::Type::Image;
            pr.imagePath = r.target;
            pr.kind = "Image";
        } else if (ok && st.st_size > 0 && st.st_size < (64 << 20)) {
            // Text, if the first 4 KB hold no NUL byte.
            std::ifstream in(r.target, std::ios::binary);
            char buf[4096];
            in.read(buf, sizeof buf);
            const std::streamsize n = in.gcount();
            bool text = n > 0;
            for (std::streamsize i = 0; i < n && text; ++i)
                text = buf[i] != '\0';
            if (text) {
                pr.type = Preview::Type::Text;
                pr.kind = "Text · " + (extensionOf(r.title).empty() ? std::string("plain") : extensionOf(r.title));
                std::string line;
                for (std::streamsize i = 0; i < n && pr.lines.size() < 40; ++i) {
                    if (buf[i] == '\n') {
                        pr.lines.push_back(line.substr(0, 80));
                        line.clear();
                    } else if (buf[i] == '\t') {
                        line += "    ";
                    } else if (buf[i] != '\r') {
                        line += buf[i];
                    }
                }
                if (!line.empty() && pr.lines.size() < 40)
                    pr.lines.push_back(line.substr(0, 80));
            } else {
                pr.type = Preview::Type::File;
            }
        } else {
            pr.type = Preview::Type::File;
        }
        break;
    }
    }
    return pr;
}

// ---- Activate --------------------------------------------------------------

void Spotlight::activate(int index)
{
    if (index < 0)
        index = m_selection;
    if (index < 0 || index >= int(m_results.size()))
        return;
    const Result result = m_results[size_t(index)];
    hide();
    switch (result.kind) {
    case Kind::App:
        if (DesktopEntryPtr entry = m_shell->applications().byId(result.target))
            m_shell->launcher().launch(*entry);
        break;
    case Kind::File:
        if (m_sources.run)
            m_sources.run({"xdg-open", result.target});
        break;
    case Kind::Setting:
        if (m_sources.openSettings)
            m_sources.openSettings(result.target);
        break;
    case Kind::Action: {
        if (result.target == "darkmode") {
            const bool toDark = !ui::Theme::current().darkMode;
            if (m_sources.run)
                m_sources.run({"busctl", "--user", "call", "org.cutefish.Services", "/org/cutefish/Services/Appearance",
                               "org.cutefish.Services.Appearance", "setDarkMode", "b", toDark ? "true" : "false"});
            break;
        }
        for (const spotlight::ActionDef &a : spotlight::actionDefs()) {
            if (result.target != a.id)
                continue;
            if (a.command.empty()) {
                if (m_sources.special)
                    m_sources.special(a.id);
            } else if (m_sources.run) {
                m_sources.run(a.command);
            }
        }
        break;
    }
    case Kind::Clipboard:
        if (m_sources.copyClipboard)
            m_sources.copyClipboard(std::atoi(result.target.c_str()));
        break;
    case Kind::Calc:
        if (m_sources.copyText)
            m_sources.copyText(result.target);
        break;
    case Kind::Ask:
        if (m_sources.run)
            m_sources.run({"hifi", "--ask", result.target, "--", result.target});
        break;
    case Kind::Web:
        if (m_sources.run)
            m_sources.run({"xdg-open", result.target});
        break;
    }
}

void Spotlight::reveal(int index)
{
    if (index < 0)
        index = m_selection;
    if (index < 0 || index >= int(m_results.size()))
        return;
    const Result result = m_results[size_t(index)];
    if (result.kind != Kind::File) {
        activate(index);
        return;
    }
    hide();
    if (!m_sources.run)
        return;
    // The file manager's FileManager1.ShowItems selects the item; a folder opens instead.
    const std::string folder = result.target.substr(0, result.target.rfind('/'));
    m_sources.run({"sh", "-c",
                   "busctl --user call org.freedesktop.FileManager1 /org/freedesktop/FileManager1 "
                   "org.freedesktop.FileManager1 ShowItems ass 1 \"file://$1\" \"\" 2>/dev/null || xdg-open \"$2\"",
                   "sh", result.target, folder});
}

} // namespace cutefish::shell
