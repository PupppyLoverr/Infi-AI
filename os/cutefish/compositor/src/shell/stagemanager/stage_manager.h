// nexiloop: Stage Manager. The active app's windows stay on the stage; every other app's windows
// leave it and wait in a strip on the left as tilted thumbnails, grouped by app. Clicking a
// thumbnail (or activating one of its windows from the Dock or the switcher) swaps it onto the stage.

#ifndef CUTEFISH_SHELL_STAGEMANAGER_STAGE_MANAGER_H_
#define CUTEFISH_SHELL_STAGEMANAGER_STAGE_MANAGER_H_

#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "base/geometry.h"
#include "base/signal.h"
#include "base/timer.h"
#include "shell/shell.h"
#include "ui/image.h"

namespace cutefish::ui {
class Bitmap;
}

namespace cutefish::wm {
class Window;
}

namespace cutefish::shell {

class ScreenGrabber;
class ShellWindow;
class StageStripView;

class StageManager : public Component
{
public:
    static constexpr int kStripWidth = 172;
    static constexpr int kThumbWidth = 132;
    static constexpr int kThumbHeight = 92;
    static constexpr int kStripGap = 26;
    static constexpr size_t kMaxGroups = 5;

    struct Group {
        std::string app;
        std::string title;
        std::vector<uint64_t> windows;
        ui::Image thumbnail;
        // Vertical slices of the thumbnail, narrowed towards the right edge: the tilt.
        std::vector<ui::Image> slices;
    };

    StageManager(Shell *shell, std::unique_ptr<ScreenGrabber> grabber);
    ~StageManager() override;

    // The one in this compositor, for the Control Center tile.
    static StageManager *instance();

    bool isEnabled() const { return m_enabled; }
    void setEnabled(bool enabled);

    const std::vector<Group> &strip() const { return m_strip; }
    const std::string &stageApp() const { return m_stageApp; }
    // Brings the strip group onto the stage.
    void swapIn(size_t group);

    // The strip, most recent first: `previous` goes to the front, `stage` leaves it.
    static std::vector<std::string> stripOrder(std::vector<std::string> strip, const std::string &stage,
                                               const std::string &previous, size_t maximum);
    // A stage window moved clear of the strip when it overlaps it, kept inside the area.
    static base::Rect stageBounds(const base::Rect &bounds, const base::Rect &area);
    // The thumbnail's slices for the tilt.
    static std::vector<ui::Image> tiltSlices(const ui::Image &image, int count);
    static ui::Image imageOf(const ui::Bitmap &bitmap);

    base::Signal<> changed;

private:
    static bool eligible(const wm::Window *window);
    static std::string appOf(const wm::Window *window);
    void arrange();
    void leaveStage(wm::Window *window);
    void place();
    // A picture of the stage app's front window, cut from the screen while it is on top.
    void pictureStage();
    void setPicture(const std::string &app, const ui::Bitmap &shot);

    Shell *m_shell;
    std::unique_ptr<ScreenGrabber> m_grabber;
    std::unique_ptr<ShellWindow> m_window;
    StageStripView *m_view = nullptr;
    bool m_enabled = false;
    std::string m_stageApp;
    std::vector<Group> m_strip;
    std::set<uint64_t> m_offStage;
    std::set<uint64_t> m_placed;
    base::Timer m_config;
    base::Timer m_picture;
    std::map<std::string, ui::Image> m_pictures;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace cutefish::shell

#endif // CUTEFISH_SHELL_STAGEMANAGER_STAGE_MANAGER_H_
