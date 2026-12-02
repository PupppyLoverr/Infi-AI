// nexiloop: the gallery view's large preview of the current item, above a strip of the folder's
// items (FolderPage puts an icon grid one row high under it).

#pragma once

#include "core/common.h"
#include "base/signal.h"
#include "ui/view.h"

#include <memory>
#include <string>
#include <vector>

namespace cutefish::ui {
class ImageView;
class Label;
class ThemeIcon;
}

namespace fm {

class FolderModel;
class FolderView;

class GalleryPreview : public ui::View
{
public:
    explicit GalleryPreview(FolderModel& model);
    ~GalleryPreview() override;

    // The view whose current item is shown.
    void attach(FolderView* view);
    void refresh();

protected:
    void layout() override;
    void paint(ui::Painter& painter) override;

private:
    void loadThumbnail();

    FolderModel& m_model;
    FolderView* m_view = nullptr;
    ui::ImageView* m_image;
    ui::ThemeIcon* m_icon;
    ui::Label* m_name;
    ui::Label* m_info;
    std::string m_path;
    int64_t m_modified = 0;
    bool m_isImage = false;
    bool m_hasPicture = false;
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
    std::vector<base::Subscription> m_subscriptions;
    std::vector<base::Subscription> m_viewSubscriptions;
};

} // namespace fm
