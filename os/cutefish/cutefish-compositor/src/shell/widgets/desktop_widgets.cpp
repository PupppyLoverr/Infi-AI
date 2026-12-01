// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "shell/widgets/desktop_widgets.h"

#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <sys/statvfs.h>
#include <sys/sysinfo.h>

#include "base/dbus.h"
#include "shell/shell_data.h"
#include "shell/shell_window.h"
#include "ui/label.h"
#include "ui/painter.h"

namespace cutefish::shell {

namespace {
constexpr int kWidth = 338;
constexpr int kHeight = 176;
constexpr int kMargin = 18;

std::string bytes(double v)
{
    static const char *units[] = {"MB", "GB", "TB"};
    v /= 1024 * 1024;
    int unit = 0;
    while (v >= 1024 && unit < 2) { v /= 1024; ++unit; }
    char text[64];
    snprintf(text, sizeof(text), v >= 10 ? "%.0f %s" : "%.1f %s", v, units[unit]);
    return text;
}

int batteryPercent()
{
    namespace fs = std::filesystem;
    std::error_code ec;
    for (const auto &entry : fs::directory_iterator("/sys/class/power_supply", ec)) {
        std::ifstream in(entry.path()/"capacity");
        int value = -1;
        if (in >> value) return value;
    }
    return -1;
}

double rootUsed()
{
    struct statvfs s {};
    if (statvfs("/", &s) != 0 || !s.f_blocks) return 0;
    return 1.0 - double(s.f_bavail) / double(s.f_blocks);
}
} // namespace

class DesktopWidgets::Board : public ui::View
{
public:
    Board()
    {
        m_clock = addChild<ui::Label>();
        m_clock->setFontSize(22);
        m_clock->setWeight(700);
        m_clock->setColor(ui::Color{246,248,252,255});
        for (int i = 0; i < 4; ++i) {
            m_titles[i] = addChild<ui::Label>();
            m_titles[i]->setFontSize(10.5);
            m_titles[i]->setWeight(650);
            m_titles[i]->setColor(ui::Color{183,194,210,230});
            m_values[i] = addChild<ui::Label>();
            m_values[i]->setFontSize(12);
            m_values[i]->setWeight(600);
            m_values[i]->setColor(ui::Color{246,248,252,245});
        }
        refresh();
    }

    bool acceptsPointer() const override { return true; }
    void pointerPress(const ui::PointerEvent&) override { refresh(); }

    void refresh()
    {
        std::time_t now = std::time(nullptr);
        std::tm tm = *std::localtime(&now);
        char text[64];
        std::strftime(text, sizeof(text), "%H:%M  ·  %a %-d %b", &tm);
        m_clock->setText(text);
        static const char *titles[] = {"MEMORY", "STORAGE", "BATTERY", "SESSION"};
        const std::string values[] = {memoryText(), storageText(), batteryText(), sessionText()};
        for (int i = 0; i < 4; ++i) {
            const double x = i % 2 ? 174 : 14;
            const double y = i / 2 ? 118 : 62;
            m_titles[i]->setText(titles[i]);
            m_titles[i]->setGeometry({x + 9, y + 7, 132, 14});
            m_values[i]->setText(values[i]);
            m_values[i]->setGeometry({x + 9, y + 22, 132, 15});
        }
        requestPaint();
    }

    void paint(ui::Painter &p) override
    {
        const ui::RectF b = localRect();
        p.drawSmoothRectangle(b, 24, {10, 13, 20, 190}, 1.0, {255,255,255,42});
        drawCard(p, {14, 62, 150, 46}, memoryLevel(), ui::Color{51,133,255,255});
        drawCard(p, {174, 62, 150, 46}, rootUsed(), ui::Color{48,209,88,255});
        drawCard(p, {14, 118, 150, 46}, batteryLevel() / 100.0, ui::Color{255,159,10,255});
        drawCard(p, {174, 118, 150, 46}, 0.35, ui::Color{191,90,242,255});
    }

private:
    static double memoryLevel()
    {
        struct sysinfo info {};
        if (sysinfo(&info) != 0 || !info.totalram) return 0;
        double used = double(info.totalram - info.freeram - info.bufferram) / info.totalram;
        return std::clamp(used, 0.0, 1.0);
    }
    static std::string memoryText()
    {
        struct sysinfo info {};
        if (sysinfo(&info) != 0) return "unavailable";
        double unit = info.mem_unit;
        return bytes((info.totalram - info.freeram - info.bufferram) * unit) + " / " + bytes(info.totalram * unit);
    }
    static std::string storageText()
    {
        struct statvfs s {};
        if (statvfs("/", &s) != 0) return "unavailable";
        return bytes((s.f_blocks - s.f_bavail) * s.f_frsize) + " / " + bytes(s.f_blocks * s.f_frsize);
    }
    static int batteryLevel()
    {
        int value = batteryPercent();
        return value < 0 ? 0 : value;
    }
    static std::string batteryText()
    {
        int value = batteryPercent();
        return value < 0 ? "AC power" : std::to_string(value) + "%";
    }
    static std::string sessionText()
    {
        struct sysinfo info {};
        if (sysinfo(&info) != 0) return "running";
        return std::to_string(info.uptime / 3600) + "h " + std::to_string((info.uptime / 60) % 60) + "m uptime";
    }

    void drawCard(ui::Painter &p, const ui::RectF &r, double level, ui::Color color)
    {
        p.fillRoundedRect(r, 14.0, ui::Color{255,255,255,18});
        p.fillRoundedRect({r.x + 8, r.y + r.height - 9, r.width - 16, 4}, 2.0, ui::Color{255,255,255,35});
        p.fillRoundedRect({r.x + 8, r.y + r.height - 9, (r.width - 16) * std::clamp(level, 0.0, 1.0), 4}, 2.0, color);
    }

    ui::Label *m_clock = nullptr;
    ui::Label *m_titles[4] = {};
    ui::Label *m_values[4] = {};
};

DesktopWidgets::DesktopWidgets(Shell *shell)
    : m_shell(shell)
{
    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Desktop);
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    m_window->setInputRegion(base::Region());
    auto board = std::make_unique<Board>();
    m_board = board.get();
    m_window->setContentView(std::move(board));
    m_timer.setSingleShot(false);
    m_timer.setInterval(std::chrono::seconds(5));
    m_timer.onTimeout = [this] { if (m_board) m_board->refresh(); };
    m_outputs = m_shell->outputsChanged.connect([this] { relayout(); });
    relayout();
    m_window->show();
    m_timer.start();
}

DesktopWidgets::~DesktopWidgets()
{
    m_timer.stop();
    if (m_service && m_shell->bus()) m_shell->bus()->releaseName("org.nexiloop.DesktopWidgets");
    m_service.reset();
    m_window.reset();
}

bool DesktopWidgets::registerService()
{
    if (m_service) return true;
    if (!m_shell->bus()) return false;
    auto object = std::make_unique<base::dbus::Object>(m_shell->bus(), "/DesktopWidgets", "org.nexiloop.DesktopWidgets");
    object->addMethod("Show", [this] { setVisible(true); });
    object->addMethod("Hide", [this] { setVisible(false); });
    object->addMethod("Toggle", [this] { setVisible(!m_visible); });
    if (!object->publish() || !m_shell->bus()->requestName("org.nexiloop.DesktopWidgets", base::dbus::Connection::DoNotQueue))
        return false;
    m_service = std::move(object);
    return true;
}

void DesktopWidgets::setVisible(bool visible)
{
    m_visible = visible;
    visible ? m_window->show() : m_window->hide();
}

void DesktopWidgets::relayout()
{
    const Shell::Output *output = m_shell->output({});
    if (!output) return;
    const int x = output->bounds.x() + output->bounds.width() - kWidth - kMargin;
    const int y = output->bounds.y() + 48;
    m_window->setGeometry({x, y, kWidth, kHeight});
    m_window->setBackgroundBlur({0, 0, kWidth, kHeight}, 24, popupGlass(0.05, 0.07, 0.1, 0.58));
}

} // namespace cutefish::shell
