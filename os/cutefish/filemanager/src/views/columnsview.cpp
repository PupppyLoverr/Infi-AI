// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "views/columnsview.h"

#include "core/thumbnails.h"
#include "model/foldermodel.h"
#include "model/pathbarmodel.h"
#include "views/style.h"

#include "ui/color_provider.h"
#include "ui/icon.h"
#include "ui/icon_image.h"
#include "ui/image_view.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/theme.h"

#include <algorithm>
#include <cmath>

namespace fm {

class ColumnItemRow final : public ui::View
{
public:
    ColumnItemRow()
    {
        m_icon = addChild<ui::IconImage>();
        m_name = addChild<ui::Label>();
        m_name->setElide(ui::Label::Elide::Middle);
        m_chevron = addChild<ui::Label>("›");
        m_chevron->setFontSize(14);
        m_chevron->setTextAlignment(ui::Label::TextAlignment::Right);
    }

    ui::RectF labelBox() const { return m_name->geometry(); }

    void bind(const FolderModel& model, int index, bool dropTarget)
    {
        const FileItemPtr item = model.item(index);
        if (!item)
            return;
        m_selected = model.isSelected(index);
        m_dropTarget = dropTarget;
        const ui::Theme& theme = ui::Theme::current();
        const ui::Color fg = m_selected ? style::selectedTextColor() : theme.text;
        std::string icon = item->iconName;
        if (icon.empty() || ui::themeIconPath(icon, 64).empty())
            icon = item->isDir ? "folder" : "unknown";
        if (icon != m_icon->name())
            m_icon->setName(icon);
        m_name->setText(item->name);
        m_name->setColor(fg);
        m_chevron->setVisible(item->isDir);
        m_chevron->setColor(m_selected ? fg : theme.disabledText);
        requestLayout();
        requestPaint();
    }

protected:
    void layout() override
    {
        const ui::RectF r = localRect();
        m_icon->setGeometry({8, (r.height - 18) / 2, 18, 18});
        const double chevW = m_chevron->isVisible() ? 14.0 : 0.0;
        const double nameX = 32;
        const double lh = m_name->sizeHint().height;
        m_name->setGeometry({nameX, (r.height - lh) / 2, std::max(0.0, r.width - nameX - chevW - 8), lh});
        if (m_chevron->isVisible())
            m_chevron->setGeometry({r.width - 18, (r.height - 18) / 2, 12, 18});
    }

    void paint(ui::Painter& painter) override
    {
        const ui::Theme& theme = ui::Theme::current();
        if (m_selected)
            painter.drawRoundedRect(localRect(), {6, 0, ui::Corners::Circular}, theme.highlight);
        else if (m_dropTarget)
            painter.drawRoundedRect(localRect(), {6, 0, ui::Corners::Circular}, style::withAlpha(theme.highlight, 0.18), 1.5, theme.highlight);
    }

private:
    ui::IconImage* m_icon = nullptr;
    ui::Label* m_name = nullptr;
    ui::Label* m_chevron = nullptr;
    bool m_selected = false;
    bool m_dropTarget = false;
};

FolderColumnsView::FolderColumnsView(FolderModel& model)
    : FolderView(model)
{
    setName("FolderColumnsView");
    m_previewIcon = addChild<ui::IconImage>();
    m_previewThumb = addChild<ui::ImageView>();
    m_previewThumb->setFillMode(ui::ImageView::FillMode::PreserveAspectFit);
    m_previewThumb->setVisible(false);

    m_previewName = addChild<ui::Label>();
    m_previewName->setFontSize(14);
    m_previewName->setWeight(600);
    m_previewName->setTextAlignment(ui::Label::TextAlignment::Center);
    m_previewName->setElide(ui::Label::Elide::Middle);

    m_previewMeta = addChild<ui::Label>();
    m_previewMeta->setFontSize(11.5);
    m_previewMeta->setTextAlignment(ui::Label::TextAlignment::Center);
    m_previewMeta->setWrap(true);

    m_subs.push_back(model.urlChanged.connect([this] {
        m_inspectedRow = -1;
        updateAncestors();
        updatePreview();
        requestLayout();
        requestPaint();
    }));
    m_subs.push_back(model.selectionChanged.connect([this] {
        updatePreview();
        requestPaint();
    }));
    m_subs.push_back(model.listingCompleted.connect([this] {
        updateAncestors();
        updatePreview();
    }));
    updateAncestors();
    updatePreview();
}

FolderColumnsView::~FolderColumnsView()
{
    *m_alive = false;
}

FolderColumnsView::GeometryMetrics FolderColumnsView::metrics() const
{
    const double w = std::max(480.0, viewportWidth());
    GeometryMetrics g;
    g.ancestorW = std::clamp(w * 0.24, 130.0, 210.0);
    g.listX = g.ancestorW + 1;
    g.listW = std::clamp(w * 0.36, 200.0, 320.0);
    g.previewX = g.listX + g.listW + 1;
    g.previewW = std::max(140.0, w - g.previewX);
    return g;
}

double FolderColumnsView::rowHeight() const
{
    return std::max(28.0, std::round(style::fontHeight() + 12));
}

ui::RectF FolderColumnsView::rowRect(int index) const
{
    const GeometryMetrics g = metrics();
    return {g.listX + 6, topMargin() + index * rowHeight(), std::max(40.0, g.listW - 12), rowHeight()};
}

void FolderColumnsView::updateAncestors()
{
    for (ui::Label* lbl : m_ancestorLabels) {
        auto taken = takeChild(lbl);
        (void)taken;
    }
    m_ancestorLabels.clear();
    m_ancestorUrls.clear();
    const std::vector<Crumb> crumbs = pathCrumbs(model().url());
    const ui::Theme& theme = ui::Theme::current();
    for (size_t i = 0; i < crumbs.size(); ++i) {
        auto* lbl = addChild<ui::Label>(crumbs[i].name);
        lbl->setElide(ui::Label::Elide::Middle);
        const bool current = (i + 1 == crumbs.size());
        lbl->setWeight(current ? 600 : 400);
        lbl->setColor(current ? theme.highlight : theme.text);
        m_ancestorLabels.push_back(lbl);
        m_ancestorUrls.push_back(crumbs[i].path);
    }
    requestLayout();
}

void FolderColumnsView::updatePreview()
{
    const ui::Theme& theme = ui::Theme::current();
    int target = currentIndex();
    if (target < 0 || target >= model().count()) {
        for (int i = 0; i < model().count(); ++i) {
            if (model().isSelected(i)) {
                target = i;
                break;
            }
        }
    }
    if (target < 0 && model().count() > 0)
        target = 0;
    m_inspectedRow = target;

    const FileItemPtr item = (target >= 0) ? model().item(target) : nullptr;
    if (!item) {
        m_previewIcon->setVisible(false);
        m_previewThumb->setVisible(false);
        m_previewName->setText(model().count() == 0 ? "Empty Folder" : "No Selection");
        m_previewMeta->setText({});
        m_previewName->setColor(theme.text);
        m_previewMeta->setColor(theme.disabledText);
        return;
    }

    std::string icon = item->iconName;
    if (icon.empty() || ui::themeIconPath(icon, 128).empty())
        icon = item->isDir ? "folder" : "unknown";
    m_previewIcon->setName(icon);
    m_previewIcon->setVisible(true);
    m_previewThumb->setVisible(false);
    m_previewName->setText(item->name);
    m_previewName->setColor(theme.text);
    m_previewMeta->setColor(theme.disabledText);
    const std::string kind = model().fileTypeText(target);
    const std::string size = model().fileSizeText(target);
    const std::string date = model().modifiedDateText(target);
    std::string meta = kind;
    if (!size.empty())
        meta += "\n" + size;
    if (!date.empty())
        meta += "\n" + date;
    m_previewMeta->setText(meta);

    if (model().showsThumbnail(target)) {
        const std::string key = item->path + "#" + std::to_string(item->modified);
        auto applyPreview = [this](const ui::Bitmap& bmp) {
            const ui::Bitmap img = bmp.converted(ui::Bitmap::Format::Argb32Premultiplied);
            m_previewThumb->setPixels(img.width(), img.height(),
                                      reinterpret_cast<const uint32_t*>(img.bits()),
                                      img.stride(), true, 1);
            m_previewThumb->setVisible(true);
            m_previewIcon->setVisible(false);
        };
        const ui::Bitmap cached = thumbnails::cached(item->path, item->modified, 256, 256);
        if (!cached.isNull()) {
            m_previewKey = key;
            applyPreview(cached);
        } else if (key != m_previewKey) {
            m_previewKey = key;
            const std::weak_ptr<bool> alive(m_alive);
            thumbnails::load(item->path, item->modified, 256, 256,
                             [this, alive, key, applyPreview](const ui::Bitmap& bmp) {
                                 if (alive.expired() || key != m_previewKey || bmp.isNull())
                                     return;
                                 applyPreview(bmp);
                                 requestLayout();
                             });
        }
    } else {
        m_previewKey.clear();
    }
    requestLayout();
}

void FolderColumnsView::stateChanged()
{
    updatePreview();
    FolderView::stateChanged();
}

void FolderColumnsView::layout()
{
    FolderView::layout();
    const GeometryMetrics g = metrics();
    const double h = viewportHeight();
    double y = topMargin() + 6;
    for (ui::Label* lbl : m_ancestorLabels) {
        const double lh = lbl->sizeHint().height;
        lbl->setGeometry({g.ancestorX + 14, y, std::max(0.0, g.ancestorW - 22), lh});
        y += 28;
    }

    const double px = g.previewX + 20;
    const double pw = std::max(40.0, g.previewW - 40);
    const double art = std::clamp(std::min(pw - 24, (h - topInset()) * 0.36), 64.0, 140.0);
    const double py = topInset() + std::max(28.0, (h - topInset() - art - 92) * 0.35);
    const ui::RectF artRect {g.previewX + (g.previewW - art) / 2, py, art, art};
    m_previewIcon->setGeometry(artRect);
    m_previewThumb->setGeometry(artRect);
    const double nh = m_previewName->sizeHint().height;
    m_previewName->setGeometry({px, py + art + 16, pw, nh});
    m_previewMeta->setGeometry({px, py + art + 22 + nh, pw, 72});
}

void FolderColumnsView::paint(ui::Painter& painter)
{
    const GeometryMetrics g = metrics();
    const double h = geometry().height;
    const ui::Color divider = style::textAlpha(0.10);
    painter.fillRect({g.ancestorW, topInset(), 1, h - topInset()}, divider);
    painter.fillRect({g.listX + g.listW, topInset(), 1, h - topInset()}, divider);
}

void FolderColumnsView::updateItems()
{
    View* content = contentView();
    const double rh = rowHeight();
    const int count = model().count();
    const double top = scrollPosition().y - topMargin();
    const double bottom = top + geometry().height;
    const int first = std::clamp(int(std::floor(top / rh)), 0, count);
    const int last = std::clamp(int(std::ceil(bottom / rh)), 0, count);

    for (auto it = m_rows.begin(); it != m_rows.end();) {
        if (it->first < first || it->first >= last) {
            it->second->setVisible(false);
            m_spare.push_back(it->second);
            it = m_rows.erase(it);
        } else {
            ++it;
        }
    }
    for (int i = first; i < last; ++i) {
        ColumnItemRow* row;
        if (const auto found = m_rows.find(i); found != m_rows.end()) {
            row = found->second;
        } else if (!m_spare.empty()) {
            row = m_spare.back();
            m_spare.pop_back();
            row->setVisible(true);
            m_rows.emplace(i, row);
        } else {
            row = content->addChild<ColumnItemRow>();
            m_rows.emplace(i, row);
        }
        row->setGeometry(rowRect(i));
        row->bind(model(), i, dropTargetIndex() == i);
    }
}

double FolderColumnsView::minimumContentHeight() const
{
    return std::max(geometry().height, topMargin() + model().count() * rowHeight() + bottomMargin());
}

int FolderColumnsView::indexAt(ui::PointF content) const
{
    const GeometryMetrics g = metrics();
    if (content.x < g.listX + 6 || content.x > g.listX + g.listW - 6)
        return -1;
    const double y = content.y - topMargin();
    if (y < 0)
        return -1;
    const int idx = int(std::floor(y / rowHeight()));
    return idx < model().count() ? idx : -1;
}

bool FolderColumnsView::hitsItem(int index, ui::PointF content) const
{
    return indexAt(content) == index;
}

int FolderColumnsView::dropRowAt(ui::PointF content) const
{
    const int index = indexAt(content);
    if (index < 0)
        return -1;
    const FileItemPtr item = model().item(index);
    return item && item->isDir ? index : -1;
}

void FolderColumnsView::rectangleSelect(const ui::RectF& band)
{
    const double rh = rowHeight();
    std::vector<int> indices;
    const int first = std::max(0, int(std::floor((band.y - topMargin()) / rh)));
    const int last = std::min(model().count() - 1, int(std::floor((band.y + band.height - topMargin()) / rh)));
    for (int i = first; i <= last; ++i)
        indices.push_back(i);
    applyRectangleSelection(indices);
}

std::optional<ui::RectF> FolderColumnsView::labelRect(int index) const
{
    const auto found = m_rows.find(index);
    if (found == m_rows.end())
        return std::nullopt;
    const ui::RectF rr = rowRect(index);
    const ui::RectF lb = found->second->labelBox();
    const ui::PointF origin = fromContent({rr.x + lb.x, rr.y + lb.y});
    return ui::RectF {origin.x, origin.y, lb.width, lb.height};
}

void FolderColumnsView::revealIndex(int index)
{
    if (index < 0 || index >= model().count())
        return;
    const ui::RectF r = rowRect(index);
    const double top = scrollPosition().y + topMargin();
    const double bottom = scrollPosition().y + geometry().height - bottomMargin();
    if (r.y < top)
        setContentY(r.y - topMargin());
    else if (r.y + r.height > bottom)
        setContentY(r.y + r.height - geometry().height + bottomMargin());
}

bool FolderColumnsView::navigate(const ui::KeyEvent& event)
{
    if (model().count() == 0 || isRenaming())
        return false;
    int next = -1;
    switch (event.key) {
    case ui::key::Up:
        next = std::max(0, (keyboardIndex(false) == -1 ? 0 : keyboardIndex(false) - 1));
        break;
    case ui::key::Down:
        next = std::min(model().count() - 1, keyboardIndex(true) + 1);
        break;
    case ui::key::Home:
        next = 0;
        break;
    case ui::key::End:
        next = model().count() - 1;
        break;
    case ui::key::Left:
        model().up();
        return true;
    default:
        return false;
    }
    setAnchorIndex(next);
    setCurrentIndex(next);
    updateSelection(event.modifiers);
    revealIndex(next);
    return true;
}

std::optional<ui::RectF> FolderColumnsView::dragRect(int index) const
{
    return rowRect(index);
}

void FolderColumnsView::paintDragItem(int, ui::Painter&, const ui::RectF&)
{
}

void FolderColumnsView::forEachItemView(const std::function<void(int index, ui::View* item)>& visit) const
{
    for (const auto& [index, row] : m_rows)
        visit(index, row);
}

void FolderColumnsView::retranslate()
{
    FolderView::retranslate();
    updatePreview();
}

} // namespace fm
