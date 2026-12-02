// nexiloop: the gallery view's large preview (see galleryview.h).

#include "views/galleryview.h"

#include "core/dates.h"
#include "core/fileitem.h"
#include "core/thumbnails.h"
#include "model/foldermodel.h"
#include "ui/icon.h"
#include "ui/image_view.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "ui/window.h"
#include "views/folderview.h"

#include <algorithm>
#include <cmath>

namespace fm {

using namespace cutefish;

GalleryPreview::GalleryPreview(FolderModel& model)
    : m_model(model)
    , m_image(addChild<ui::ImageView>())
    , m_icon(addChild<ui::ThemeIcon>())
    , m_name(addChild<ui::Label>())
    , m_info(addChild<ui::Label>())
{
    m_image->setFillMode(ui::ImageView::FillMode::PreserveAspectFit);
    m_image->setAutoTransform(true);
    m_image->setSmooth(true);
    m_image->setVisible(false);
    m_name->setWeight(600);
    m_name->setFontSize(15);
    m_name->setTextAlignment(ui::Label::TextAlignment::Center);
    m_name->setElide(ui::Label::Elide::Middle);
    m_info->setFontSize(11.5);
    m_info->setTextAlignment(ui::Label::TextAlignment::Center);
    m_info->setColor(ui::Theme::current().disabledText);
    m_subscriptions.push_back(m_model.rowDataChanged.connect([this](int) { refresh(); }));
    m_subscriptions.push_back(m_model.countChanged.connect([this] { refresh(); }));
    m_subscriptions.push_back(m_model.selectionChanged.connect([this] { refresh(); }));
}

GalleryPreview::~GalleryPreview()
{
    *m_alive = false;
}

void GalleryPreview::attach(FolderView* view)
{
    m_view = view;
    m_viewSubscriptions.clear();
    if (view) {
        m_viewSubscriptions.push_back(view->currentIndexChanged.connect([this] { refresh(); }));
        if (m_autoSelect && view->currentIndex() < 0 && m_model.count() > 0)
            view->setCurrentIndex(0);
    }
    refresh();
}

void GalleryPreview::refresh()
{
    const int row = m_view ? m_view->currentRow() : -1;
    const FileItemPtr item = row >= 0 && row < m_model.count() ? m_model.item(row) : nullptr;
    if (m_autoSelect && !item && m_view && m_model.count() > 0 && row < 0) {
        // The folder has loaded since the view was attached: the gallery always shows something.
        m_view->setCurrentIndex(0);
        if (m_model.count() > 0 && !m_model.isSelected(0))
            m_model.setSelected(0);
        if (m_view->currentRow() >= 0)
            return;  // refresh() ran again from currentIndexChanged
    }
    if (!item) {
        m_path.clear();
        m_image->setVisible(false);
        m_icon->setVisible(false);
        m_name->setText(m_model.count() > 0 ? std::string(m_autoSelect ? "" : "No selection") : std::string("No items"));
        m_info->setText({});
        requestLayout();
        return;
    }
    const bool changed = item->path != m_path || item->modified != m_modified;
    m_path = item->path;
    m_modified = item->modified;
    m_name->setText(item->text());
    std::string info = item->typeDescription.empty() ? item->mimeType : item->typeDescription;
    if (!item->isDir)
        info += " · " + formatSize(item->size);
    if (item->modified > 0)
        info += " · " + dates::friendlyTime(item->modified);
    m_info->setText(info);
    m_icon->setIconName(item->iconName.empty() ? (item->isDir ? "folder" : "unknown") : item->iconName);
    if (changed) {
        m_isImage = item->mimeType.starts_with("image/") && item->isLocalFile();
        m_hasPicture = false;
        m_image->setVisible(false);
        if (m_isImage) {
            m_image->setSource(item->path);
            m_hasPicture = true;
            m_image->setVisible(true);
        } else if (row >= 0 && m_model.showsThumbnail(row)) {
            loadThumbnail();
        }
    }
    m_icon->setVisible(!m_hasPicture);
    requestLayout();
    requestPaint();
}

void GalleryPreview::loadThumbnail()
{
    const ui::Window* window = this->window();
    const double scale = window ? window->scale() : 1;
    const int size = int(std::min(1024.0, std::max(256.0, localRect().height * scale)));
    const auto apply = [this](const ui::Bitmap& bitmap) {
        const ui::Window* window = this->window();
        const ui::Bitmap image = bitmap.converted(ui::Bitmap::Format::Argb32Premultiplied);
        m_image->setPixels(image.width(), image.height(), reinterpret_cast<const uint32_t*>(image.bits()),
                           image.stride(), true, window ? window->scale() : 1);
        m_hasPicture = true;
        m_image->setVisible(true);
        m_icon->setVisible(false);
        requestLayout();
    };
    const ui::Bitmap cached = thumbnails::cached(m_path, m_modified, size, size);
    if (!cached.isNull()) {
        apply(cached);
        return;
    }
    const std::weak_ptr<bool> alive = m_alive;
    const std::string path = m_path;
    const int64_t modified = m_modified;
    thumbnails::load(path, modified, size, size, [this, alive, path, modified, apply](const ui::Bitmap& image) {
        if (alive.expired() || image.isNull() || path != m_path || modified != m_modified)
            return;
        apply(image);
    });
}

void GalleryPreview::layout()
{
    const ui::RectF r = localRect();
    const double textHeight = 52;
    const ui::RectF area {24, 16, std::max(0.0, r.width - 48), std::max(0.0, r.height - 16 - textHeight - 8)};
    m_image->setGeometry(area);
    const double icon = std::clamp(std::min(area.width, area.height) * 0.7, 48.0, 256.0);
    m_icon->setSize(icon);
    m_icon->setGeometry({area.x + (area.width - icon) / 2, area.y + (area.height - icon) / 2, icon, icon});
    m_name->setGeometry({24, r.height - textHeight - 4, std::max(0.0, r.width - 48), 24});
    m_info->setGeometry({24, r.height - textHeight + 22, std::max(0.0, r.width - 48), 18});
}

void GalleryPreview::paint(ui::Painter& painter)
{
    painter.fillRect(localRect(), ui::Theme::current().background);
}

} // namespace fm
