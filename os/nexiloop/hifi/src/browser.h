// Hi-Fi: one browser window. The sidebar (spaces, pinned tabs in folders, groups, tabs) on the
// left; the page, or a split of up to four, on the right; and what floats over them: the
// command bar, the recent-tab switcher, Peek, hover previews, find, permission and dialog
// cards, approval cards for agent steps, and the Take over bar of agent spaces.
//
// A private window has a session of its own that is never written down, one locked space whose
// pages keep nothing, and no agent can see or drive it.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "app.h"
#include "session.h"
#include "ui/view.h"
#include "ui/window.h"
#include "web_area.h"

namespace hifi {

class Sidebar;
class CommandBar;
class Switcher;
class CardStack;
class FindBar;
class Overlay;
class TakeoverBar;

class Browser : public cutefish::ui::View
{
public:
    Browser(cutefish::ui::Window& window, bool isPrivate);
    ~Browser() override;

    cutefish::ui::Window& window() const { return m_window; }
    bool isPrivate() const { return m_private; }
    Session& session();
    const Session& session() const;

    // ---- tabs
    int64_t current() const { return m_current; }
    WebArea* currentPage() const;
    WebArea* pageFor(int64_t tab) const;
    WebArea* ensurePage(int64_t tab, bool load = true);
    void activate(int64_t tab);
    int64_t openTab(const std::string& url, bool background = false, int64_t after = 0);
    void closeTab(int64_t tab);
    void reopenClosed();
    // An address or a question from the command bar or the new tab page.
    void navigate(const std::string& input, bool newTab);
    void ask(const std::string& question, bool withPage);
    void showSpace(const std::string& id);
    std::string currentSpace() const;
    bool spaceIsAgents(const std::string& id) const;
    // Leaves a tab that moved to another window, or went away.
    void forget(int64_t tab);
    // Keeps a page in this window (shelf); it is shown when its tab is.
    void adopt(WebArea* web);
    // The tabs on screen: the active one, or its split.
    std::vector<int64_t> shownTabs() const;
    bool shows(int64_t tab) const;

    // ---- what floats over the page
    void openCommandBar(bool newTab, const std::string& text = {});
    void openSwitcher(bool backwards);
    void peek(const std::string& url);
    void closePeek();
    bool peeking() const;
    void promotePeek();
    void showFind();
    // A line of text from the user (rename, new folder): the command bar asks for it.
    void askText(const std::string& title, const std::string& value, std::function<void(const std::string&)> done);
    void showToast(const std::string& text);
    void showPermission(WebArea* web, const WebArea::Permission& p);
    void showDialog(WebArea* web, const WebArea::Dialog& d);
    void showReview(const std::shared_ptr<PendingReview>& r);
    void reviewGone(uint64_t id);
    void openAskPanel(const std::string& conversation);
    void closeAskPanel();
    bool askPanelOpen() const;
    void hoverPreview(int64_t tab, double y);  // 0 hides it
    void hoverLink(const std::string& url);

    // ---- the sidebar
    void toggleSidebar();
    bool sidebarShown() const;
    void refresh();
    void applySettings();

    // ---- actions (keyboard shortcuts, menus, vim keys)
    void runAction(const std::string& action);
    // A key pressed anywhere in the window: true when it was one of Hi-Fi's shortcuts.
    bool shortcut(const cutefish::ui::KeyEvent& event);
    void splitWith(int64_t other);
    void zap();

    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;
    bool acceptsPointer() const override { return true; }
    void hoverMove(const cutefish::ui::PointerEvent& event) override;
    void pointerLeave() override;
    void pointerPress(const cutefish::ui::PointerEvent& event) override;
    bool keyPress(const cutefish::ui::KeyEvent& event) override;

private:
    friend class Sidebar;
    friend class App;
    void showPanes();
    void updateTitle();
    void pageChanged(int64_t tab);
    std::vector<cutefish::ui::RectF> paneRects(const cutefish::ui::RectF& area, size_t n, const std::string& layout) const;
    cutefish::ui::RectF contentRect() const;
    void setPeekPage(std::unique_ptr<WebArea> web);
    void pollPages();
    void removePage(WebArea* web);
    void scrollPage(const std::string& how);
    void followHints();

    cutefish::ui::Window& m_window;
    bool m_private;
    std::unique_ptr<Session> m_ownSession;     // private windows
    std::map<int64_t, WebArea*> m_ownPages;    // private windows
    int64_t m_current = 0;
    std::string m_space;

    Sidebar* m_sidebar = nullptr;
    cutefish::ui::View* m_shelf = nullptr;     // pages not on screen live here, hidden
    std::vector<cutefish::ui::View*> m_panes;  // up to four, each clipping its page to rounded corners
    TakeoverBar* m_takeover = nullptr;
    CardStack* m_cards = nullptr;
    FindBar* m_find = nullptr;
    CommandBar* m_command = nullptr;
    Switcher* m_switcher = nullptr;
    Overlay* m_overlay = nullptr;              // hover preview, link status, toasts
    cutefish::ui::View* m_peek = nullptr;      // Peek's card
    WebArea* m_peekPage = nullptr;
    cutefish::ui::View* m_askPanel = nullptr;
    WebArea* m_askPage = nullptr;
    bool m_sidebarHidden = false;  // toggled off
    bool m_sidebarReveal = false;  // hover mode, shown while the pointer is at the edge
    int m_revealTimer = -1;
    int m_titleTimer = -1;
    int m_pollTimer = -1;
};

} // namespace hifi
