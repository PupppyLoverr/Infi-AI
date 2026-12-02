// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/island/island.h"

#include <sys/statvfs.h>

#include <algorithm>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "base/dbus.h"
#include "base/logging.h"
#include "core/main_loop.h"
#include "shell/nexiloop/liquid_glass.h"
#include "shell/nexiloop/nexiloop_config.h"
#include "shell/shell_data.h"
#include "shell/shell_window.h"
#include "ui/event.h"
#include "ui/painter.h"
#include "ui/view.h"
#include "wm/window.h"

namespace cutefish::shell {

namespace dbus = base::dbus;
namespace fs = std::filesystem;
using nexiloop::Align;
using nexiloop::TextDrawer;

static const base::LogCategory cfIsland("nexiloop.shell.island");

static constexpr ui::Color kWhite = ui::Color::rgb(0xFFFFFF);
static constexpr ui::Color kBlack = ui::Color::rgb(0x000000);
static constexpr ui::Color kAccent = ui::Color::rgb(0x3B82F6);
static constexpr ui::Color kGreen = ui::Color::rgb(0x34C759);
static constexpr ui::Color kRed = ui::Color::rgb(0xFF453A);
static constexpr ui::Color kOrange = ui::Color::rgb(0xFF9F0A);
static constexpr double kTabBar = 40;

static std::string home()
{
    const char *h = getenv("HOME");
    return h ? h : "/tmp";
}

static std::string two(int v)
{
    return (v < 10 ? "0" : "") + std::to_string(v);
}

static std::string humanBytes(double bytes)
{
    const char *units[] = {"B", "KB", "MB", "GB", "TB"};
    int u = 0;
    while (bytes >= 1000 && u < 4) {
        bytes /= 1000;
        ++u;
    }
    std::ostringstream out;
    out.precision(bytes < 10 && u > 0 ? 2 : 3);
    out << bytes << " " << units[u];
    return out.str();
}

static void pill(ui::Painter &p, ui::RectF r, ui::Color c)
{
    p.fillRoundedRect(r, r.height / 2, c);
}

static void button(ui::Painter &p, ui::RectF r, const std::string &text, bool primary = false)
{
    p.fillRoundedRect(r, 10, primary ? kAccent : kWhite.withAlpha(0.12));
    TextDrawer::draw(p, text, r, 9.5, primary, kWhite, Align::Center);
}

// ---------------------------------------------------------------------------
// Drawer views. Each is made the first time it is shown.

class IslandPage
{
public:
    virtual ~IslandPage() = default;
    virtual void paint(ui::Painter &p, const ui::RectF &r, Island &island) = 0;
    virtual void press(ui::PointF, const ui::RectF &, Island &) {}
    virtual void tick(Island &) {}
};

namespace {

class MusicPage : public IslandPage
{
public:
    void paint(ui::Painter &p, const ui::RectF &r, Island &island) override
    {
        const auto track = island.sources().track ? island.sources().track() : IslandSources::Track {};
        const ui::RectF art {r.x + 20, r.y + 16, 120, 120};
        ui::LinearGradient gradient;
        p.fillRoundedRect(art, 18, ui::Color::rgb(0x1E3A8A));
        p.fillRoundedRect({art.x + 8, art.y + 8, art.width - 16, art.height - 16}, 14, ui::Color::rgb(0x2563EB));
        TextDrawer::draw(p, track.present && !track.title.empty() ? track.title.substr(0, 1) : "♪", art, 34, true,
                         kWhite, Align::Center);
        const double x = art.x + art.width + 20;
        const double w = r.x + r.width - x - 20;
        TextDrawer::draw(p, track.present ? (track.title.empty() ? "Unknown title" : track.title) : "Nothing playing",
                         {x, r.y + 18, w, 24}, 13, true, kWhite);
        TextDrawer::draw(p, track.present ? track.artist + (track.player.empty() ? "" : "  ·  " + track.player)
                                          : "Play something in Video Player or any MPRIS app",
                         {x, r.y + 44, w, 20}, 10, false, kWhite.withAlpha(0.65));
        // Scrubber.
        const ui::RectF bar {x, r.y + 78, w, 5};
        pill(p, bar, kWhite.withAlpha(0.18));
        pill(p, {bar.x, bar.y, bar.width * (track.playing ? 0.42 : 0.0), bar.height}, kWhite);
        // Transport.
        const double cy = r.y + 112;
        const double cx = x + w / 2;
        m_prev = {cx - 90, cy - 18, 44, 36};
        m_play = {cx - 24, cy - 22, 48, 44};
        m_next = {cx + 46, cy - 18, 44, 36};
        TextDrawer::draw(p, "⏮", m_prev, 16, false, kWhite, Align::Center);
        p.fillEllipse(m_play, kWhite.withAlpha(0.16));
        TextDrawer::draw(p, track.playing ? "⏸" : "▶", m_play, 17, false, kWhite, Align::Center);
        TextDrawer::draw(p, "⏭", m_next, 16, false, kWhite, Align::Center);
        // Queue and lyrics.
        const double qy = r.y + 152;
        TextDrawer::draw(p, "UP NEXT", {r.x + 20, qy, 200, 16}, 8, true, kWhite.withAlpha(0.5));
        TextDrawer::draw(p, track.present ? "The player shares no queue" : "Queue is empty",
                         {r.x + 20, qy + 18, 300, 18}, 10, false, kWhite.withAlpha(0.8));
        TextDrawer::draw(p, "LYRICS", {r.x + r.width / 2, qy, 200, 16}, 8, true, kWhite.withAlpha(0.5));
        TextDrawer::draw(p, track.present ? "No synced lyrics for this track" : "—",
                         {r.x + r.width / 2, qy + 18, r.width / 2 - 20, 18}, 10, false, kWhite.withAlpha(0.8));
    }

    void press(ui::PointF pt, const ui::RectF &, Island &island) override
    {
        if (!island.sources().media)
            return;
        if (m_prev.contains(pt))
            island.sources().media("prev");
        else if (m_play.contains(pt))
            island.sources().media("playpause");
        else if (m_next.contains(pt))
            island.sources().media("next");
    }

private:
    ui::RectF m_prev, m_play, m_next;
};

class ClipboardPage : public IslandPage
{
public:
    void paint(ui::Painter &p, const ui::RectF &r, Island &island) override
    {
        m_rows.clear();
        const auto items = island.sources().clipboard ? island.sources().clipboard() : std::vector<std::string> {};
        if (items.empty()) {
            TextDrawer::draw(p, "Clipboard history is empty", r, 11, false, kWhite.withAlpha(0.6), Align::Center);
            return;
        }
        double y = r.y + 12;
        for (size_t i = 0; i < items.size() && i < 6; ++i) {
            const ui::RectF row {r.x + 16, y, r.width - 32, 30};
            p.fillRoundedRect(row, 9, kWhite.withAlpha(i == 0 ? 0.14 : 0.07));
            std::string text = items[i];
            std::replace(text.begin(), text.end(), '\n', ' ');
            TextDrawer::draw(p, text, {row.x + 12, row.y, row.width - 90, row.height}, 10, false, kWhite);
            TextDrawer::draw(p, i == 0 ? "Current" : "Copy", {row.x + row.width - 76, row.y, 64, row.height}, 9,
                             false, kWhite.withAlpha(0.55), Align::Right);
            m_rows.push_back(row);
            y += 34;
        }
    }
    void press(ui::PointF pt, const ui::RectF &, Island &island) override
    {
        for (size_t i = 0; i < m_rows.size(); ++i)
            if (m_rows[i].contains(pt) && island.sources().copyClipboard)
                island.sources().copyClipboard(int(i));
    }

private:
    std::vector<ui::RectF> m_rows;
};

static std::string shelfDirectory()
{
    return home() + "/.local/share/nexiloop/shelf";
}

class ShelfPage : public IslandPage
{
public:
    void paint(ui::Painter &p, const ui::RectF &r, Island &) override
    {
        std::vector<fs::path> files;
        std::error_code ec;
        for (const auto &entry : fs::directory_iterator(shelfDirectory(), ec))
            files.push_back(entry.path());
        std::sort(files.begin(), files.end());
        const ui::RectF drop {r.x + 16, r.y + 12, r.width - 32, r.height - 24};
        p.strokeRoundedRect(drop, 16, kWhite.withAlpha(0.35), 1);
        if (files.empty()) {
            TextDrawer::draw(p, "Drop files here to keep them handy", drop, 12, true, kWhite.withAlpha(0.7),
                             Align::Center);
            TextDrawer::draw(p, "nxctl shelf-add <file>  ·  drag out to any app", {drop.x, drop.y + 40, drop.width, drop.height},
                             9, false, kWhite.withAlpha(0.45), Align::Center);
            return;
        }
        double x = drop.x + 16;
        for (size_t i = 0; i < files.size() && i < 7; ++i) {
            const ui::RectF tile {x, drop.y + 20, 76, 92};
            p.fillRoundedRect({tile.x + 14, tile.y, 48, 58}, 8, kWhite.withAlpha(0.85));
            std::string ext = files[i].extension().string();
            if (!ext.empty())
                ext = ext.substr(1);
            std::transform(ext.begin(), ext.end(), ext.begin(), ::toupper);
            TextDrawer::draw(p, ext.empty() ? "FILE" : ext.substr(0, 4), {tile.x + 14, tile.y + 30, 48, 20}, 8, true,
                             ui::Color::rgb(0x1F2937), Align::Center);
            TextDrawer::draw(p, files[i].filename().string(), {tile.x, tile.y + 64, tile.width, 18}, 8.5, false,
                             kWhite, Align::Center);
            x += 84;
        }
        TextDrawer::draw(p, std::to_string(files.size()) + " item" + (files.size() == 1 ? "" : "s") + " on the shelf",
                         {drop.x + 16, drop.y + drop.height - 30, 300, 20}, 9, false, kWhite.withAlpha(0.55));
    }
};

struct Tool {
    const char *glyph;
    const char *label;
    std::vector<std::string> command;
};

class ToolsPage : public IslandPage
{
public:
    ToolsPage()
    {
        m_tools = {
                {"⌗", "Screenshot", {"busctl", "--user", "call", "org.cutefish.Screenshot", "/Screenshot",
                                     "org.cutefish.Screenshot", "startCaptureMode"}},
                {"●", "Record", {"busctl", "--user", "call", "org.cutefish.Screenshot", "/Screenshot",
                                 "org.cutefish.Screenshot", "startCaptureMode"}},
                {"⌕", "Spotlight", {"busctl", "--user", "call", "org.nexiloop.Spotlight", "/Spotlight",
                                    "org.nexiloop.Spotlight", "show"}},
                {"☾", "Focus", {"busctl", "--user", "call", "org.cutefish.Notification", "/Notification",
                                "org.cutefish.Notification", "setDoNotDisturb", "b", "true"}},
                {"⌘", "Terminal", {"nexiloop-terminal"}},
                {"⚙", "Settings", {"cupertino-settings"}},
                {"⏻", "Lock", {"loginctl", "lock-session"}},
                {"▦", "Launchpad", {"busctl", "--user", "call", "org.cutefish.Launchpad", "/Launchpad",
                                    "org.cutefish.Launchpad", "toggle"}},
        };
    }
    void paint(ui::Painter &p, const ui::RectF &r, Island &) override
    {
        m_rects.clear();
        const int cols = 4;
        const double w = (r.width - 32 - (cols - 1) * 10) / cols;
        for (size_t i = 0; i < m_tools.size(); ++i) {
            const ui::RectF cell {r.x + 16 + (i % cols) * (w + 10), r.y + 12 + (i / cols) * 92, w, 82};
            p.fillRoundedRect(cell, 16, kWhite.withAlpha(0.09));
            TextDrawer::draw(p, m_tools[i].glyph, {cell.x, cell.y + 10, cell.width, 36}, 18, false, kWhite,
                             Align::Center);
            TextDrawer::draw(p, m_tools[i].label, {cell.x, cell.y + 50, cell.width, 20}, 9.5, false,
                             kWhite.withAlpha(0.8), Align::Center);
            m_rects.push_back(cell);
        }
    }
    void press(ui::PointF pt, const ui::RectF &, Island &island) override
    {
        for (size_t i = 0; i < m_rects.size(); ++i)
            if (m_rects[i].contains(pt) && island.sources().run) {
                island.sources().run(m_tools[i].command);
                island.collapse();
            }
    }

private:
    std::vector<Tool> m_tools;
    std::vector<ui::RectF> m_rects;
};

class CalendarPage : public IslandPage
{
public:
    void paint(ui::Painter &p, const ui::RectF &r, Island &) override
    {
        const time_t now = time(nullptr);
        tm t {};
        localtime_r(&now, &t);
        char title[64];
        strftime(title, sizeof title, "%B %Y", &t);
        TextDrawer::draw(p, title, {r.x + 20, r.y + 8, 300, 24}, 12, true, kWhite);
        tm first = t;
        first.tm_mday = 1;
        mktime(&first);
        const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        int count = days[t.tm_mon];
        const int year = t.tm_year + 1900;
        if (t.tm_mon == 1 && ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0))
            count = 29;
        const char *names[] = {"S", "M", "T", "W", "T", "F", "S"};
        const double cw = 34, ch = 24, x0 = r.x + 20, y0 = r.y + 36;
        for (int d = 0; d < 7; ++d)
            TextDrawer::draw(p, names[d], {x0 + d * cw, y0, cw, ch}, 8.5, true, kWhite.withAlpha(0.5), Align::Center);
        for (int day = 1; day <= count; ++day) {
            const int index = first.tm_wday + day - 1;
            const ui::RectF cell {x0 + (index % 7) * cw, y0 + ch + (index / 7) * ch, cw, ch};
            if (day == t.tm_mday)
                p.fillEllipse({cell.x + (cw - 22) / 2, cell.y + 1, 22, 22}, kRed);
            TextDrawer::draw(p, std::to_string(day), cell, 9.5, day == t.tm_mday, kWhite, Align::Center);
        }
        char today[64];
        strftime(today, sizeof today, "%A %e %B", &t);
        const double ex = x0 + 7 * cw + 30;
        TextDrawer::draw(p, "TODAY", {ex, r.y + 12, 260, 16}, 8, true, kWhite.withAlpha(0.5));
        TextDrawer::draw(p, today, {ex, r.y + 30, 260, 22}, 12, true, kWhite);
        p.fillRoundedRect({ex, r.y + 64, 4, 36}, 2, kAccent);
        TextDrawer::draw(p, "No events in Calendar today", {ex + 12, r.y + 64, 250, 18}, 10, false, kWhite);
        TextDrawer::draw(p, "Cutefish Calendar keeps your events", {ex + 12, r.y + 82, 250, 18}, 9, false,
                         kWhite.withAlpha(0.55));
    }
};

class FacePage : public IslandPage
{
public:
    void paint(ui::Painter &p, const ui::RectF &r, Island &) override
    {
        const time_t now = time(nullptr);
        tm t {};
        localtime_r(&now, &t);
        TextDrawer::draw(p, two(t.tm_hour) + ":" + two(t.tm_min), {r.x, r.y + 10, r.width, 90}, 54, true, kWhite,
                         Align::Center);
        char date[64];
        strftime(date, sizeof date, "%A, %e %B", &t);
        TextDrawer::draw(p, date, {r.x, r.y + 104, r.width, 24}, 12, false, kWhite.withAlpha(0.7), Align::Center);
        // Seconds as a row of 60 ticks.
        const double w = r.width - 120, x0 = r.x + 60, y = r.y + 150;
        for (int s = 0; s < 60; ++s)
            p.fillRoundedRect({x0 + s * (w / 60), y, w / 60 - 2, 6}, 2,
                              s <= t.tm_sec ? kWhite : kWhite.withAlpha(0.15));
    }
};

static double readNumber(const std::string &path, double fallback = -1)
{
    std::ifstream in(path);
    double v;
    return in >> v ? v : fallback;
}

class WidgetsPage : public IslandPage
{
public:
    void paint(ui::Painter &p, const ui::RectF &r, Island &) override
    {
        const double w = (r.width - 32 - 20) / 3;
        struct Widget {
            std::string title, value, detail;
            double level;
            ui::Color color;
        };
        // Battery.
        double battery = -1;
        std::string status = "No battery (desktop or VM)";
        std::error_code ec;
        for (const auto &e : fs::directory_iterator("/sys/class/power_supply", ec)) {
            const double c = readNumber(e.path().string() + "/capacity");
            if (c >= 0) {
                battery = c;
                std::ifstream s(e.path().string() + "/status");
                std::getline(s, status);
            }
        }
        // Load.
        double load1 = readNumber("/proc/loadavg", 0);
        const long cpus = std::max(1L, sysconf(_SC_NPROCESSORS_ONLN));
        // Memory.
        double total = 0, available = 0;
        {
            std::ifstream mem("/proc/meminfo");
            std::string key;
            double value;
            std::string unit;
            while (mem >> key >> value >> unit) {
                if (key == "MemTotal:")
                    total = value * 1024;
                else if (key == "MemAvailable:")
                    available = value * 1024;
            }
        }
        const Widget widgets[] = {
                {"BATTERY", battery >= 0 ? std::to_string(int(battery)) + "%" : "AC", status,
                 battery >= 0 ? battery / 100 : 1, kGreen},
                {"CPU", std::to_string(int(std::min(100.0, load1 / cpus * 100))) + "%",
                 std::to_string(cpus) + " cores · load " + std::to_string(load1).substr(0, 4),
                 std::min(1.0, load1 / cpus), kOrange},
                {"MEMORY", humanBytes(total - available), "of " + humanBytes(total) + " in use",
                 total > 0 ? (total - available) / total : 0, kAccent},
        };
        for (int i = 0; i < 3; ++i) {
            const ui::RectF card {r.x + 16 + i * (w + 10), r.y + 12, w, r.height - 52};
            p.fillRoundedRect(card, 18, kWhite.withAlpha(0.09));
            TextDrawer::draw(p, widgets[i].title, {card.x + 14, card.y + 10, card.width - 28, 16}, 8, true,
                             kWhite.withAlpha(0.5));
            TextDrawer::draw(p, widgets[i].value, {card.x + 14, card.y + 30, card.width - 28, 40}, 22, true, kWhite);
            TextDrawer::draw(p, widgets[i].detail, {card.x + 14, card.y + 74, card.width - 28, 18}, 8.5, false,
                             kWhite.withAlpha(0.6));
            const ui::RectF bar {card.x + 14, card.y + card.height - 22, card.width - 28, 6};
            pill(p, bar, kWhite.withAlpha(0.15));
            pill(p, {bar.x, bar.y, std::max(6.0, bar.width * widgets[i].level), bar.height}, widgets[i].color);
        }
        m_customise = {r.x + r.width - 120, r.y + r.height - 34, 104, 26};
        button(p, m_customise, "Customise…");
    }
    void press(ui::PointF pt, const ui::RectF &, Island &island) override
    {
        if (m_customise.contains(pt) && island.sources().run)
            island.sources().run({"cupertino-settings", "--pane", "control-center"});
    }

private:
    ui::RectF m_customise;
};

class PomodoroPage : public IslandPage
{
public:
    void paint(ui::Painter &p, const ui::RectF &r, Island &island) override
    {
        const int left = remaining();
        TextDrawer::draw(p, m_break ? "BREAK" : "FOCUS", {r.x, r.y + 10, r.width, 18}, 9, true,
                         m_break ? kGreen : kRed, Align::Center);
        TextDrawer::draw(p, two(left / 60) + ":" + two(left % 60), {r.x, r.y + 30, r.width, 70}, 44, true, kWhite,
                         Align::Center);
        const double total = (m_break ? 5 : 25) * 60;
        const ui::RectF bar {r.x + 120, r.y + 112, r.width - 240, 6};
        pill(p, bar, kWhite.withAlpha(0.15));
        pill(p, {bar.x, bar.y, std::max(6.0, bar.width * (1 - left / total)), bar.height}, m_break ? kGreen : kRed);
        m_start = {r.x + r.width / 2 - 130, r.y + 140, 120, 34};
        m_reset = {r.x + r.width / 2 + 10, r.y + 140, 120, 34};
        button(p, m_start, m_running ? "Pause" : "Start", true);
        button(p, m_reset, "Reset");
        TextDrawer::draw(p, std::to_string(m_completed) + " sessions today", {r.x, r.y + 184, r.width, 18}, 9, false,
                         kWhite.withAlpha(0.55), Align::Center);
        (void)island;
    }
    void press(ui::PointF pt, const ui::RectF &, Island &island) override
    {
        if (m_start.contains(pt)) {
            if (m_running) {
                m_left = remaining();
                m_running = false;
                island.clearActivity("timer");
            } else {
                m_end = std::chrono::steady_clock::now() + std::chrono::seconds(m_left);
                m_running = true;
            }
        } else if (m_reset.contains(pt)) {
            m_running = false;
            m_break = false;
            m_left = 25 * 60;
            island.clearActivity("timer");
        }
    }
    void tick(Island &island) override
    {
        if (!m_running)
            return;
        const int left = remaining();
        island.setActivity({"timer", two(left / 60) + ":" + two(left % 60), m_break ? "Break" : "Focus",
                            m_break ? 0x34C759u : 0xFF453Au});
        if (left <= 0) {
            if (!m_break)
                ++m_completed;
            m_break = !m_break;
            m_left = (m_break ? 5 : 25) * 60;
            m_end = std::chrono::steady_clock::now() + std::chrono::seconds(m_left);
        }
    }

private:
    int remaining() const
    {
        if (!m_running)
            return m_left;
        return std::max(0, int(std::chrono::duration_cast<std::chrono::seconds>(m_end - std::chrono::steady_clock::now())
                                       .count()));
    }
    bool m_running = false;
    bool m_break = false;
    int m_left = 25 * 60;
    int m_completed = 0;
    std::chrono::steady_clock::time_point m_end;
    ui::RectF m_start, m_reset;
};

static uintmax_t directorySize(const std::string &path, int budget = 20000)
{
    uintmax_t size = 0;
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(path, fs::directory_options::skip_permission_denied, ec);
         it != fs::recursive_directory_iterator() && budget-- > 0; it.increment(ec)) {
        if (ec)
            break;
        if (it->is_regular_file(ec))
            size += it->file_size(ec);
    }
    return size;
}

class StoragePage : public IslandPage
{
public:
    void paint(ui::Painter &p, const ui::RectF &r, Island &) override
    {
        if (m_scanned.time_since_epoch().count() == 0 ||
            std::chrono::steady_clock::now() - m_scanned > std::chrono::seconds(30))
            scan();
        struct statvfs vfs {};
        double total = 0, free = 0;
        if (statvfs("/", &vfs) == 0) {
            total = double(vfs.f_blocks) * vfs.f_frsize;
            free = double(vfs.f_bavail) * vfs.f_frsize;
        }
        TextDrawer::draw(p, "Startup disk", {r.x + 20, r.y + 10, 300, 20}, 12, true, kWhite);
        TextDrawer::draw(p, humanBytes(free) + " available of " + humanBytes(total), {r.x + 20, r.y + 32, 400, 18},
                         9.5, false, kWhite.withAlpha(0.65));
        const ui::RectF bar {r.x + 20, r.y + 58, r.width - 40, 12};
        pill(p, bar, kWhite.withAlpha(0.15));
        pill(p, {bar.x, bar.y, total > 0 ? bar.width * (1 - free / total) : 0, bar.height}, kAccent);
        const char *labels[] = {"Cache", "Thumbnails", "Trash"};
        const uintmax_t sizes[] = {m_cache, m_thumbnails, m_trash};
        for (int i = 0; i < 3; ++i) {
            const ui::RectF row {r.x + 20, r.y + 84 + i * 30, r.width - 40, 26};
            TextDrawer::draw(p, labels[i], {row.x, row.y, 200, row.height}, 10, false, kWhite);
            TextDrawer::draw(p, humanBytes(double(sizes[i])), {row.x + 200, row.y, 160, row.height}, 10, false,
                             kWhite.withAlpha(0.7));
        }
        m_clean = {r.x + r.width - 200, r.y + r.height - 40, 180, 30};
        button(p, m_clean, m_cleaned ? "Thumbnails cleaned" : "Clean thumbnails", !m_cleaned);
    }
    void press(ui::PointF pt, const ui::RectF &, Island &) override
    {
        if (!m_clean.contains(pt))
            return;
        std::error_code ec;
        fs::remove_all(home() + "/.cache/thumbnails", ec);
        m_cleaned = !ec;
        scan();
    }

private:
    void scan()
    {
        m_cache = directorySize(home() + "/.cache");
        m_thumbnails = directorySize(home() + "/.cache/thumbnails");
        m_trash = directorySize(home() + "/.local/share/Trash");
        m_scanned = std::chrono::steady_clock::now();
    }
    uintmax_t m_cache = 0, m_thumbnails = 0, m_trash = 0;
    bool m_cleaned = false;
    std::chrono::steady_clock::time_point m_scanned;
    ui::RectF m_clean;
};

class MixerPage : public IslandPage
{
public:
    void paint(ui::Painter &p, const ui::RectF &r, Island &island) override
    {
        const double volume = island.sources().volume ? island.sources().volume() : -1;
        const double mic = island.sources().microphone ? island.sources().microphone() : -1;
        m_output = {r.x + 150, r.y + 34, r.width - 190, 10};
        TextDrawer::draw(p, "Output", {r.x + 20, r.y + 24, 120, 30}, 11, true, kWhite);
        pill(p, m_output, kWhite.withAlpha(0.15));
        if (volume >= 0)
            pill(p, {m_output.x, m_output.y, std::max(10.0, m_output.width * std::min(1.0, volume)), m_output.height},
                 kWhite);
        TextDrawer::draw(p, volume >= 0 ? std::to_string(int(std::lround(volume * 100))) + "%" : "No output device",
                         {r.x + 150, r.y + 50, 200, 18}, 9, false, kWhite.withAlpha(0.6));
        TextDrawer::draw(p, "Microphone", {r.x + 20, r.y + 84, 120, 30}, 11, true, kWhite);
        const ui::RectF micBar {r.x + 150, r.y + 94, r.width - 190, 10};
        pill(p, micBar, kWhite.withAlpha(0.15));
        if (mic >= 0)
            pill(p, {micBar.x, micBar.y, std::max(10.0, micBar.width * std::min(1.0, mic)), micBar.height}, kOrange);
        TextDrawer::draw(p, mic >= 0 ? std::to_string(int(std::lround(mic * 100))) + "%" : "No microphone",
                         {r.x + 150, r.y + 110, 200, 18}, 9, false, kWhite.withAlpha(0.6));
        TextDrawer::draw(p, "Per-app streams come from PipeWire through Control Center > Sound",
                         {r.x + 20, r.y + 150, r.width - 40, 18}, 9, false, kWhite.withAlpha(0.45));
    }
    void press(ui::PointF pt, const ui::RectF &, Island &island) override
    {
        const ui::RectF hit = m_output.adjusted(0, -10, 0, 10);
        if (hit.contains(pt) && island.sources().setVolume)
            island.sources().setVolume(std::clamp((pt.x - m_output.x) / m_output.width, 0.0, 1.0));
    }

private:
    ui::RectF m_output;
};

class AiUsagePage : public IslandPage
{
public:
    void paint(ui::Painter &p, const ui::RectF &r, Island &) override
    {
        // Written by the agent tools (nexiloop-agent-tools): name<TAB>used<TAB>limit per line.
        std::ifstream in(home() + "/.local/state/nexiloop/ai-usage.tsv");
        std::string line;
        double y = r.y + 14;
        int rows = 0;
        TextDrawer::draw(p, "AI usage this week", {r.x + 20, y - 4, 400, 22}, 12, true, kWhite);
        y += 26;
        while (std::getline(in, line) && rows < 5) {
            std::istringstream fields(line);
            std::string name;
            double used = 0, limit = 0;
            if (!std::getline(fields, name, '\t') || !(fields >> used >> limit))
                continue;
            TextDrawer::draw(p, name, {r.x + 20, y, 160, 22}, 10, false, kWhite);
            const ui::RectF bar {r.x + 190, y + 8, r.width - 330, 7};
            pill(p, bar, kWhite.withAlpha(0.15));
            const double frac = limit > 0 ? std::min(1.0, used / limit) : 0;
            pill(p, {bar.x, bar.y, std::max(7.0, bar.width * frac), bar.height}, frac > 0.85 ? kRed : kAccent);
            TextDrawer::draw(p, std::to_string(int(frac * 100)) + "%", {r.x + r.width - 130, y, 110, 22}, 9.5, false,
                             kWhite.withAlpha(0.7), Align::Right);
            y += 30;
            ++rows;
        }
        if (!rows)
            TextDrawer::draw(p, "No agent activity recorded yet", {r.x, y, r.width, 40}, 10.5, false,
                             kWhite.withAlpha(0.55), Align::Center);
    }
};

} // namespace

// ---------------------------------------------------------------------------

class IslandView : public ui::View
{
public:
    explicit IslandView(Island *island)
        : m_island(island)
    {
    }

    bool acceptsPointer() const override { return true; }
    void pointerEnter() override { m_island->peek(true); }
    void pointerLeave() override { m_island->peek(false); }

    void pointerPress(const ui::PointerEvent &event) override
    {
        const ui::PointF pt = event.position;
        switch (m_island->state()) {
        case Island::State::Idle:
        case Island::State::Compact:
        case Island::State::Peek:
        case Island::State::Hud:
            m_island->expand(m_island->currentView());
            return;
        case Island::State::Approval:
            if (m_allow.contains(pt))
                m_island->answerApproval(true);
            else if (m_deny.contains(pt))
                m_island->answerApproval(false);
            return;
        case Island::State::Expanded:
            break;
        }
        for (size_t i = 0; i < m_tabs.size(); ++i) {
            if (m_tabs[i].contains(pt)) {
                m_island->expand(Island::viewNames()[i]);
                return;
            }
        }
        if (m_close.contains(pt)) {
            m_island->collapse();
            return;
        }
        if (IslandPage *page = m_island->page(m_island->currentView()))
            page->press(pt, content(), *m_island);
        requestPaint();
    }

    void paint(ui::Painter &p) override
    {
        const ui::RectF r = localRect();
        const bool glass = nexiloop::material("Notch") == nexiloop::Material::Glass &&
                           nexiloop::Config::instance().value("Appearance/NotchMaterial", "black") == "glass";
        const ui::Color body = glass ? kBlack.withAlpha(0.35) : kBlack;
        // Pills are capsules; the drawer and the approval card are rounded rectangles (radius 30 / 28).
        const Island::State st = m_island->state();
        const double radius = st == Island::State::Expanded  ? 30
                              : st == Island::State::Approval ? std::min(28.0, r.height / 2)
                                                              : r.height / 2;
        p.fillRoundedRect(r, radius, body);
        switch (m_island->state()) {
        case Island::State::Idle:
            paintIdle(p, r);
            break;
        case Island::State::Compact:
        case Island::State::Peek:
            paintCompact(p, r);
            break;
        case Island::State::Hud:
            paintHud(p, r);
            break;
        case Island::State::Approval:
            paintApproval(p, r);
            break;
        case Island::State::Expanded:
            paintExpanded(p, r);
            break;
        }
    }

    ui::RectF content() const
    {
        const ui::RectF r = localRect();
        return {0, kTabBar, r.width, r.height - kTabBar};
    }

private:
    void paintIdle(ui::Painter &p, const ui::RectF &r)
    {
        // A camera dot keeps it reading as hardware.
        p.fillEllipse({r.width - 26, r.height / 2 - 4, 8, 8}, ui::Color::rgb(0x0B1220));
        p.fillEllipse({r.width - 24, r.height / 2 - 2, 4, 4}, ui::Color::rgb(0x1E3A8A));
    }

    void paintCompact(ui::Painter &p, const ui::RectF &r)
    {
        const auto &acts = m_island->activities();
        if (acts.empty()) {
            paintIdle(p, r);
            return;
        }
        // Up to three: the first gets the left ear, the second the right,
        // the third a dot beside it.
        const auto &a = acts[0];
        p.fillEllipse({14, r.height / 2 - 5, 10, 10}, ui::Color::rgb(a.color));
        TextDrawer::draw(p, a.label, {32, 0, r.width / 2 - 40, r.height}, 9.5, true, kWhite);
        if (acts.size() > 1) {
            const auto &b = acts[1];
            TextDrawer::draw(p, b.label, {r.width / 2, 0, r.width / 2 - 34, r.height}, 9.5, true,
                             ui::Color::rgb(b.color), Align::Right);
        }
        if (acts.size() > 2)
            p.fillEllipse({r.width - 24, r.height / 2 - 4, 8, 8}, ui::Color::rgb(acts[2].color));
        if (m_island->state() == Island::State::Peek && !a.detail.empty())
            TextDrawer::draw(p, a.detail, {32, r.height - 20, r.width - 64, 16}, 8, false, kWhite.withAlpha(0.6));
    }

    void paintHud(ui::Painter &p, const ui::RectF &r)
    {
        const std::string &kind = m_island->hudKind();
        const char *glyph = kind == "brightness" ? "☀" : kind == "airpods" ? "◎" : "🔊";
        TextDrawer::draw(p, glyph, {14, 0, 30, r.height}, 12, false, kWhite, Align::Center);
        if (kind == "airpods") {
            // The ring: battery around a circle drawn as 36 ticks.
            const double cx = r.width - 30, cy = r.height / 2;
            for (int i = 0; i < 36; ++i) {
                const double a = (i / 36.0) * 2 * M_PI - M_PI / 2;
                const bool on = i < int(m_island->hudLevel() * 36);
                p.fillEllipse({cx + std::cos(a) * 11 - 1.5, cy + std::sin(a) * 11 - 1.5, 3, 3},
                              on ? kGreen : kWhite.withAlpha(0.2));
            }
            TextDrawer::draw(p, "Headphones connected", {50, 0, r.width - 100, r.height}, 9.5, true, kWhite);
            return;
        }
        const ui::RectF bar {52, r.height / 2 - 3, r.width - 110, 6};
        pill(p, bar, kWhite.withAlpha(0.2));
        pill(p, {bar.x, bar.y, std::max(6.0, bar.width * m_island->hudLevel()), bar.height}, kWhite);
        TextDrawer::draw(p, std::to_string(int(std::lround(m_island->hudLevel() * 100))),
                         {r.width - 52, 0, 38, r.height}, 9.5, true, kWhite, Align::Right);
    }

    void paintApproval(ui::Painter &p, const ui::RectF &r)
    {
        const Island::Approval *a = m_island->pendingApproval();
        if (!a)
            return;
        p.fillEllipse({20, 18, 30, 30}, kOrange);
        TextDrawer::draw(p, "!", {20, 18, 30, 30}, 13, true, kBlack, Align::Center);
        TextDrawer::draw(p, a->agent + " wants to " + a->action, {62, 14, r.width - 80, 22}, 11.5, true, kWhite);
        TextDrawer::draw(p, a->detail, {62, 38, r.width - 80, 20}, 9.5, false, kWhite.withAlpha(0.7));
        m_deny = {r.width - 260, r.height - 50, 116, 34};
        m_allow = {r.width - 136, r.height - 50, 116, 34};
        button(p, m_deny, "Deny");
        button(p, m_allow, "Allow", true);
        TextDrawer::draw(p, "Agent approvals always come first", {20, r.height - 50, 300, 34}, 8.5, false,
                         kWhite.withAlpha(0.45));
    }

    void paintExpanded(ui::Painter &p, const ui::RectF &r)
    {
        static const char *labels[] = {"Music", "Clipboard", "Shelf",   "Tools",   "Calendar", "Face",
                                       "Widgets", "Pomodoro", "Storage", "Mixer", "AI"};
        m_tabs.clear();
        double x = 16;
        const auto &names = Island::viewNames();
        for (size_t i = 0; i < names.size(); ++i) {
            const double w = TextDrawer::width(labels[i], 9, true, p.scale()) + 20;
            const ui::RectF tab {x, 9, w, 24};
            if (names[i] == m_island->currentView())
                pill(p, tab, kWhite.withAlpha(0.18));
            TextDrawer::draw(p, labels[i], tab, 9, true,
                             names[i] == m_island->currentView() ? kWhite : kWhite.withAlpha(0.55), Align::Center);
            m_tabs.push_back(tab);
            x += w + 2;
        }
        m_close = {r.width - 40, 9, 24, 24};
        p.fillEllipse(m_close, kWhite.withAlpha(0.12));
        TextDrawer::draw(p, "×", m_close, 11, true, kWhite, Align::Center);
        if (IslandPage *page = m_island->page(m_island->currentView())) {
            p.save();
            p.clip(content());
            page->paint(p, content(), *m_island);
            p.restore();
        }
    }

    Island *m_island;
    std::vector<ui::RectF> m_tabs;
    ui::RectF m_close, m_allow, m_deny;
};

// ---------------------------------------------------------------------------

const std::vector<std::string> &Island::viewNames()
{
    static const std::vector<std::string> names = {"music",  "clipboard", "shelf",   "tools", "calendar", "face",
                                                   "widgets", "pomodoro", "storage", "mixer", "ai"};
    return names;
}

Island::Island(Shell *shell, IslandSources sources)
    : m_shell(shell)
    , m_sources(std::move(sources))
    , m_hudTimer(core::mainLoop())
    , m_tick(core::mainLoop())
{
    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Osd);
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    auto view = std::make_unique<IslandView>(this);
    m_view_ = view.get();
    m_window->setContentView(std::move(view));

    m_hudTimer.setSingleShot(true);
    m_hudTimer.setInterval(std::chrono::milliseconds(1600));
    m_hudTimer.onTimeout = [this] {
        if (m_state == State::Hud) {
            m_state = m_before;
            apply();
        }
    };
    m_tick.setInterval(std::chrono::seconds(1));
    m_tick.onTimeout = [this] {
        for (auto &[name, page] : m_pages)
            page->tick(*this);
        if (m_recording) {
            const auto s = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() -
                                                                            m_recordingSince)
                                   .count();
            setActivity({"recording", two(int(s / 60)) + ":" + two(int(s % 60)), "Screen recording", 0xFF453A});
        }
        if (m_sources.track) {
            const auto t = m_sources.track();
            if (t.present && t.playing)
                setActivity({"music", t.title.empty() ? "Playing" : t.title, t.artist, 0x34C759});
            else
                clearActivity("music");
        }
        refresh();
    };
    m_tick.start();
    m_subscriptions.push_back(m_shell->outputsChanged.connect([this] { apply(); }));
    if (nexiloop::Config::instance().flag("Island/Enabled", true))
        apply();
}

Island::~Island()
{
    m_subscriptions.clear();
    if (m_service && m_shell->bus())
        m_shell->bus()->releaseName("org.nexiloop.Island");
    m_service.reset();
    m_window.reset();
}

bool Island::registerService()
{
    if (m_service)
        return true;
    dbus::Connection *bus = m_shell->bus();
    if (!bus)
        return false;
    auto object = std::make_unique<dbus::Object>(bus, "/Island", "org.nexiloop.Island");
    object->addMethod("idle", [this] { idle(); });
    object->addMethod("compact", [this] { compact(); });
    object->addMethod("collapse", [this] { collapse(); });
    object->addMethod("expand", [this](const std::string &view) { expand(view); },
                      dbus::ArgumentNames {{"view"}, {}});
    object->addMethod("hud", [this](const std::string &kind, double level) { hud(kind, level); },
                      dbus::ArgumentNames {{"kind", "level"}, {}});
    object->addMethod("requestApproval",
                      [this](const std::string &agent, const std::string &action, const std::string &detail) {
                          return requestApproval(agent, action, detail);
                      },
                      dbus::ArgumentNames {{"agent", "action", "detail"}, {"id"}});
    object->addMethod("approvalAnswer", [this](uint32_t id) { return int32_t(approvalAnswer(id)); },
                      dbus::ArgumentNames {{"id"}, {"answer"}});
    object->addMethod("answerApproval", [this](bool allow) { answerApproval(allow); },
                      dbus::ArgumentNames {{"allow"}, {}});
    object->addMethod("setActivity",
                      [this](const std::string &id, const std::string &label, const std::string &detail,
                             uint32_t color) { setActivity({id, label, detail, color}); },
                      dbus::ArgumentNames {{"id", "label", "detail", "color"}, {}});
    object->addMethod("clearActivity", [this](const std::string &id) { clearActivity(id); },
                      dbus::ArgumentNames {{"id"}, {}});
    object->addMethod("reply", [this](const std::string &text) { reply(text); }, dbus::ArgumentNames {{"text"}, {}});
    object->addMethod("shelfAdd",
                      [this](const std::string &path) {
                          std::error_code ec;
                          fs::create_directories(shelfDirectory(), ec);
                          fs::create_symlink(path, shelfDirectory() + "/" + fs::path(path).filename().string(), ec);
                          refresh();
                          return !ec;
                      },
                      dbus::ArgumentNames {{"path"}, {"ok"}});
    object->addMethod("state", [this] { return stateName(); });
    object->addMethod("createdViews", [this] {
        std::string names;
        for (const auto &[name, page] : m_pages)
            names += (names.empty() ? "" : ",") + name;
        return names;
    });
    if (!object->publish() || !bus->requestName("org.nexiloop.Island", dbus::Connection::DoNotQueue)) {
        CF_WARNING(cfIsland) << "Cannot own org.nexiloop.Island";
        return false;
    }
    m_service = std::move(object);
    return true;
}

std::string Island::stateName() const
{
    switch (m_state) {
    case State::Idle:
        return "idle";
    case State::Compact:
        return "compact";
    case State::Peek:
        return "peek";
    case State::Expanded:
        return "expanded:" + m_view;
    case State::Hud:
        return "hud:" + m_hudKind;
    case State::Approval:
        return "approval";
    }
    return "idle";
}

IslandPage *Island::page(const std::string &name)
{
    auto it = m_pages.find(name);
    if (it != m_pages.end())
        return it->second.get();
    std::unique_ptr<IslandPage> page;
    if (name == "music")
        page = std::make_unique<MusicPage>();
    else if (name == "clipboard")
        page = std::make_unique<ClipboardPage>();
    else if (name == "shelf")
        page = std::make_unique<ShelfPage>();
    else if (name == "tools")
        page = std::make_unique<ToolsPage>();
    else if (name == "calendar")
        page = std::make_unique<CalendarPage>();
    else if (name == "face")
        page = std::make_unique<FacePage>();
    else if (name == "widgets")
        page = std::make_unique<WidgetsPage>();
    else if (name == "pomodoro")
        page = std::make_unique<PomodoroPage>();
    else if (name == "storage")
        page = std::make_unique<StoragePage>();
    else if (name == "mixer")
        page = std::make_unique<MixerPage>();
    else if (name == "ai")
        page = std::make_unique<AiUsagePage>();
    if (!page)
        return nullptr;
    CF_DEBUG(cfIsland) << "Created island view " << name;
    return m_pages.emplace(name, std::move(page)).first->second.get();
}

base::Rect Island::geometry() const
{
    int width = 200, height = 32;
    switch (m_state) {
    case State::Idle:
        break;
    case State::Compact:
        width = m_activities.empty() ? 200 : m_activities.size() > 1 ? 400 : 320;
        break;
    case State::Peek:
        width = m_activities.empty() ? 230 : 420;
        height = m_activities.empty() ? 36 : 46;
        break;
    case State::Hud:
        width = 340;
        height = 40;
        break;
    case State::Approval:
        width = 560;
        height = 140;
        break;
    case State::Expanded:
        width = 760;
        height = 300;
        break;
    }
    const Shell::Output *output = m_shell->output({});
    const base::Rect area = output ? output->bounds : base::Rect(0, 0, 1920, 1080);
    return base::Rect(area.x() + (area.width() - width) / 2, area.y() + 2, width, height);
}

void Island::applyGlass()
{
    const base::Rect g = geometry();
    if (nexiloop::Config::instance().value("Appearance/NotchMaterial", "black") == "glass") {
        m_window->setBackgroundBlur(base::Rect(0, 0, g.width(), g.height()),
                                    m_state == State::Expanded ? 30 : g.height() / 2,
                                    nexiloop::applyMaterial(popupGlass(0.06, 0.06, 0.08, 0.55), "Notch"));
    } else {
        m_window->setBackgroundBlur(base::Rect(), 0, render::GlassParams {});
    }
}

void Island::apply()
{
    if (!nexiloop::Config::instance().flag("Island/Enabled", true)) {
        m_window->hide();
        return;
    }
    m_window->setGeometry(geometry());
    applyGlass();
    m_window->show();
    refresh();
}

void Island::refresh()
{
    if (m_view_)
        m_view_->requestPaint();
}

void Island::idle()
{
    m_state = State::Idle;
    apply();
}

void Island::compact()
{
    m_state = m_activities.empty() ? State::Idle : State::Compact;
    apply();
}

void Island::peek(bool hovering)
{
    if (m_state == State::Idle || m_state == State::Compact || m_state == State::Peek) {
        m_state = hovering ? State::Peek : (m_activities.empty() ? State::Idle : State::Compact);
        apply();
    }
}

void Island::expand(const std::string &view)
{
    if (pendingApproval())
        return; // Approvals first.
    if (std::find(viewNames().begin(), viewNames().end(), view) != viewNames().end())
        m_view = view;
    page(m_view);
    m_state = State::Expanded;
    apply();
}

void Island::collapse()
{
    m_state = m_activities.empty() ? State::Idle : State::Compact;
    apply();
}

void Island::hud(const std::string &kind, double level)
{
    if (m_state == State::Approval)
        return;
    if (m_state != State::Hud)
        m_before = m_state == State::Expanded ? State::Idle : m_state;
    m_hudKind = kind;
    m_hudLevel = std::clamp(level, 0.0, 1.0);
    m_state = State::Hud;
    apply();
    m_hudTimer.start();
}

uint32_t Island::requestApproval(const std::string &agent, const std::string &action, const std::string &detail)
{
    Approval a;
    a.id = m_nextApproval++;
    a.agent = agent;
    a.action = action;
    a.detail = detail;
    m_approvals.push_back(a);
    m_state = State::Approval;
    apply();
    return a.id;
}

const Island::Approval *Island::pendingApproval() const
{
    for (const Approval &a : m_approvals)
        if (a.answer < 0)
            return &a;
    return nullptr;
}

int Island::approvalAnswer(uint32_t id) const
{
    for (const Approval &a : m_approvals)
        if (a.id == id)
            return a.answer;
    return -2;
}

void Island::answerApproval(bool allow)
{
    for (Approval &a : m_approvals) {
        if (a.answer < 0) {
            a.answer = allow ? 1 : 0;
            break;
        }
    }
    if (!pendingApproval()) {
        m_state = m_activities.empty() ? State::Idle : State::Compact;
        apply();
    } else {
        refresh();
    }
}

void Island::setRecording(bool recording)
{
    if (recording == m_recording)
        return;
    m_recording = recording;
    if (recording) {
        m_recordingSince = std::chrono::steady_clock::now();
        setActivity({"recording", "00:00", "Screen recording", 0xFF453A});
    } else {
        clearActivity("recording");
    }
}

void Island::setActivity(const Activity &activity)
{
    // nexiloop: Control Center > Appearance > Agents > "Show agent activity in the notch".
    if (activity.id == "agent" && !nexiloop::Config::instance().flag("Agents/ShowActivity", true))
        return;
    auto it = std::find_if(m_activities.begin(), m_activities.end(),
                           [&](const Activity &a) { return a.id == activity.id; });
    if (it != m_activities.end()) {
        *it = activity;
        refresh();
        return;
    }
    // Recording and agents outrank music and timers.
    const bool urgent = activity.id == "recording" || activity.id == "agent";
    m_activities.insert(urgent ? m_activities.begin() : m_activities.end(), activity);
    if (m_activities.size() > 3)
        m_activities.resize(3);
    if (m_state == State::Idle)
        m_state = State::Compact;
    apply();
}

void Island::clearActivity(const std::string &id)
{
    const auto before = m_activities.size();
    std::erase_if(m_activities, [&](const Activity &a) { return a.id == id; });
    if (m_activities.size() == before)
        return;
    if (m_activities.empty() && (m_state == State::Compact || m_state == State::Peek))
        m_state = State::Idle;
    apply();
}

void Island::reply(const std::string &text)
{
    // Reply from the island: answers the newest notification's sender through
    // the run hook (nexiloop-reply hands it to the notification's reply action).
    if (m_sources.run)
        m_sources.run({"nexiloop-reply", text});
    setActivity({"reply", "Sent", text, 0x3B82F6});
}

} // namespace cutefish::shell
