// SPDX-License-Identifier: BSD-3-Clause

#include "views/tagbar.h"

#include "dialogs/newtagdialog.h"

#include "core/common.h"
#include "core/lister.h"
#include "core/tags.h"
#include "views/style.h"

#include "base/event_loop.h"
#include "base/i18n.h"
#include "base/json.h"

#include "ui/clipboard.h"
#include "ui/drag.h"
#include "ui/label.h"
#include "ui/menu.h"
#include "ui/painter.h"
#include "ui/cell_layout.h"
#include "ui/theme.h"

#include <sys/stat.h>

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace fm {

using ui::rounding::centeredStart;
using cutefish::i18n::format;
using cutefish::i18n::tr;

namespace shelf {

std::string file()
{
    const char* home = std::getenv("HOME");
    return std::string(home ? home : "") + "/.local/share/nexiloop/shelf.json";
}

static std::string slurp(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
}

std::vector<std::string> read()
{
    std::vector<std::string> out;
    const auto v = base::json::Value::parse(slurp(file()));
    if (v && v->isObject() && (*v)["items"].isArray())
        for (const base::json::Value& item : (*v)["items"].toArray())
            if (item.isString())
                out.push_back(item.toString());
    return out;
}

void write(const std::vector<std::string>& paths)
{
    base::json::Value::Array items;
    for (const std::string& p : paths)
        items.push_back(base::json::Value(p));
    base::json::Value root = base::json::Value::object();
    root.insert("version", base::json::Value(1));
    root.insert("items", base::json::Value(std::move(items)));
    // The island keeps its pinned list in the same file.
    const auto old = base::json::Value::parse(slurp(file()));
    if (old && old->isObject() && (*old)["pinned"].isArray())
        root.insert("pinned", (*old)["pinned"]);
    const std::string path = file();
    const std::string dir = path.substr(0, path.rfind('/'));
    for (size_t i = 1; i <= dir.size(); ++i)
        if (i == dir.size() || dir[i] == '/')
            ::mkdir(dir.substr(0, i).c_str(), 0755);
    const std::string tmp = path + ".files.tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        out << root.serialize(false);
    }
    std::rename(tmp.c_str(), path.c_str());
}

bool add(const std::vector<std::string>& paths)
{
    std::vector<std::string> items = read();
    bool changed = false;
    for (const std::string& p : paths)
        if (!p.empty() && std::find(items.begin(), items.end(), p) == items.end()) {
            items.push_back(p);
            changed = true;
        }
    if (changed)
        write(items);
    return changed;
}

void remove(const std::string& path)
{
    std::vector<std::string> items = read();
    items.erase(std::remove(items.begin(), items.end(), path), items.end());
    write(items);
}

static long long stamp()
{
    struct stat st {};
    if (::stat(file().c_str(), &st) != 0)
        return 0;
    return (long long)st.st_mtim.tv_sec * 1000000000LL + st.st_mtim.tv_nsec;
}

} // namespace shelf

const std::vector<std::string>& defaultTags()
{
    static const std::vector<std::string> tags = {"Work", "Important", "Project", "Design", "Family", "Trips",
                                                  "Finance"};
    return tags;
}

static ui::Color tagColor(const std::string& tag)
{
    const tags::TagColor c = tags::colorOf(tag);
    return {c.r, c.g, c.b, 255};
}

// ref-27's accent: the selected "Tags" button and chip.
static constexpr ui::Color kAccent {0xE8, 0x2C, 0x8C, 255};

TagBar::TagBar()
{
    setName("tagBar");
    m_tagsLabel = addChild<ui::Label>(tr("Tags"));
    m_tagsLabel->setWeight(600);
    m_collectLabel = addChild<ui::Label>(tr("Drag and Collect"));
    m_collectLabel->setWeight(600);
    reloadTags();
    m_namedChanged = tags::namedChanged().connect([this] { reloadTags(); });
}

TagBar::~TagBar() = default;

void TagBar::reloadTags()
{
    for (Chip& chip : m_chips)
        takeChild(chip.label);
    m_chips.clear();
    for (const std::string& tag : tags::named()) {
        auto* label = addChild<ui::Label>(tr(tag.c_str()));
        label->setWeight(500);
        m_chips.push_back({tag, label, {}});
    }
    m_hovered = m_pressed = -1;
    requestLayout();
    requestPaint();
}

void TagBar::askNewTag()
{
    if (m_newTag)
        return;
    m_newTag = std::make_unique<NewTagDialog>(window());
    m_newTag->onAccepted = [this](const std::string& name) {
        const std::vector<std::string> paths = selectedPaths ? selectedPaths() : std::vector<std::string> {};
        int changed = 0;
        for (const std::string& p : paths)
            changed += (!tags::has(tags::read(p), name) && tags::toggle(p, name)) ? 1 : 0;
        tags::remember(name);  // listed even when no file was selected
        if (notify)
            notify(format(tr("Tag “{tag}” added to {count} items"),
                          {{"tag", name}, {"count", std::to_string(changed)}}));
    };
    m_newTag->onDone = [this] {
        // A closed dialog window is gone; the object goes after this event.
        std::shared_ptr<NewTagDialog> gone(std::move(m_newTag));
        base::EventLoop::current()->post([gone] {});
    };
    m_newTag->show();
}

void TagBar::setCurrentTag(const std::string& tag)
{
    if (tag == m_current)
        return;
    m_current = tag;
    requestLayout();
    requestPaint();
}

void TagBar::setCollectOpen(bool open)
{
    if (open == m_collectOpen)
        return;
    m_collectOpen = open;
    requestLayout();
    requestPaint();
}

void TagBar::layout()
{
    const ui::Theme& theme = ui::Theme::current();
    const double width = geometry().width;
    // Row 1: the two buttons, centred. Row 2: the chips, centred.
    const auto measure = [](ui::Label* l) { return l->sizeHint(); };
    const ui::SizeF tags = measure(m_tagsLabel);
    const ui::SizeF collect = measure(m_collectLabel);
    const double bh = 30, iconRoom = 26, pad = 16;
    const double tagsW = std::ceil(tags.width) + iconRoom + pad * 2;
    const double collectW = std::ceil(collect.width) + iconRoom + pad * 2;
    double x = centeredStart(width, tagsW + 10 + collectW);
    m_tagsRect = {x, 4, tagsW, bh};
    m_collectRect = {x + tagsW + 10, 4, collectW, bh};
    const bool tagsOn = !m_current.empty();
    m_tagsLabel->setColor(tagsOn ? ui::Color {255, 255, 255, 255} : theme.text);
    m_collectLabel->setColor(m_collectOpen ? ui::Color {255, 255, 255, 255} : theme.text);
    m_tagsLabel->setGeometry({m_tagsRect.x + pad + iconRoom, m_tagsRect.y + centeredStart(bh, tags.height),
                              std::ceil(tags.width), tags.height});
    m_collectLabel->setGeometry({m_collectRect.x + pad + iconRoom,
                                 m_collectRect.y + centeredStart(bh, collect.height), std::ceil(collect.width),
                                 collect.height});

    const double ch = 28, dot = 12, gap = 8;
    double total = 0;
    std::vector<double> widths;
    for (Chip& chip : m_chips) {
        const ui::SizeF s = chip.label->sizeHint();
        const double w = 12 + dot + 7 + std::ceil(s.width) + 14;
        widths.push_back(w);
        total += w;
    }
    total += gap * double(m_chips.size() - 1);
    // Narrow windows show as many chips as fit.
    x = std::max(8.0, centeredStart(width, total));
    const double y = 4 + bh + 10;
    for (size_t i = 0; i < m_chips.size(); ++i) {
        Chip& chip = m_chips[i];
        const ui::SizeF s = chip.label->sizeHint();
        chip.rect = {x, y, widths[i], ch};
        const bool fits = x + widths[i] <= width - 8;
        chip.label->setVisible(fits);
        if (!fits)
            chip.rect = {};
        const bool on = chip.tag == m_current;
        chip.label->setColor(on ? ui::Color {255, 255, 255, 255} : theme.text);
        chip.label->setGeometry({x + 12 + dot + 7, y + centeredStart(ch, s.height), std::ceil(s.width), s.height});
        x += widths[i] + gap;
    }
}

void TagBar::paint(ui::Painter& painter)
{
    const ui::Theme& theme = ui::Theme::current();
    const ui::Color plate = theme.darkMode ? ui::Color {255, 255, 255, 30} : ui::Color {0, 0, 0, 18};
    const ui::Color hover = theme.darkMode ? ui::Color {255, 255, 255, 46} : ui::Color {0, 0, 0, 30};
    const ui::Color glyph = theme.text;
    const auto button = [&](const ui::RectF& r, bool on, int index) {
        painter.drawSmoothRectangle(r, r.height / 2, on ? kAccent : (m_hovered == index ? hover : plate));
    };
    // "Tags": a tag outline; "Drag and Collect": stacked layers.
    const bool tagsOn = !m_current.empty();
    button(m_tagsRect, tagsOn, 100);
    {
        const ui::Color c = tagsOn ? ui::Color {255, 255, 255, 255} : glyph;
        const double cx = m_tagsRect.x + 16 + 9, cy = m_tagsRect.y + m_tagsRect.height / 2;
        painter.drawRoundedRect({cx - 7, cy - 6, 14, 12}, {3, 0, ui::Corners::Circular}, {0, 0, 0, 0}, 1.6, c);
        painter.fillEllipse({cx - 4, cy - 2, 4, 4}, c);
    }
    button(m_collectRect, m_collectOpen, 101);
    {
        const ui::Color c = m_collectOpen ? ui::Color {255, 255, 255, 255} : glyph;
        const double cx = m_collectRect.x + 16 + 9, cy = m_collectRect.y + m_collectRect.height / 2;
        for (int i = 0; i < 3; ++i)
            painter.drawRoundedRect({cx - 7, cy - 6 + i * 4.0, 14, 5}, {2, 0, ui::Corners::Circular},
                                    {0, 0, 0, 0}, 1.3, c);
    }
    for (size_t i = 0; i < m_chips.size(); ++i) {
        const Chip& chip = m_chips[i];
        if (chip.rect.width <= 0)
            continue;
        const bool on = chip.tag == m_current;
        painter.drawSmoothRectangle(chip.rect, chip.rect.height / 2,
                                    on ? kAccent : (m_hovered == int(i) ? hover : plate));
        const ui::RectF d {chip.rect.x + 12, chip.rect.y + centeredStart(chip.rect.height, 12), 12, 12};
        if (on)
            painter.drawRoundedRect(d, {6, 0, ui::Corners::Circular}, {0, 0, 0, 0}, 2.5, {255, 255, 255, 255});
        else
            painter.fillEllipse(d, tagColor(chip.tag));
    }
}

int TagBar::hitAt(ui::PointF p) const
{
    if (m_tagsRect.contains(p))
        return 100;
    if (m_collectRect.contains(p))
        return 101;
    for (size_t i = 0; i < m_chips.size(); ++i)
        if (m_chips[i].rect.width > 0 && m_chips[i].rect.contains(p))
            return int(i);
    return -1;
}

void TagBar::pointerMove(const ui::PointerEvent& event)
{
    const int h = hitAt(event.position);
    if (h != m_hovered) {
        m_hovered = h;
        requestPaint();
    }
}

void TagBar::pointerLeave()
{
    m_hovered = -1;
    requestPaint();
}

void TagBar::pointerPress(const ui::PointerEvent& event)
{
    m_pressed = hitAt(event.position);
}

void TagBar::pointerRelease(const ui::PointerEvent& event)
{
    const int pressed = m_pressed;
    m_pressed = -1;
    if (pressed < 0 || pressed != hitAt(event.position))
        return;
    if (pressed == 101) {
        setCollectOpen(!m_collectOpen);
        if (onCollectToggled)
            onCollectToggled(m_collectOpen);
        return;
    }
    if (pressed == 100) {
        const std::vector<std::string> paths = selectedPaths ? selectedPaths() : std::vector<std::string> {};
        if (!paths.empty())
            showTagMenu({m_tagsRect.x, m_tagsRect.y});
        else if (onTagClicked)
            onTagClicked(m_current.empty() ? (m_chips.empty() ? std::string("Red") : m_chips.front().tag) : m_current);
        return;
    }
    if (onTagClicked)
        onTagClicked(m_chips[size_t(pressed)].tag);
}

void TagBar::showTagMenu(ui::PointF position)
{
    m_menu = std::make_unique<ui::Menu>();
    for (const std::string& tag : tags::named()) {
        m_menu->addItem(tr(tag.c_str()), [this, tag] {
            const std::vector<std::string> paths = selectedPaths ? selectedPaths() : std::vector<std::string> {};
            int changed = 0;
            for (const std::string& p : paths)
                changed += tags::toggle(p, tag) ? 1 : 0;
            if (notify)
                notify(format(tr("Tag “{tag}” toggled on {count} items"),
                              {{"tag", tr(tag.c_str())}, {"count", std::to_string(changed)}}));
        });
    }
    m_menu->addSeparator();
    m_menu->addItem(tr("New Tag…"), [this] { askNewTag(); });
    m_menu->popup(window(), mapToWindow(position));
}

CollectPanel::CollectPanel()
{
    setName("collectPanel");
    m_title = addChild<ui::Label>(tr("Drag and Collect"));
    m_title->setWeight(700);
    m_hint = addChild<ui::Label>(tr("Drop files here. They also show in the notch shelf."));
    m_hint->setWrap(true);
    m_hint->setFontSize(11);
    m_clear = addChild<ui::Label>(tr("Clear"));
    m_clear->setWeight(600);
    reload();
}

CollectPanel::~CollectPanel()
{
    *m_alive = false;
}

void CollectPanel::reload()
{
    const long long s = shelf::stamp();
    if (s == m_stamp)
        return;
    m_stamp = s;
    for (Row& row : m_rows)
        takeChild(row.name);
    m_rows.clear();
    for (const std::string& p : shelf::read()) {
        Row row;
        row.path = p;
        const size_t slash = p.rfind('/');
        row.name = addChild<ui::Label>(slash == std::string::npos ? p : p.substr(slash + 1));
        row.name->setElide(ui::Label::Elide::Middle);
        m_rows.push_back(row);
    }
    requestLayout();
    requestPaint();
}

double CollectPanel::preferredHeight() const
{
    return 16 + 22 + 34 + std::max<size_t>(m_rows.size(), 1) * 30 + 16;
}

void CollectPanel::layout()
{
    const ui::Theme& theme = ui::Theme::current();
    const double w = geometry().width;
    const ui::SizeF t = m_title->sizeHint();
    m_title->setColor(theme.text);
    m_title->setGeometry({16, 16, std::ceil(t.width), t.height});
    const ui::SizeF c = m_clear->sizeHint();
    m_clearRect = {w - 16 - std::ceil(c.width) - 20, 12, std::ceil(c.width) + 20, 26};
    m_clear->setColor(m_rows.empty() ? theme.disabledText : theme.text);
    m_clear->setGeometry({m_clearRect.x + 10, m_clearRect.y + centeredStart(26, c.height), std::ceil(c.width), c.height});
    m_hint->setColor(theme.disabledText);
    m_hint->setGeometry({16, 16 + 24, w - 32, 30});
    double y = 16 + 22 + 34;
    for (Row& row : m_rows) {
        row.rect = {10, y, w - 20, 26};
        row.remove = {w - 10 - 26, y, 26, 26};
        const ui::SizeF s = row.name->sizeHint();
        row.name->setColor(theme.text);
        row.name->setGeometry({10 + 30, y + centeredStart(26, s.height), w - 20 - 30 - 30, s.height});
        y += 30;
    }
}

void CollectPanel::paint(ui::Painter& painter)
{
    const ui::Theme& theme = ui::Theme::current();
    const ui::RectF all {0, 0, geometry().width, geometry().height};
    painter.drawShadow(all, 14, 12, {0, 0, 0, 60}, {0, 4});
    painter.drawSmoothRectangle(all, 14,
                                theme.darkMode ? ui::Color {40, 40, 46, 245} : ui::Color {250, 250, 252, 245}, 1,
                                m_dropping ? kAccent : (theme.darkMode ? ui::Color {255, 255, 255, 30} : ui::Color {0, 0, 0, 25}));
    const ui::Color plate = theme.darkMode ? ui::Color {255, 255, 255, 26} : ui::Color {0, 0, 0, 14};
    painter.drawSmoothRectangle(m_clearRect, 13, plate);
    for (const Row& row : m_rows) {
        // A document glyph and the remove cross.
        const double x = row.rect.x + 6, cy = row.rect.y + 13;
        painter.drawRoundedRect({x + 2, cy - 9, 14, 18}, {3, 0, ui::Corners::Circular}, {0, 0, 0, 0}, 1.4, theme.disabledText);
        painter.drawLine({row.remove.x + 9, row.remove.y + 9}, {row.remove.x + 17, row.remove.y + 17}, theme.disabledText, 1.5);
        painter.drawLine({row.remove.x + 17, row.remove.y + 9}, {row.remove.x + 9, row.remove.y + 17}, theme.disabledText, 1.5);
    }
    if (m_rows.empty()) {
        const ui::RectF zone {10, 16 + 22 + 34, all.width - 20, 26};
        painter.drawSmoothRectangle(zone, 8, plate);
    }
}

void CollectPanel::pointerRelease(const ui::PointerEvent& event)
{
    if (m_clearRect.contains(event.position) && !m_rows.empty()) {
        shelf::write({});
        reload();
        return;
    }
    for (const Row& row : m_rows) {
        if (row.remove.contains(event.position)) {
            shelf::remove(row.path);
            reload();
            return;
        }
        if (row.rect.contains(event.position)) {
            if (onOpen)
                onOpen(row.path);
            return;
        }
    }
}

bool CollectPanel::canDrop(const ui::DropOffer& offer) const
{
    return offer.hasMimeType("text/uri-list");
}

void CollectPanel::dragEnter(const ui::DragEvent& event)
{
    m_dropUrls.clear();
    m_dropping = true;
    requestPaint();
    event.offer->read("text/uri-list", [this, alive = m_alive](std::string data) {
        if (!*alive)
            return;
        ui::MimeData mime;
        mime.setData("text/uri-list", std::move(data));
        m_dropUrls = mime.urls();
    });
}

uint32_t CollectPanel::dragUpdate(const ui::DragEvent&)
{
    return ui::CopyAction;
}

void CollectPanel::dragLeave()
{
    m_dropping = false;
    requestPaint();
}

uint32_t CollectPanel::drop(const ui::DragEvent&)
{
    m_dropping = false;
    std::vector<std::string> paths;
    for (const std::string& url : m_dropUrls) {
        const std::string p = DirectoryLister::localPathForUrl(url);
        if (!p.empty())
            paths.push_back(p);
    }
    shelf::add(paths);
    reload();
    return paths.empty() ? ui::NoAction : ui::CopyAction;
}

} // namespace fm
