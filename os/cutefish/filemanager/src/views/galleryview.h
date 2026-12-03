// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "views/folderview.h"

#include <map>
#include <string>
#include <vector>

namespace cutefish::ui {
class IconImage;
class ImageView;
class Label;
}

namespace fm {

class GalleryFilmTile;

// Finder Gallery View: a large hero preview stage + file metadata caption above
// a scrollable grid/filmstrip of folder items.
class FolderGalleryView : public FolderView
{
public:
    explicit FolderGalleryView(FolderModel& model);
    ~FolderGalleryView() override;

    void revealIndex(int index) override;
    void retranslate() override;
    double topMargin() const;
    double bottomMargin() const { return 12 + bottomInset(); }

protected:
    int indexAt(ui::PointF content) const override;
    bool hitsItem(int index, ui::PointF content) const override;
    int dropRowAt(ui::PointF content) const override;
    void rectangleSelect(const ui::RectF& band) override;
    std::optional<ui::RectF> labelRect(int index) const override;
    void updateItems() override;
    bool navigate(const ui::KeyEvent& event) override;
    double minimumContentHeight() const override;
    std::optional<ui::RectF> dragRect(int index) const override;
    void paintDragItem(int index, ui::Painter& painter, const ui::RectF& rect) override;
    void forEachItemView(const std::function<void(int index, ui::View* item)>& visit) const override;
    void layout() override;
    void paint(ui::Painter& painter) override;
    void stateChanged() override;

private:
    int columns() const;
    double stageHeight() const;
    ui::RectF tileRect(int index) const;
    void updateHero();

    ui::IconImage* m_heroIcon = nullptr;
    ui::ImageView* m_heroThumb = nullptr;
    ui::Label* m_heroTitle = nullptr;
    ui::Label* m_heroMeta = nullptr;
    std::map<int, GalleryFilmTile*> m_tiles;
    std::vector<GalleryFilmTile*> m_spare;
    std::string m_heroKey;
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
    std::vector<base::Subscription> m_subs;
};

} // namespace fm
