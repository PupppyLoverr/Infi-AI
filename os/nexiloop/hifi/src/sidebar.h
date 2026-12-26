// Hi-Fi: the sidebar. Spaces across the top, pinned tabs as tiles, the Space's tabs as rows
// (a sleeping tab is marked), New Tab, and what Hi-Fi is using in memory at the foot.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "chrome.h"
#include "ui/view.h"

namespace hifi {

struct SidebarTab
{
    std::string title;
    std::string host;
    bool pinned = false;
    bool sleeping = false;
    bool loading = false;
    bool operator==(const SidebarTab&) const = default;
};

struct SidebarSpace
{
    std::string id;
    std::string name;
    std::string color;
    bool agent = false;
    bool busy = false;     // an agent is acting in it now
    bool waiting = false;  // it waits on an approval
    bool operator==(const SidebarSpace&) const = default;
};

class Sidebar : public cutefish::ui::View
{
public:
    Sidebar();
    void setLook(const Palette& palette, const Metrics& metrics, bool compact, bool grain);
    void setSpaces(std::vector<SidebarSpace> spaces, int current);
    void setTabs(std::vector<SidebarTab> tabs, int current);
    void setFooter(std::string text);
    // The Browse | Agent switch: shown when the agent is available.
    void setAgent(bool available, bool open, bool waiting);
    // Where the address field sits, in the sidebar's coordinates (empty when compact).
    cutefish::ui::RectF fieldRect() const;
    // The room kept at the bottom right for the window's own buttons.
    static constexpr double kFooterButtons = 96;

    std::function<void(int)> onSpace;        // a Space chosen
    std::function<void()> onNewSpace;
    std::function<void(int)> onSpaceMenu;    // right click: close the Space
    std::function<void(int)> onTab;
    std::function<void(int)> onCloseTab;
    std::function<void(int)> onPinTab;       // right click: pin or unpin
    std::function<void()> onNewTab;
    std::function<void(bool)> onAgent;  // the switch was set to Agent (true) or Browse

    bool acceptsPointer() const override { return true; }

protected:
    void paint(cutefish::ui::Painter& painter) override;
    void pointerRelease(const cutefish::ui::PointerEvent& event) override;
    void hoverMove(const cutefish::ui::PointerEvent& event) override;
    void pointerLeave() override;
    bool scroll(const cutefish::ui::ScrollEvent& event) override;

private:
    struct Hit
    {
        enum Kind { None, Space, NewSpace, NextSpace, Tab, CloseTab, NewTab, Browse, Agent } kind = None;
        int index = -1;
        cutefish::ui::RectF rect;
    };
    Hit hitAt(cutefish::ui::PointF point) const;
    void rebuild();

    Palette m_palette;
    Metrics m_metrics;
    bool m_compact = false, m_grain = false;
    bool m_agent = false, m_agentOpen = false, m_agentWaiting = false;
    double m_top = 0, m_bottom = 0;
    std::vector<SidebarSpace> m_spaces;
    std::vector<SidebarTab> m_tabs;
    int m_space = 0, m_tab = 0;
    std::string m_footer;
    std::vector<Hit> m_hits;   // rebuilt by paint
    cutefish::ui::PointF m_hover {-1, -1};
    double m_scroll = 0, m_content = 0;
};

} // namespace hifi
