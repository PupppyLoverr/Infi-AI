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

class ColumnItemRow;

// Miller-style multi-column view: ancestor breadcrumbs on the left, the current
// directory's items in the active middle column, and a live preview + metadata
// inspector on the right.
class FolderColumnsView : public FolderView
{
public:
    explicit FolderColumnsView(FolderModel& model);
    ~FolderColumnsView() override;

    void revealIndex(int index) override;
    void retranslate() override;
    double topMargin() const { return topInset() + 6; }
    double bottomMargin() const { return 6 + bottomInset(); }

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
    struct GeometryMetrics {
        double ancestorX = 0;
        double ancestorW = 160;
        double listX = 161;
        double listW = 260;
        double previewX = 422;
        double previewW = 240;
    };

    GeometryMetrics metrics() const;
    ui::RectF rowRect(int index) const;
    double rowHeight() const;
    void updatePreview();
    void updateAncestors();

    ui::IconImage* m_previewIcon = nullptr;
    ui::ImageView* m_previewThumb = nullptr;
    ui::Label* m_previewName = nullptr;
    ui::Label* m_previewMeta = nullptr;
    std::vector<ui::Label*> m_ancestorLabels;
    std::vector<std::string> m_ancestorUrls;
    std::map<int, ColumnItemRow*> m_rows;
    std::vector<ColumnItemRow*> m_spare;
    int m_inspectedRow = -1;
    std::string m_previewKey;
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
    std::vector<base::Subscription> m_subs;
};

} // namespace fm
