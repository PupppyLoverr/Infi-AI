// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "views/galleryview.h"

#include "core/thumbnails.h"
#include "model/foldermodel.h"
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

static constexpr double kTileW = 88;
static constexpr double kTileH = 92;
static constexpr double kTileGap = 10;

class GalleryFilmTile final : public ui::View
{
public:
    GalleryFilmTile()
    {
        m_icon = addChild<ui::IconImage>();
        m_name = addChild<ui::Label>();
        m_name->setFontSize(11);
        m_name->setTextAlignment(ui::Label::TextAlignment::Center);
        m_name->setElide(ui::Label::Elide::Middle);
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
        std::string icon = item->iconName;
        if (icon.empty() || ui::themeIconPath(icon, 64).empty())
            icon = item->isDir ? "folder" : "unknown";
        if (icon != m_icon->name())
            m_icon->setName(icon);
        m_name->setText(item->name);
        m_name->setColor(m_selected ? style::selectedTextColor() : theme.text);
        requestLayout();
        requestPaint();
    }

protected:
    void layout() override
    {
        const ui::RectF r = localRect();
        m_icon->setGeometry({(r.width - 44) / 2, 8, 44, 44});
        m_name->setGeometry({4, 58, r.width - 8, 26});
    }

    void paint(ui::Painter& painter) override
    {
        const ui::Theme& theme = ui::Theme::current();
        if (m_selected)
            painter.drawRoundedRect(localRect(), {10, 0, ui::Corners::Circular}, theme.highlight);
        else if (m_dropTarget)
            painter.drawRoundedRect(localRect(), {10, 0, ui::Corners::Circular}, style::withAlpha(theme.highlight, 0.16), 2, theme.highlight);
        else
            painter.drawRoundedRect(localRect(), {10, 0, ui::Corners::Circular}, style::textAlpha(0.04));
    }

private:
    ui::IconImage* m_icon = nullptr;
    ui::Label* m_name = nullptr;
    bool m_selected = false;
    bool m_dropTarget = false;
};

FolderGalleryView::FolderGalleryView(FolderModel& model)
    : FolderView(model)
{
    setName("FolderGalleryView");
    m_heroIcon = addChild<ui::IconImage>();
    m_heroThumb = addChild<ui::ImageView>();
    m_heroThumb->setFillMode(ui::ImageView::FillMode::PreserveAspectFit);
    m_heroThumb->setVisible(false);

    m_heroTitle = addChild<ui::Label>();
    m_heroTitle->setFontSize(16);
    m_heroTitle->setWeight(700);
    m_heroTitle->setTextAlignment(ui::Label::TextAlignment::Center);
    m_heroTitle->setElide(ui::Label::Elide::Middle);

    m_heroMeta = addChild<ui::Label>();
    m_heroMeta->setFontSize(12);
    m_heroMeta->setTextAlignment(ui::Label::TextAlignment::Center);

    m_subs.push_back(model.urlChanged.connect([this] {
        updateHero();
        requestPaint();
    }));
    m_subs.push_back(model.selectionChanged.connect([this] { updateHero(); }));
    m_subs.push_back(model.listingCompleted.connect([this] { updateHero(); }));
    updateHero();
}

FolderGalleryView::~FolderGalleryView()
{
    *m_alive = false;
}

double FolderGalleryView::stageHeight() const
{
    return std::clamp((viewportHeight() - topInset() - bottomInset()) * 0.56, 170.0, 340.0);
}

double FolderGalleryView::topMargin() const
{
    return topInset() + stageHeight() + 14;
}

int FolderGalleryView::columns() const
{
    return std::max(1, int(std::floor((viewportWidth() - 24 + kTileGap) / (kTileW + kTileGap))));
}

ui::RectF FolderGalleryView::tileRect(int index) const
{
    const int cols = columns();
    const double totalW = cols * kTileW + (cols - 1) * kTileGap;
    const double startX = std::max(12.0, (viewportWidth() - totalW) / 2);
    const int col = index % cols;
    const int row = index / cols;
    return {startX + col * (kTileW + kTileGap), topMargin() + row * (kTileH + kTileGap), kTileW, kTileH};
}

void FolderGalleryView::updateHero()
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

    const FileItemPtr item = (target >= 0) ? model().item(target) : nullptr;
    if (!item) {
        m_heroIcon->setVisible(false);
        m_heroThumb->setVisible(false);
        m_heroTitle->setText(model().count() == 0 ? "Empty Folder" : "Gallery View");
        m_heroMeta->setText({});
        m_heroTitle->setColor(theme.text);
        return;
    }

    std::string icon = item->iconName;
    if (icon.empty() || ui::themeIconPath(icon, 128).empty())
        icon = item->isDir ? "folder" : "unknown";
    m_heroIcon->setName(icon);
    m_heroIcon->setVisible(true);
    m_heroThumb->setVisible(false);
    m_heroTitle->setText(item->name);
    m_heroTitle->setColor(theme.text);
    m_heroMeta->setColor(theme.disabledText);
    const std::string kind = model().fileTypeText(target);
    const std::string size = model().fileSizeText(target);
    const std::string date = model().modifiedDateText(target);
    m_heroMeta->setText(kind + (size.empty() ? "" : "  ·  " + size) + (date.empty() ? "" : "  ·  " + date));

    if (model().showsThumbnail(target)) {
        const std::string key = item->path + "#" + std::to_string(item->modified);
        auto applyHero = [this](const ui::Bitmap& bmp) {
            const ui::Bitmap img = bmp.converted(ui::Bitmap::Format::Argb32Premultiplied);
            m_heroThumb->setPixels(img.width(), img.height(),
                                   reinterpret_cast<const uint32_t*>(img.bits()),
                                   img.stride(), true, 1);
            m_heroThumb->setVisible(true);
            m_heroIcon->setVisible(false);
        };
        const ui::Bitmap cached = thumbnails::cached(item->path, item->modified, 384, 256);
        if (!cached.isNull()) {
            m_heroKey = key;
            applyHero(cached);
        } else if (key != m_heroKey) {
            m_heroKey = key;
            const std::weak_ptr<bool> alive(m_alive);
            thumbnails::load(item->path, item->modified, 384, 256,
                             [this, alive, key, applyHero](const ui::Bitmap& bmp) {
                                 if (alive.expired() || key != m_heroKey || bmp.isNull())
                                     return;
                                 applyHero(bmp);
                                 requestLayout();
                             });
        }
    } else {
        m_heroKey.clear();
    }
    requestLayout();
}

void FolderGalleryView::stateChanged()
{
    updateHero();
    FolderView::stateChanged();
}

void FolderGalleryView::layout()
{
    FolderView::layout();
    const double w = viewportWidth();
    const double sh = stageHeight();
    const double top = topInset() + 12;
    const double art = std::clamp(sh - 78, 64.0, 200.0);
    m_heroIcon->setGeometry({(w - art) / 2, top, art, art});
    m_heroThumb->setGeometry({std::max(32.0, (w - 360) / 2), top, std::min(360.0, w - 64), art});
    m_heroTitle->setGeometry({24, top + art + 10, std::max(40.0, w - 48), 22});
    m_heroMeta->setGeometry({24, top + art + 34, std::max(40.0, w - 48), 18});
}

void FolderGalleryView::paint(ui::Painter& painter)
{
    const double w = geometry().width;
    const double sh = stageHeight();
    const ui::RectF card {16, topInset() + 6, std::max(80.0, w - 32), sh - 4};
    painter.drawRoundedRect(card, {14, 0, ui::Corners::Circular}, style::textAlpha(0.03), 1, style::textAlpha(0.09));
}

void FolderGalleryView::updateItems()
{
    View* content = contentView();
    const int cols = columns();
    const int count = model().count();
    const double step = kTileH + kTileGap;
    const double top = scrollPosition().y - topMargin();
    const double bottom = top + geometry().height;
    const int firstRow = std::max(0, int(std::floor(top / step)));
    const int lastRow = std::max(firstRow, int(std::ceil(bottom / step)));
    const int first = std::clamp(firstRow * cols, 0, count);
    const int last = std::clamp(lastRow * cols, 0, count);

    for (auto it = m_tiles.begin(); it != m_tiles.end();) {
        if (it->first < first || it->first >= last) {
            it->second->setVisible(false);
            m_spare.push_back(it->second);
            it = m_tiles.erase(it);
        } else {
            ++it;
        }
    }
    for (int i = first; i < last; ++i) {
        GalleryFilmTile* tile;
        if (const auto found = m_tiles.find(i); found != m_tiles.end()) {
            tile = found->second;
        } else if (!m_spare.empty()) {
            tile = m_spare.back();
            m_spare.pop_back();
            tile->setVisible(true);
            m_tiles.emplace(i, tile);
        } else {
            tile = content->addChild<GalleryFilmTile>();
            m_tiles.emplace(i, tile);
        }
        tile->setGeometry(tileRect(i));
        tile->bind(model(), i, dropTargetIndex() == i);
    }
}

double FolderGalleryView::minimumContentHeight() const
{
    const int cols = columns();
    const int rows = (model().count() + cols - 1) / cols;
    return std::max(geometry().height, topMargin() + rows * (kTileH + kTileGap) + bottomMargin());
}

int FolderGalleryView::indexAt(ui::PointF content) const
{
    for (int i = 0; i < model().count(); ++i) {
        if (tileRect(i).contains(content))
            return i;
    }
    return -1;
}

bool FolderGalleryView::hitsItem(int index, ui::PointF content) const
{
    return index >= 0 && index < model().count() && tileRect(index).contains(content);
}

int FolderGalleryView::dropRowAt(ui::PointF content) const
{
    const int index = indexAt(content);
    if (index < 0)
        return -1;
    const FileItemPtr item = model().item(index);
    return item && item->isDir ? index : -1;
}

void FolderGalleryView::rectangleSelect(const ui::RectF& band)
{
    std::vector<int> indices;
    for (int i = 0; i < model().count(); ++i) {
        const ui::RectF r = tileRect(i);
        if (r.x < band.x + band.width && r.x + r.width > band.x
            && r.y < band.y + band.height && r.y + r.height > band.y)
            indices.push_back(i);
    }
    applyRectangleSelection(indices);
}

std::optional<ui::RectF> FolderGalleryView::labelRect(int index) const
{
    const auto found = m_tiles.find(index);
    if (found == m_tiles.end())
        return std::nullopt;
    const ui::RectF tr = tileRect(index);
    const ui::RectF lb = found->second->labelBox();
    const ui::PointF origin = fromContent({tr.x + lb.x, tr.y + lb.y});
    return ui::RectF {origin.x, origin.y, lb.width, lb.height};
}

void FolderGalleryView::revealIndex(int index)
{
    if (index < 0 || index >= model().count())
        return;
    const ui::RectF r = tileRect(index);
    const double top = scrollPosition().y + topMargin();
    const double bottom = scrollPosition().y + geometry().height - bottomMargin();
    if (r.y < top)
        setContentY(r.y - topMargin());
    else if (r.y + r.height > bottom)
        setContentY(r.y + r.height - geometry().height + bottomMargin());
}

bool FolderGalleryView::navigate(const ui::KeyEvent& event)
{
    if (model().count() == 0 || isRenaming())
        return false;
    const int cols = columns();
    int cur = keyboardIndex(true);
    if (cur < 0)
        cur = 0;
    int next = cur;
    switch (event.key) {
    case ui::key::Left:
        next = std::max(0, cur - 1);
        break;
    case ui::key::Right:
        next = std::min(model().count() - 1, cur + 1);
        break;
    case ui::key::Up:
        next = std::max(0, cur - cols);
        break;
    case ui::key::Down:
        next = std::min(model().count() - 1, cur + cols);
        break;
    case ui::key::Home:
        next = 0;
        break;
    case ui::key::End:
        next = model().count() - 1;
        break;
    default:
        return false;
    }
    setAnchorIndex(next);
    setCurrentIndex(next);
    updateSelection(event.modifiers);
    revealIndex(next);
    return true;
}

std::optional<ui::RectF> FolderGalleryView::dragRect(int index) const
{
    return tileRect(index);
}

void FolderGalleryView::paintDragItem(int, ui::Painter&, const ui::RectF&)
{
}

void FolderGalleryView::forEachItemView(const std::function<void(int index, ui::View* item)>& visit) const
{
    for (const auto& [index, tile] : m_tiles)
        visit(index, tile);
}

void FolderGalleryView::retranslate()
{
    FolderView::retranslate();
    updateHero();
}

} // namespace fm
