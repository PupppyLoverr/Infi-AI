// nexiloop: Stage Manager.

#include "shell/stagemanager/stage_manager.h"

#include <algorithm>
#include <cstdio>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>

#include "base/event_loop.h"
#include "core/main_loop.h"
#include "shell/nexiloop/liquid_glass.h"
#include "shell/nexiloop/nexiloop_config.h"
#include "shell/screenshot/screen_grabber.h"
#include "shell/shell_window.h"
#include "ui/bitmap.h"
#include "ui/event.h"
#include "ui/painter.h"
#include "ui/view.h"
#include "wm/window.h"
#include "wm/window_manager.h"
#include "wm/window_state.h"

namespace cutefish::shell {

namespace {
StageManager *g_instance = nullptr;
const ui::Color kWhite = ui::Color::rgb(0xFFFFFF);
constexpr int kSlices = 24;
// How far the right edge recedes: its height over the left edge's.
constexpr double kTilt = 0.82;

bool writeCupertino(const std::string &file, const std::string &key, const std::string &value)
{
    const char *config = getenv("XDG_CONFIG_HOME");
    const char *home = getenv("HOME");
    const std::string dir = config && *config ? std::string(config) + "/cupertino"
                                              : std::string(home ? home : "") + "/.config/cupertino";
    std::error_code error;
    std::filesystem::create_directories(dir, error);
    const std::string path = dir + "/" + file;
    std::vector<std::string> lines;
    {
        std::ifstream in(path);
        std::string line;
        while (std::getline(in, line))
            lines.push_back(line);
    }
    bool found = false;
    for (std::string &line : lines) {
        const size_t eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        std::string name = line.substr(0, eq);
        name.erase(name.find_last_not_of(" \t") + 1);
        name.erase(0, name.find_first_not_of(" \t"));
        if (name == key) {
            line = key + " = " + value;
            found = true;
        }
    }
    if (!found)
        lines.push_back(key + " = " + value);
    std::ofstream out(path + ".tmp", std::ios::trunc);
    for (const std::string &line : lines)
        out << line << "\n";
    out.close();
    std::filesystem::rename(path + ".tmp", path, error);
    return !error;
}
} // namespace

class StageStripView final : public ui::View
{
public:
    explicit StageStripView(StageManager *manager)
        : m_manager(manager)
    {
        setName("stage-manager-strip");
    }

    bool acceptsPointer() const override { return true; }
    void pointerMove(const ui::PointerEvent &event) override { setHot(hit(event.position)); }
    void pointerLeave() override { setHot(-1); }
    void pointerPress(const ui::PointerEvent &event) override
    {
        const int index = hit(event.position);
        if (index >= 0) {
            core::mainLoop()->post([manager = m_manager, index] { manager->swapIn(size_t(index)); });
        }
    }

    static ui::RectF thumbRect(size_t index)
    {
        using S = StageManager;
        const double x = (S::kStripWidth - S::kThumbWidth) / 2.0;
        return {x, 8 + double(index) * (S::kThumbHeight + S::kStripGap + 14), double(S::kThumbWidth),
                double(S::kThumbHeight)};
    }

protected:
    void paint(ui::Painter &p) override
    {
        const auto &strip = m_manager->strip();
        for (size_t i = 0; i < strip.size(); ++i) {
            const auto &group = strip[i];
            const ui::RectF r = thumbRect(i);
            const bool hot = int(i) == m_hot;
            const double lift = hot ? 4 : 0;
            // A stack of cards behind the front one for an app with more windows.
            for (size_t back = std::min<size_t>(group.windows.size(), 3); back > 1; --back) {
                const double inset = double(back - 1) * 6;
                p.fillRoundedRect({r.x + inset + 6, r.y - inset - lift, r.width - 2 * inset - 4, r.height * 0.92}, 8,
                                  kWhite.withAlpha(0.18 + 0.06 * double(back)));
            }
            p.drawShadow({r.x + 4, r.y + 6 - lift, r.width - 12, r.height - 8}, 8, 10, ui::Color::rgb(0).withAlpha(0.45));
            if (group.slices.empty()) {
                drawPlaceholder(p, {r.x, r.y - lift, r.width, r.height}, group.app);
            } else {
                const double sliceWidth = r.width / double(group.slices.size());
                for (size_t s = 0; s < group.slices.size(); ++s) {
                    const double t = (double(s) + 0.5) / double(group.slices.size());
                    const double h = r.height * (1 - (1 - kTilt) * t);
                    p.drawImage(group.slices[s], {r.x + double(s) * sliceWidth, r.y - lift + (r.height - h) / 2,
                                                  sliceWidth + 0.6, h});
                }
            }
            if (hot)
                p.strokeRoundedRect({r.x - 2, r.y - lift - 2, r.width + 4, r.height + 4}, 9, kWhite.withAlpha(0.8), 2);
            std::string label = group.title.empty() ? group.app : group.title;
            if (group.windows.size() > 1)
                label += "  (" + std::to_string(group.windows.size()) + ")";
            nexiloop::TextDrawer::draw(p, label, {r.x - 10, r.y + r.height + 4, r.width + 20, 14}, 8.5, true,
                                       kWhite.withAlpha(0.95), nexiloop::Align::Center);
        }
    }

private:
    static void drawPlaceholder(ui::Painter &p, const ui::RectF &r, const std::string &app)
    {
        p.fillRoundedRect(r, 8, ui::Color::rgb(0x2C2C2E).withAlpha(0.92));
        p.fillRoundedRect({r.x, r.y, r.width, 16}, 8, ui::Color::rgb(0x3A3A3C));
        nexiloop::TextDrawer::draw(p, app, {r.x + 6, r.y + r.height / 2 - 8, r.width - 12, 16}, 9, false,
                                   kWhite.withAlpha(0.7), nexiloop::Align::Center);
    }

    int hit(const ui::PointF &point) const
    {
        for (size_t i = 0; i < m_manager->strip().size(); ++i) {
            ui::RectF r = thumbRect(i);
            r.height += 18;
            if (r.contains(point))
                return int(i);
        }
        return -1;
    }

    void setHot(int index)
    {
        if (index == m_hot)
            return;
        m_hot = index;
        requestPaint();
    }

    StageManager *m_manager;
    int m_hot = -1;
};

StageManager::StageManager(Shell *shell, std::unique_ptr<ScreenGrabber> grabber)
    : m_shell(shell)
    , m_grabber(std::move(grabber))
    , m_config(core::mainLoop())
    , m_picture(core::mainLoop())
{
    g_instance = this;
    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Panel);
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    m_window->setPanelBehavior(wm::PanelBehavior::WindowsCanCover);
    auto view = std::make_unique<StageStripView>(this);
    m_view = view.get();
    m_window->setContentView(std::move(view));

    wm::WindowManager *manager = shell->windowManager();
    m_subscriptions.push_back(manager->activeWindowChanged.connect([this](wm::Window *) {
        // After the activation has settled (a new window is placed first).
        core::mainLoop()->post([this] { arrange(); });
    }));
    m_subscriptions.push_back(manager->windowRemoved.connect([this](wm::Window *window) {
        const uint64_t id = window->id();
        m_offStage.erase(id);
        m_placed.erase(id);
        for (Group &group : m_strip)
            group.windows.erase(std::remove(group.windows.begin(), group.windows.end(), id), group.windows.end());
        m_strip.erase(std::remove_if(m_strip.begin(), m_strip.end(), [](const Group &g) { return g.windows.empty(); }),
                      m_strip.end());
        place();
    }));
    m_subscriptions.push_back(manager->outputsChanged.connect([this] { place(); }));
    m_subscriptions.push_back(manager->exclusiveZonesChanged.connect([this] { place(); }));

    // Off-stage windows are not drawn: the stage app's picture is kept fresh while it is on top,
    // so the strip shows how it looked when it left.
    m_picture.setInterval(std::chrono::seconds(4));
    m_picture.onTimeout = [this] { pictureStage(); };
    // The setting may change from Settings (dock.conf stage_manager) through settingsd.
    m_config.setInterval(std::chrono::seconds(1));
    m_config.onTimeout = [this] {
        const bool wanted = nexiloop::Config::instance().flag("WindowManager/StageManager", false);
        if (wanted != m_enabled)
            setEnabled(wanted);
    };
    m_config.start();
    setEnabled(nexiloop::Config::instance().flag("WindowManager/StageManager", false));
}

StageManager::~StageManager()
{
    if (g_instance == this)
        g_instance = nullptr;
}

StageManager *StageManager::instance()
{
    return g_instance;
}

void StageManager::setEnabled(bool enabled)
{
    if (enabled == m_enabled)
        return;
    m_enabled = enabled;
    // Kept for the next session and for Settings.
    const bool saved = nexiloop::Config::instance().flag("WindowManager/StageManager", false);
    if (saved != enabled)
        writeCupertino("dock.conf", "stage_manager", enabled ? "on" : "off");
    if (!enabled) {
        for (uint64_t id : m_offStage)
            if (wm::Window *window = m_shell->windowManager()->windowById(id))
                window->setPresentationHidden(false);
        m_offStage.clear();
        m_picture.stop();
        m_placed.clear();
        m_strip.clear();
        m_stageApp.clear();
        if (m_window->isShown())
            m_window->hide();
    } else {
        m_picture.start();
        arrange();
    }
    changed.emit();
}

bool StageManager::eligible(const wm::Window *window)
{
    return window && !window->isShellWindow() && !window->isPopup() && !window->transientParent() &&
           !window->skipTaskbar() && window->targetVisibility() && !window->state()->isMinimized();
}

std::string StageManager::appOf(const wm::Window *window)
{
    const std::string &app = window->applicationId();
    return app.empty() ? "window-" + std::to_string(window->id()) : app;
}

std::vector<std::string> StageManager::stripOrder(std::vector<std::string> strip, const std::string &stage,
                                                  const std::string &previous, size_t maximum)
{
    strip.erase(std::remove(strip.begin(), strip.end(), stage), strip.end());
    if (!previous.empty() && previous != stage) {
        strip.erase(std::remove(strip.begin(), strip.end(), previous), strip.end());
        strip.insert(strip.begin(), previous);
    }
    if (strip.size() > maximum)
        strip.resize(maximum);
    return strip;
}

base::Rect StageManager::stageBounds(const base::Rect &bounds, const base::Rect &area)
{
    const int left = area.x() + kStripWidth + 8;
    if (bounds.x() >= left)
        return bounds;
    const int room = area.x() + area.width() - left;
    const int width = std::min(bounds.width(), room - 8);
    return base::Rect(left, bounds.y(), std::max(1, width), bounds.height());
}

ui::Image StageManager::imageOf(const ui::Bitmap &bitmap)
{
    if (bitmap.isNull())
        return {};
    // Unpremultiplied 0xAARRGGBB, as Painter::drawImage takes it.
    const ui::Bitmap rgba = bitmap.converted(ui::Bitmap::Format::Rgba8888Premultiplied);
    ui::Image image(rgba.width(), rgba.height());
    for (int y = 0; y < rgba.height(); ++y) {
        const uint8_t *line = rgba.constScanLine(y);
        uint32_t *out = image.bits() + size_t(y) * rgba.width();
        for (int x = 0; x < rgba.width(); ++x) {
            const uint8_t *pixel = line + size_t(x) * 4;
            const uint32_t a = pixel[3];
            const auto channel = [a](uint32_t value) {
                return a ? std::min<uint32_t>(255, (value * 255 + a / 2) / a) : 0;
            };
            out[x] = a << 24 | channel(pixel[0]) << 16 | channel(pixel[1]) << 8 | channel(pixel[2]);
        }
    }
    return image;
}

std::vector<ui::Image> StageManager::tiltSlices(const ui::Image &image, int count)
{
    std::vector<ui::Image> slices;
    if (image.isNull() || count <= 0)
        return slices;
    for (int s = 0; s < count; ++s) {
        const int x0 = image.width() * s / count;
        const int x1 = std::max(x0 + 1, image.width() * (s + 1) / count);
        ui::Image slice(x1 - x0, image.height());
        for (int y = 0; y < image.height(); ++y)
            std::copy(image.bits() + size_t(y) * image.width() + x0, image.bits() + size_t(y) * image.width() + x1,
                      slice.bits() + size_t(y) * slice.width());
        slices.push_back(std::move(slice));
    }
    return slices;
}

void StageManager::leaveStage(wm::Window *window)
{
    const uint64_t id = window->id();
    if (m_offStage.count(id))
        return;
    m_offStage.insert(id);
    const auto hideIt = [this, id] {
        wm::Window *gone = m_shell->windowManager()->windowById(id);
        if (gone && m_enabled && m_offStage.count(id))
            gone->setPresentationHidden(true);
    };
    // A picture first, while it is still drawn; it leaves when the picture is in (or after 32 s).
    // The window is drawn offscreen on its own (not cut from the screen), so whatever covers it does
    // not matter; the read-back waits for an output frame, which under software rendering in a VM
    // (llvmpipe, one composition every few seconds) took up to 16 s in testing; on a GPU it is one frame.
    m_shell->windowManager()->runLater(std::chrono::milliseconds(32000), hideIt);
    if (!m_grabber) {
        hideIt();
        return;
    }
    const std::string app = appOf(window);
    m_grabber->grabWindowWithin(window, false, std::chrono::milliseconds(30000),
                                [this, app, hideIt](std::vector<ui::Bitmap> images) {
        const bool got = !images.empty() && !images.front().isNull();
        std::fprintf(stderr, "stage-manager: window picture of %s: %s\n", app.c_str(),
                     got ? "ok" : "none");
        if (got)
            setPicture(app, images.front());
        hideIt();
    });
}

void StageManager::setPicture(const std::string &app, const ui::Bitmap &shot)
{
    if (shot.isNull())
        return;
    const double scale = std::min(1.0, 2.0 * kThumbWidth / std::max(1, shot.width()));
    const ui::Bitmap small = shot.scaled(std::max(1, int(shot.width() * scale)), std::max(1, int(shot.height() * scale)));
    m_pictures[app] = imageOf(small);
    for (Group &group : m_strip)
        if (group.app == app) {
            group.thumbnail = m_pictures[app];
            group.slices = tiltSlices(group.thumbnail, kSlices);
        }
    if (m_view)
        m_view->requestPaint();
}

void StageManager::pictureStage()
{
    if (!m_enabled || !m_grabber)
        return;
    wm::Window *front = nullptr;
    for (wm::Window *window : m_shell->windowManager()->windows())
        if (window->isActive() && eligible(window))
            front = window;
    if (!front)
        return;
    const Shell::Output *output = m_shell->outputAt(front->bounds().center());
    if (!output)
        return;
    const std::string app = appOf(front);
    const base::Rect bounds = front->bounds();
    const base::Rect screen = output->bounds;
    const double scale = output->scale;
    m_grabber->grabOutputs({output->name}, false, [this, app, bounds, screen, scale](std::vector<ui::Bitmap> images) {
        if (images.empty() || images.front().isNull())
            return;
        const base::Rect part(int((bounds.x() - screen.x()) * scale), int((bounds.y() - screen.y()) * scale),
                              int(bounds.width() * scale), int(bounds.height() * scale));
        const ui::Bitmap cut = images.front().copy(part.intersected(images.front().rect()));
        if (!cut.isNull())
            setPicture(app, cut);
    });
}

void StageManager::arrange()
{
    if (!m_enabled)
        return;
    wm::WindowManager *manager = m_shell->windowManager();
    wm::Window *active = nullptr;
    for (wm::Window *window : manager->windows())
        if (window->isActive() && eligible(window))
            active = window;
    if (!active)
        return;
    const std::string stage = appOf(active);
    const std::string previous = m_stageApp;
    m_stageApp = stage;

    // Who is where.
    std::vector<std::pair<std::string, uint64_t>> others;
    for (wm::Window *window : manager->windows()) {
        if (!eligible(window))
            continue;
        if (appOf(window) == stage) {
            if (m_offStage.erase(window->id()))
                window->setPresentationHidden(false);
            // Clear of the strip, once per window.
            if (!m_placed.count(window->id()) && window->stateType() == wm::WindowStateType::Normal) {
                m_placed.insert(window->id());
                if (const Shell::Output *output = m_shell->outputAt(window->bounds().center())) {
                    const base::Rect moved = stageBounds(window->bounds(), m_shell->workArea(*output));
                    if (moved != window->bounds())
                        window->requestBounds(moved);
                }
            }
        } else {
            others.emplace_back(appOf(window), window->id());
        }
    }

    std::vector<std::string> order;
    for (const Group &group : m_strip)
        order.push_back(group.app);
    for (const auto &[app, id] : others)
        if (std::find(order.begin(), order.end(), app) == order.end() && app != previous)
            order.push_back(app);
    order = stripOrder(order, stage, previous, kMaxGroups);
    // Apps that fell off the end of the strip still leave the stage; they come back from the Dock.
    std::vector<Group> strip;
    for (const std::string &app : order) {
        Group group;
        group.app = app;
        for (const Group &old : m_strip)
            if (old.app == app) {
                group.thumbnail = old.thumbnail;
                group.slices = old.slices;
            }
        if (group.slices.empty()) {
            auto picture = m_pictures.find(app);
            if (picture != m_pictures.end()) {
                group.thumbnail = picture->second;
                group.slices = tiltSlices(group.thumbnail, kSlices);
            }
        }
        for (const auto &[other, id] : others)
            if (other == app) {
                group.windows.push_back(id);
                if (group.title.empty())
                    if (wm::Window *window = manager->windowById(id))
                        group.title = window->title();
            }
        if (!group.windows.empty())
            strip.push_back(std::move(group));
    }
    m_strip = std::move(strip);
    for (const auto &[app, id] : others)
        if (wm::Window *window = manager->windowById(id))
            leaveStage(window);
    place();
    m_shell->windowManager()->runLater(std::chrono::milliseconds(1500), [this] { pictureStage(); });
    changed.emit();
}

void StageManager::swapIn(size_t index)
{
    if (index >= m_strip.size())
        return;
    const std::vector<uint64_t> windows = m_strip[index].windows;
    wm::WindowManager *manager = m_shell->windowManager();
    for (uint64_t id : windows)
        if (wm::Window *window = manager->windowById(id)) {
            m_offStage.erase(id);
            window->setPresentationHidden(false);
        }
    for (auto it = windows.rbegin(); it != windows.rend(); ++it)
        if (wm::Window *window = manager->windowById(*it)) {
            window->activate();
            break;
        }
}

void StageManager::place()
{
    const auto &outputs = m_shell->outputs();
    if (!m_enabled || outputs.empty() || m_strip.empty()) {
        if (m_window->isShown())
            m_window->hide();
        return;
    }
    const base::Rect area = m_shell->workArea(outputs.front());
    const int height = int(m_strip.size()) * (kThumbHeight + kStripGap + 14) + 16;
    const int y = area.y() + std::max(8, (area.height() - height) / 2);
    m_window->setOutput(outputs.front().name);
    m_window->setGeometry(base::Rect(area.x(), y, kStripWidth, std::min(height, area.height())));
    if (!m_window->isShown())
        m_window->show();
    m_view->requestPaint();
}

} // namespace cutefish::shell
