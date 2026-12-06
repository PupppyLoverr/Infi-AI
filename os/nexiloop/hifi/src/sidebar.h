// Hi-Fi: the sidebar. From the top: the window's buttons and back/forward/reload, the address
// of the page (a click opens the command bar), then the space's pinned tabs in their folders,
// "New Tab", the tabs (some in tinted groups), and at the bottom the spaces.
//
// Tabs are dragged to reorder them, onto a folder or the pinned area to pin them, onto a group
// to join it, onto a space to move them. A secondary click opens the tab's menu.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "ui/geometry.h"
#include "ui/view.h"

namespace cutefish::ui {
class Menu;
}

namespace hifi {

class Browser;

class Sidebar : public cutefish::ui::View
{
public:
    explicit Sidebar(Browser* browser);
    ~Sidebar() override;

    static constexpr double kWidth = 248;
    void rebuild();

    void paint(cutefish::ui::Painter& painter) override;
    bool acceptsPointer() const override { return true; }
    void pointerPress(const cutefish::ui::PointerEvent& event) override;
    void pointerMove(const cutefish::ui::PointerEvent& event) override;
    void pointerRelease(const cutefish::ui::PointerEvent& event) override;
    void hoverMove(const cutefish::ui::PointerEvent& event) override;
    void pointerLeave() override;
    bool scroll(const cutefish::ui::ScrollEvent& event) override;
    void layout() override { rebuild(); }

private:
    enum class Kind { Controls, Address, PinnedHeader, Folder, Tab, NewTab, GroupHeader, Divider, Empty };
    struct Row
    {
        Kind kind;
        int64_t tab = 0;
        std::string id;   // folder or group
        int depth = 0;
        cutefish::ui::RectF rect;
        bool pinned = false;
    };
    enum class Hit { None, Row, Close, Mute, Chevron, WindowClose, WindowMin, WindowMax, Back, Forward, Reload, Space, AddSpace,
                     Downloads, Archive, Agents, Clear, Ask, Boost };
    struct HitResult
    {
        Hit hit = Hit::None;
        int row = -1;
        std::string space;
    };

    HitResult hitTest(cutefish::ui::PointF p) const;
    void tabMenu(int64_t tab, cutefish::ui::PointF at);
    void folderMenu(const std::string& folder, cutefish::ui::PointF at);
    void groupMenu(const std::string& group, cutefish::ui::PointF at);
    void spaceMenu(const std::string& space, cutefish::ui::PointF at);
    void areaMenu(cutefish::ui::PointF at, bool pinned);
    void drop(int64_t tab, cutefish::ui::PointF p);
    void addFolderRows(const std::string& space, const std::string& parent, int depth, double& y);
    void addTabRow(int64_t tab, int depth, double& y, bool pinned);
    cutefish::ui::RectF listRect() const;
    cutefish::ui::RectF spacesRect() const;
    std::vector<std::pair<std::string, cutefish::ui::RectF>> spaceButtons() const;

    Browser* m_browser;
    std::vector<Row> m_rows;
    double m_scroll = 0;
    double m_contentHeight = 0;
    int m_hover = -1;
    Hit m_hoverHit = Hit::None;
    std::string m_hoverSpace;
    int m_press = -1;
    cutefish::ui::PointF m_pressAt;
    bool m_dragging = false;
    int64_t m_dragTab = 0;
    cutefish::ui::PointF m_dragAt;
    int m_previewTimer = -1;
    std::unique_ptr<cutefish::ui::Menu> m_menu;
    double m_swipe = 0;
};

} // namespace hifi
