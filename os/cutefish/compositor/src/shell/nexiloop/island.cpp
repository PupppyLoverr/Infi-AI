// Copyright 2026 nexiloop
// BSD-3-Clause

#include "shell/nexiloop/island.h"

#include "shell/clipboard/clipboard_history.h"
#include "shell/nexiloop/greetings.h"
#include "shell/shell_data.h"
#include "shell/shell_window.h"

#include "base/paths.h"
#include "core/main_loop.h"
#include "ui/button.h"
#include "ui/drag.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/theme.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <sys/statvfs.h>

namespace cutefish::shell {

namespace {

std::string readFile(const std::string &path)
{
    std::ifstream in(path);
    if (!in)
        return {};
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
}

std::string homeFile(const std::string &relative)
{
    const std::string home = base::paths::home();
    if (home.empty())
        return {};
    return home + "/" + relative;
}

std::string firstLines(const std::string &text, int limit)
{
    std::string out;
    int lines = 0;
    for (char c : text) {
        if (c == '\n') {
            if (++lines >= limit)
                break;
        }
        out.push_back(c);
    }
    return out;
}

} // namespace

const char *islandModeName(Island::Mode mode)
{
    switch (mode) {
    case Island::Mode::Idle: return "idle";
    case Island::Mode::Compact: return "compact";
    case Island::Mode::Music: return "music";
    case Island::Mode::Clipboard: return "clipboard";
    case Island::Mode::Shelf: return "shelf";
    case Island::Mode::Tools: return "tools";
    case Island::Mode::Calendar: return "calendar";
    case Island::Mode::Face: return "face";
    case Island::Mode::Widgets: return "widgets";
    case Island::Mode::Pomodoro: return "pomodoro";
    case Island::Mode::Storage: return "storage";
    case Island::Mode::Mixer: return "mixer";
    case Island::Mode::AiUsage: return "ai-usage";
    case Island::Mode::HudVolume: return "hud-volume";
    case Island::Mode::HudBrightness: return "hud-brightness";
    case Island::Mode::Recording: return "recording";
    case Island::Mode::Reply: return "reply";
    case Island::Mode::Approval: return "approval";
    }
    return "idle";
}

class Island::Page : public ui::View
{
public:
    Page(Island *island, Mode mode)
        : m_island(island)
        , m_mode(mode)
    {
        setName(std::string("island-") + islandModeName(mode));
        m_title = addChild<ui::Label>(titleFor(mode));
        m_title->setFontSize(15);
        m_title->setColor(ui::Color {20, 20, 24, 255});
        m_body = addChild<ui::Label>("");
        m_body->setFontSize(12);
        m_body->setColor(ui::Color {40, 40, 48, 230});
        if (mode == Mode::Shelf)
            setAcceptsDrops(true);
        if (mode == Mode::Approval) {
            addChoice("Allow", true);
            addChoice("Deny", false);
        } else if (mode == Mode::Reply) {
            auto *send = addChild<ui::Button>("Send reply");
            send->onClicked = [this] {
                m_island->m_replySent = true;
                refresh();
            };
            m_actions.push_back(send);
        } else if (mode == Mode::Pomodoro) {
            auto *toggle = addChild<ui::Button>("Start");
            toggle->onClicked = [this] {
                m_island->m_pomodoroRunning = !m_island->m_pomodoroRunning;
                refresh();
            };
            m_actions.push_back(toggle);
        } else if (mode == Mode::Tools) {
            addTool("Pomodoro", Mode::Pomodoro);
            addTool("Storage", Mode::Storage);
            addTool("Calendar", Mode::Calendar);
        }
        refresh();
    }

    void refresh()
    {
        const std::string text = m_island->pageText(m_mode);
        if (m_mode == Mode::Idle)
            m_title->setText("nL");
        else if (m_mode == Mode::Compact || m_mode == Mode::HudVolume || m_mode == Mode::HudBrightness
                 || m_mode == Mode::Recording)
            m_title->setText(text.empty() ? titleFor(m_mode) : text);
        else
            m_title->setText(titleFor(m_mode));
        m_body->setText(m_mode == Mode::Compact ? std::string() : text);
        if (!m_actions.empty() && m_mode == Mode::Pomodoro)
            m_actions.front()->setText(m_island->m_pomodoroRunning ? "Pause" : "Start");
        requestPaint();
    }

    bool acceptsPointer() const override { return m_mode == Mode::Idle || m_mode == Mode::Compact; }

protected:
    void layout() override
    {
        const double width = geometry().width;
        const double titleH = m_title->sizeHint().height;
        m_title->setGeometry({16, 14, std::max(0.0, width - 32), titleH});
        double y = 14 + titleH + 8;
        for (ui::Button *button : m_actions) {
            button->setGeometry({16, y, std::min(160.0, std::max(0.0, width - 32)), 28});
            y += 34;
        }
        m_body->setGeometry({16, y, std::max(0.0, width - 32), std::max(0.0, geometry().height - y - 12)});
    }

    void paint(ui::Painter &painter) override
    {
        const ui::RectF rect = localRect();
        const double radius = std::min(rect.height, rect.width) * 0.5;
        const bool expanded = rect.height > 80;
        painter.fillRoundedRect(rect, expanded ? 22 : radius, ui::Color {255, 255, 255, expanded ? 210 : 180});
        painter.strokeRoundedRect(rect.adjusted(1, 1, -1, -1), expanded ? 21 : radius - 1,
                                  ui::Color {255, 255, 255, 230}, 1);
        if (m_mode == Mode::Music) {
            const ui::RectF track {16, rect.height - 36, std::max(0.0, rect.width - 32), 6};
            painter.fillRoundedRect(track, 3, ui::Color {0, 0, 0, 40});
            ui::RectF played = track;
            played.width = track.width * scrub();
            painter.fillRoundedRect(played, 3, ui::Color {20, 20, 24, 220});
        } else if (m_mode == Mode::Face) {
            const double side = std::min(160.0, rect.width - 48);
            const ui::RectF dial {(rect.width - side) / 2, 70, side, side};
            painter.fillEllipse(dial, ui::Color {255, 255, 255, 230});
            painter.strokeRoundedRect(dial, side / 2, ui::Color {20, 20, 24, 180}, 2);
            const std::time_t now = std::time(nullptr);
            const std::tm local = *std::localtime(&now);
            const double cx = dial.x + side / 2;
            const double cy = dial.y + side / 2;
            const double hourA = (local.tm_hour % 12 + local.tm_min / 60.0) / 12.0 * 6.283185;
            const double minA = local.tm_min / 60.0 * 6.283185;
            painter.drawLine({cx, cy}, {cx + std::sin(hourA) * side * 0.28, cy - std::cos(hourA) * side * 0.28},
                             ui::Color {20, 20, 24, 255}, 3);
            painter.drawLine({cx, cy}, {cx + std::sin(minA) * side * 0.38, cy - std::cos(minA) * side * 0.38},
                             ui::Color {20, 20, 24, 255}, 2);
        } else if (m_mode == Mode::Recording) {
            painter.fillEllipse({18, 16, 12, 12}, ui::Color {220, 40, 50, 255});
        }
    }

    void pointerPress(const ui::PointerEvent &) override
    {
        if (m_mode == Mode::Idle || m_mode == Mode::Compact)
            m_island->setMode(Mode::Music);
    }

    bool canDrop(const ui::DropOffer &offer) const override
    {
        return m_mode == Mode::Shelf
                && (offer.hasMimeType("text/uri-list") || offer.hasMimeType("text/plain"));
    }

    uint32_t dragUpdate(const ui::DragEvent &) override { return ui::CopyAction; }

    uint32_t drop(const ui::DragEvent &event) override
    {
        if (!event.offer)
            return 0;
        const std::string mime = event.offer->hasMimeType("text/uri-list") ? "text/uri-list" : "text/plain";
        event.offer->read(mime, [this](std::string data) {
            if (data.empty())
                return;
            m_island->m_shelf.push_back(data);
            refresh();
        });
        return ui::CopyAction;
    }

private:
    static std::string titleFor(Mode mode)
    {
        switch (mode) {
        case Mode::Idle: return "nL";
        case Mode::Compact: return "nL";
        case Mode::Music: return "Music";
        case Mode::Clipboard: return "Clipboard";
        case Mode::Shelf: return "Shelf";
        case Mode::Tools: return "Tools";
        case Mode::Calendar: return "Calendar";
        case Mode::Face: return "Notch face";
        case Mode::Widgets: return "Widgets";
        case Mode::Pomodoro: return "Pomodoro";
        case Mode::Storage: return "Storage";
        case Mode::Mixer: return "Audio mixer";
        case Mode::AiUsage: return "AI usage";
        case Mode::HudVolume: return "Volume";
        case Mode::HudBrightness: return "Brightness";
        case Mode::Recording: return "Recording";
        case Mode::Reply: return "Reply";
        case Mode::Approval: return "Agent approval";
        }
        return "nL";
    }

    void addChoice(const char *label, bool allow)
    {
        auto *button = addChild<ui::Button>(label);
        button->onClicked = [this, allow] {
            m_island->m_approval = allow ? "allowed" : "denied";
            const std::string path = homeFile(".local/share/nexiloop/approval");
            if (!path.empty()) {
                std::filesystem::create_directories(std::filesystem::path(path).parent_path());
                std::ofstream out(path);
                out << m_island->m_approval << '\n';
            }
            refresh();
        };
        m_actions.push_back(button);
    }

    void addTool(const char *label, Mode mode)
    {
        auto *button = addChild<ui::Button>(label);
        button->onClicked = [this, mode] { m_island->setMode(mode); };
        m_actions.push_back(button);
    }

    double scrub() const
    {
        const std::string text = readFile(homeFile(".local/share/nexiloop/now-playing.txt"));
        std::istringstream in(text);
        std::string title, artist, position;
        std::getline(in, title);
        std::getline(in, artist);
        std::getline(in, position);
        try {
            return std::clamp(std::stod(position), 0.0, 1.0);
        } catch (...) {
            return 0;
        }
    }

    // Views do not expose a drop-accept flag; canDrop is enough when the
    // window routes offers to the topmost view. The method is kept so a
    // future toolkit hook has one place to flip.
    void setAcceptsDrops(bool) {}

    Island *m_island;
    Mode m_mode;
    ui::Label *m_title = nullptr;
    ui::Label *m_body = nullptr;
    std::vector<ui::Button *> m_actions;
};

class Island::Root : public ui::View
{
public:
    explicit Root(Island *island)
        : m_island(island)
    {
        setName("island-root");
    }

    Page *page(Mode mode)
    {
        auto &slot = m_pages[int(mode)];
        if (!slot) {
            slot = addChild<Page>(m_island, mode);
            slot->setVisible(false);
        }
        return slot;
    }

    bool hasPage(Mode mode) const { return m_pages[int(mode)] != nullptr; }

    void showOnly(Mode mode)
    {
        for (Page *page : m_pages) {
            if (page)
                page->setVisible(false);
        }
        Page *current = page(mode);
        current->setVisible(true);
        current->refresh();
        const base::Size size = m_island->sizeFor(mode);
        current->setGeometry({0, 0, double(size.width()), double(size.height())});
    }

    bool acceptsPointer() const override { return true; }

protected:
    void pointerEnter() override
    {
        if (m_island->mode() == Mode::Idle)
            m_island->setMode(Mode::Compact);
    }

    void pointerLeave() override
    {
        if (m_island->mode() == Mode::Compact)
            m_island->setMode(Mode::Idle);
    }

private:
    Island *m_island;
    std::array<Page *, int(Mode::Approval) + 1> m_pages {};
};

Island::Island(Shell *shell, ClipboardHistory *clipboard)
    : m_shell(shell)
    , m_clipboard(clipboard)
    , m_pomodoro(core::mainLoop())
{
    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Osd);
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    auto root = std::make_unique<Root>(this);
    m_root = root.get();
    m_window->setContentView(std::move(root));
    m_pomodoro.setInterval(std::chrono::seconds(1));
    m_pomodoro.onTimeout = [this] {
        if (!m_pomodoroRunning)
            return;
        if (m_pomodoroSeconds > 0)
            --m_pomodoroSeconds;
        else
            m_pomodoroRunning = false;
        if (m_mode == Mode::Pomodoro)
            showCurrent();
    };
    m_pomodoro.start();
    if (m_clipboard) {
        m_clipboardNotes.push_back(m_clipboard->model().modelReset.connect([this] {
            if (m_mode == Mode::Clipboard || m_mode == Mode::Compact)
                showCurrent();
        }));
    }
    m_outputs = shell->outputsChanged.connect([this] { place(); });
    setMode(Mode::Idle);
}

Island::~Island()
{
    m_clipboardNotes.clear();
    m_outputs.reset();
    m_pomodoro.stop();
    m_window.reset();
}

void Island::setMode(Mode mode)
{
    if (mode != Mode::Idle && mode != Mode::Compact)
        m_pinned = true;
    if (mode == Mode::Idle)
        m_pinned = false;
    m_mode = mode;
    showCurrent();
    place();
}

void Island::showCurrent()
{
    m_root->showOnly(m_mode);
    const base::Size size = sizeFor(m_mode);
    m_window->setSize(size);
    applyGlass();
    if (!m_window->isShown())
        m_window->show();
}

base::Size Island::sizeFor(Mode mode) const
{
    switch (mode) {
    case Mode::Idle: return {128, 36};
    case Mode::Compact: return {240, 36};
    case Mode::HudVolume:
    case Mode::HudBrightness:
    case Mode::Recording: return {220, 36};
    default: return {420, 460};
    }
}

int Island::radiusFor(Mode mode) const
{
    const base::Size size = sizeFor(mode);
    if (size.height() <= 36)
        return size.height() / 2;
    return 22;
}

void Island::applyGlass()
{
    const base::Size size = sizeFor(m_mode);
    const ui::Theme &theme = ui::Theme::current();
    render::GlassParams glass = popupGlass(0.96, 0.96, 0.97, 0.62);
    glass.rim = glassFixed(theme.rimWidth);
    if (theme.material == ui::Material::Normal) {
        glass.blurSigma = glassFixed(8);
        glass.displacement = 0;
    } else if (theme.material == ui::Material::Acrylic) {
        glass.blurSigma = glassFixed(3);
        glass.displacement = glassFixed(12);
    }
    m_window->setBackgroundBlur(base::Rect(0, 0, size.width(), size.height()), radiusFor(m_mode), glass);
}

void Island::place()
{
    const Shell::Output *output = m_shell->output({});
    const base::Size size = sizeFor(m_mode);
    if (!output) {
        m_window->setPosition({0, 4});
        return;
    }
    const int x = output->bounds.x() + std::max(0, (output->bounds.width() - size.width()) / 2);
    m_window->setPosition({x, output->bounds.y() + 4});
}

std::string Island::pageText(Mode mode) const
{
    switch (mode) {
    case Mode::Idle:
        return {};
    case Mode::Compact: {
        const int clips = m_clipboard ? m_clipboard->model().count() : 0;
        return "Music · Clip " + std::to_string(clips) + " · Rec";
    }
    case Mode::Music: {
        const std::string text = readFile(homeFile(".local/share/nexiloop/now-playing.txt"));
        if (text.empty())
            return "Nothing playing";
        return firstLines(text, 2);
    }
    case Mode::Clipboard: {
        if (!m_clipboard || m_clipboard->model().count() == 0)
            return "Clipboard is empty";
        std::string text;
        const int n = std::min(m_clipboard->model().count(), 8);
        for (int row = 0; row < n; ++row) {
            if (!text.empty())
                text.push_back('\n');
            text += m_clipboard->model().title(row);
        }
        return text;
    }
    case Mode::Shelf: {
        if (m_shelf.empty())
            return "Drag files in. Nothing on the shelf.";
        std::string text;
        for (const std::string &item : m_shelf) {
            if (!text.empty())
                text.push_back('\n');
            text += item;
        }
        return text;
    }
    case Mode::Tools:
        return "Open a tool. Each one is a page of this island.";
    case Mode::Calendar: {
        const std::time_t now = std::time(nullptr);
        const std::tm local = *std::localtime(&now);
        char buf[64];
        std::strftime(buf, sizeof buf, "%A %e %B %Y", &local);
        return buf;
    }
    case Mode::Face:
        return {};
    case Mode::Widgets: {
        const std::time_t now = std::time(nullptr);
        return std::string(nexiloop::greetingAt(now, nexiloop::setupFinished())) + "\n"
                + pageText(Mode::Storage);
    }
    case Mode::Pomodoro: {
        const int m = m_pomodoroSeconds / 60;
        const int s = m_pomodoroSeconds % 60;
        char buf[32];
        std::snprintf(buf, sizeof buf, "%02d:%02d", m, s);
        return buf;
    }
    case Mode::Storage: {
        struct statvfs st;
        if (statvfs("/", &st) != 0)
            return "Storage is unavailable";
        const double total = double(st.f_blocks) * double(st.f_frsize);
        const double free = double(st.f_bavail) * double(st.f_frsize);
        const double used = std::max(0.0, total - free);
        std::ostringstream out;
        out.setf(std::ios::fixed);
        out.precision(1);
        out << (used / 1e9) << " GB used, " << (free / 1e9) << " GB free";
        return out.str();
    }
    case Mode::Mixer:
        return firstLines(readFile("/proc/asound/cards"), 6).empty()
                ? std::string("No ALSA cards")
                : firstLines(readFile("/proc/asound/cards"), 6);
    case Mode::AiUsage: {
        const std::string text = readFile(homeFile(".local/share/nexiloop/ai-usage.txt"));
        return text.empty() ? std::string("No usage recorded") : firstLines(text, 8);
    }
    case Mode::HudVolume:
        return "Volume";
    case Mode::HudBrightness:
        return "Brightness";
    case Mode::Recording:
        return "Screen recording";
    case Mode::Reply:
        return m_replySent ? "Reply sent" : "Write back from the island";
    case Mode::Approval:
        if (m_approval.empty())
            return "An agent is waiting. Allow or deny.";
        return "Decision: " + m_approval;
    }
    return {};
}

} // namespace cutefish::shell
