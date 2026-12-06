// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// The notch's newer widgets: Battery & Devices, Network, Downloads, Clock (timers, stopwatch,
// alarms), World Clock, Reminders, Calculator (with units), Mirror (the camera), Translate
// (on this device, through nL Intelligence), Up Next and Agents (Hi-Fi's agent spaces), and
// the widget gallery that adds, removes, orders and sizes the home dashboard's widgets.

#include <fcntl.h>
#include <linux/videodev2.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <climits>
#include <cmath>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <thread>

#include "base/json.h"
#include "base/url.h"
#include "shell/island/island_page_base.h"
#include "shell/island/island_theme.h"
#include "shell/island/island_widget_data.h"
#include "shell/nexiloop/nexiloop_config.h"
#include "ui/drag.h"
#include "ui/image.h"

namespace cutefish::shell::island {

namespace fs = std::filesystem;
namespace json = base::json;

namespace {

using Clock = std::chrono::steady_clock;

double ago(Clock::time_point t)
{
    return std::chrono::duration<double>(Clock::now() - t).count();
}

int64_t wallMs()
{
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

std::string dataDir()
{
    return home() + "/.local/share/nexiloop/island";
}

std::string runtimeDir()
{
    const char *r = getenv("XDG_RUNTIME_DIR");
    return r && *r ? r : "/tmp";
}

bool haveCommand(const std::string &name)
{
    const char *path = getenv("PATH");
    std::string dirs = path ? path : "/usr/local/bin:/usr/bin:/bin";
    std::stringstream ss(dirs);
    std::string d;
    while (std::getline(ss, d, ':'))
        if (!d.empty() && access((d + "/" + name).c_str(), X_OK) == 0)
            return true;
    return false;
}

void playSound(const std::string &name)
{
    const std::string file = "/usr/share/sounds/freedesktop/stereo/" + name + ".oga";
    if (nexiloop::Config::instance().flag("Island/Sounds", true) && fs::exists(file))
        runAsync({"pw-play", file});
}

void notify(const std::string &app, const std::string &icon, const std::string &title, const std::string &body)
{
    runAsync({"notify-send", "-a", app, "-i", icon, title, body});
}

// ---- Shared drawing ------------------------------------------------------------------------

// A page's title row: glyph, title and an optional note on the right.
void header(ui::Painter &p, SizeF s, const std::string &glyph, const std::string &title, Color tint,
            const std::string &note = {})
{
    icon(p, glyph, {16, 14, 20, 20}, tint);
    text(p, title, {44, 14, s.width * 0.6, 20}, 15, 700, tok::text);
    if (!note.empty())
        text(p, note, {s.width * 0.4, 15, s.width * 0.6 - 16, 18}, 12, 600, sec(0.6), Align::Right);
}

// A rounded button; returns its rect so the caller can record a hit.
RectF button(ui::Painter &p, const RectF &r, const std::string &label, Color bg, Color fg, double size = 12.5)
{
    p.fillRoundedRect(r, std::min(r.height / 2, 10.0 * theme().roundness + 4), bg);
    text(p, label, r, size, 700, fg, Align::Center);
    return r;
}

// A segmented control; `pick` gets the chosen index.
template <typename Hit>
void segmented(ui::Painter &p, const RectF &r, const std::vector<std::string> &items, int selected, Hit hit,
               std::function<void(int)> pick)
{
    p.fillRoundedRect(r, r.height / 2, tok::control);
    const double w = r.width / std::max<size_t>(1, items.size());
    for (size_t i = 0; i < items.size(); ++i) {
        const RectF cell {r.x + w * i + 2, r.y + 2, w - 4, r.height - 4};
        if (int(i) == selected)
            p.fillRoundedRect(cell, cell.height / 2, tok::controlActive);
        text(p, items[i], cell, 12, int(i) == selected ? 700 : 600, int(i) == selected ? tok::text : sec(0.7),
             Align::Center);
        hit(cell, [pick, i] { pick(int(i)); });
    }
}

// A one-line text field with a caret while focused.
void field(ui::Painter &p, const RectF &r, const std::string &value, const std::string &placeholder, bool focused)
{
    p.fillRoundedRect(r, std::min(r.height / 2, 12.0), tok::control);
    if (focused)
        p.strokeRoundedRect(r, std::min(r.height / 2, 12.0), tok::selectBlue.withAlpha(0.7), 2);
    const bool empty = value.empty();
    const RectF inner = r.adjusted(12, 0, -12, 0);
    double w = textWidth(value, 13, 500);
    p.save();
    p.clip(inner);
    // Long input scrolls so the end stays in view.
    const double shift = std::max(0.0, w - inner.width + 4);
    text(p, empty ? placeholder : value, {inner.x - shift, inner.y, std::max(inner.width, w + 4), inner.height}, 13, 500,
         empty ? sec(0.4) : tok::text);
    if (focused && std::fmod(nowSeconds(), 1.0) < 0.6)
        p.fillRect({inner.x + (empty ? 0 : w - shift) + 1, r.y + (r.height - 16) / 2, 1.5, 16}, tok::selectBlue);
    p.restore();
}

void toggleSwitch(ui::Painter &p, const RectF &r, bool on)
{
    p.fillRoundedRect(r, r.height / 2, on ? tok::green : tok::controlActive);
    const double d = r.height - 4;
    p.fillEllipse({on ? r.right() - d - 2 : r.x + 2, r.y + 2, d, d}, tok::white);
}

// A horizontal meter.
void meter(ui::Painter &p, const RectF &r, double fraction, Color fill)
{
    p.fillRoundedRect(r, r.height / 2, tok::ink.withAlpha(0.12));
    if (fraction > 0)
        p.fillRoundedRect({r.x, r.y, std::max(r.height, r.width * std::clamp(fraction, 0.0, 1.0)), r.height},
                          r.height / 2, fill);
}

// A line of samples scaled to the largest, filled under.
void sparkline(ui::Painter &p, const RectF &r, const std::deque<double> &v, Color c)
{
    if (v.size() < 2)
        return;
    const double top = std::max(1.0, *std::max_element(v.begin(), v.end()));
    ui::Path line, area;
    const double step = r.width / double(v.size() - 1);
    for (size_t i = 0; i < v.size(); ++i) {
        const double x = r.x + step * i, y = r.bottom() - (v[i] / top) * r.height;
        if (i == 0) {
            line.moveTo({x, y});
            area.moveTo({x, r.bottom()});
            area.lineTo({x, y});
        } else {
            line.lineTo({x, y});
            area.lineTo({x, y});
        }
    }
    area.lineTo({r.right(), r.bottom()});
    area.close();
    p.fillPath(area, c.withAlpha(0.18));
    p.strokePath(line, c, 1.5);
}

std::string twoDigits(int v)
{
    return (v < 10 ? "0" : "") + std::to_string(v);
}

std::string hm(time_t t)
{
    std::tm tm {};
    localtime_r(&t, &tm);
    return twoDigits(tm.tm_hour) + ":" + twoDigits(tm.tm_min);
}

std::string mmssLong(int secs)
{
    secs = std::max(0, secs);
    const int h = secs / 3600, m = (secs / 60) % 60, s = secs % 60;
    return (h > 0 ? std::to_string(h) + ":" + twoDigits(m) : std::to_string(m)) + ":" + twoDigits(s);
}

// ---- State shared by the widgets (polled only while a page or card shows) -------------------

struct WidgetState {
    // Battery & devices.
    std::vector<PowerDevice> power;
    std::vector<std::string> bluetooth; // connected devices without a battery reading
    std::string powerProfile;           // power-saver, balanced, performance; empty without the daemon
    bool powerLoading = false;
    Clock::time_point powerAt;

    // Network.
    std::vector<WifiNetwork> wifi;
    std::vector<NetDevice> devices;
    bool wifiRadio = true;
    std::string address;
    bool netLoading = false;
    Clock::time_point netAt, netSeenAt;
    NetCounters counters;
    Clock::time_point countersAt;
    std::deque<double> down, up;
    double downRate = 0, upRate = 0;
    bool speedTesting = false;
    std::string speedResult;
    std::string connecting;

    // Downloads.
    std::vector<DownloadEntry> downloads;
    struct Recent {
        std::string path;
        uintmax_t size = 0;
        time_t mtime = 0;
    };
    std::vector<Recent> recent;
    Clock::time_point downloadsAt;
    std::set<int64_t> announced;
    bool downloadsPrimed = false;
    Clock::time_point reminderShownAt;

    // Clock.
    ClockState clock;
    bool clockLoaded = false;
    std::string ringing; // what rings now, shown until dismissed

    // Reminders.
    std::vector<Reminder> reminders;
    bool remindersLoaded = false;

    // Calculator.
    std::string calc;
    std::vector<std::pair<std::string, std::string>> calcHistory;

    // Translate.
    std::string trSource, trResult, trError, trTarget = "es", trDetected;
    bool trBusy = false;

    // Agents (Hi-Fi agent spaces).
    struct Space {
        std::string id, name, owner, state, task, url, title, lastAction;
        int step = 0, steps = 0;
        bool needsYou = false;
    };
    std::vector<Space> spaces;
    long long spacesStamp = -2;
};

WidgetState &ws()
{
    static WidgetState s;
    return s;
}

long long mtimeOf(const std::string &path)
{
    struct stat st {};
    return ::stat(path.c_str(), &st) == 0 ? (long long)st.st_mtime * 1000 + st.st_mtim.tv_nsec / 1000000 : -1;
}

// ---- Battery & devices ---------------------------------------------------------------------

void refreshPower(Island &island, bool force = false)
{
    auto &w = ws();
    if (w.powerLoading || (!force && ago(w.powerAt) < 20 && w.powerAt != Clock::time_point {}))
        return;
    w.powerLoading = true;
    w.powerAt = Clock::now();
    runAsync({"upower", "--dump"}, [&island](int, std::string out) {
        auto &w = ws();
        w.powerLoading = false;
        w.power = parseUpowerDump(out);
        island.refresh();
    });
    if (haveCommand("powerprofilesctl"))
        runAsync({"powerprofilesctl", "get"}, [&island](int code, std::string out) {
            while (!out.empty() && std::isspace(static_cast<unsigned char>(out.back())))
                out.pop_back();
            ws().powerProfile = code == 0 ? out : "";
            island.refresh();
        });
    if (haveCommand("bluetoothctl"))
        runAsync({"bluetoothctl", "devices", "Connected"}, [&island](int, std::string out) {
            std::vector<std::string> names;
            std::istringstream in(out);
            std::string line;
            while (std::getline(in, line)) {
                // "Device AA:BB:CC:DD:EE:FF Name with spaces"
                if (line.rfind("Device ", 0) != 0 || line.size() < 25)
                    continue;
                names.push_back(line.substr(25));
            }
            ws().bluetooth = names;
            island.refresh();
        });
}

std::string powerIcon(const PowerDevice &d)
{
    if (d.kind == "mouse")
        return "mouse-linear";
    if (d.kind == "keyboard")
        return "keyboard-linear";
    if (d.kind == "headset" || d.kind == "headphones")
        return "headphones-round-sound-linear";
    if (d.kind == "phone")
        return "smartphone-linear";
    if (d.kind == "gaming-input")
        return "gamepad-linear";
    if (d.state == "charging")
        return "battery-charge-linear";
    return d.percent < 20 ? "battery-low-linear" : d.percent < 60 ? "battery-half-linear" : "battery-full-linear";
}

Color levelColor(double pct, bool charging)
{
    if (charging)
        return tok::green;
    return pct <= 20 ? tok::red : pct <= 40 ? tok::amber : tok::green;
}

std::string stateText(const PowerDevice &d)
{
    std::string s = d.state == "charging"         ? "Charging"
                     : d.state == "fully-charged" ? "Fully charged"
                     : d.state == "pending-charge" ? "Not charging"
                     : d.state == "discharging"   ? "On battery"
                                                  : "";
    if (!d.timeLeft.empty() && (d.state == "charging" || d.state == "discharging"))
        s += (s.empty() ? "" : " · ") + d.timeLeft + (d.state == "charging" ? " to full" : " left");
    return s;
}

class BatteryPage : public Base
{
public:
    SizeF size(Island &) override
    {
        const auto &w = ws();
        const size_t rows = (w.power.empty() ? 0 : w.power.size() - (mainBattery() ? 1 : 0)) + w.bluetooth.size();
        return {440, 150 + 44.0 * std::max<size_t>(1, rows) + (w.powerProfile.empty() ? 0 : 46)};
    }
    std::string widgetIcon() const override { return "battery-full-linear"; }
    void open(const std::string &) override { m_opened = true; }

protected:
    static const PowerDevice *mainBattery()
    {
        for (const auto &d : ws().power)
            if (d.kind == "battery" && d.powerSupply)
                return &d;
        return nullptr;
    }

    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        refreshPower(island, m_opened);
        m_opened = false;
        auto &w = ws();
        header(p, s, "battery-full-linear", "Battery & Devices", tok::green, w.powerLoading ? "Updating…" : "");
        const PowerDevice *main = mainBattery();
        const RectF top {16, 46, s.width - 32, 88};
        p.fillRoundedRect(top, 16 * theme().roundness, tok::ink.withAlpha(0.06));
        if (main) {
            const bool charging = main->state == "charging";
            const Color c = levelColor(main->percent, charging);
            const PointF centre {top.x + 46, top.y + 44};
            ringArc(p, centre, 30, 6, main->percent / 100, c, c.withAlpha(0.2));
            text(p, std::to_string(int(std::lround(main->percent))) + "%", {centre.x - 30, centre.y - 10, 60, 20}, 15, 800,
                 tok::text, Align::Center, true);
            text(p, main->model.empty() ? "This computer" : main->model, {top.x + 92, top.y + 22, top.width - 104, 18},
                 14, 700, tok::text);
            text(p, stateText(*main), {top.x + 92, top.y + 44, top.width - 104, 16}, 12, 500, sec(0.65));
        } else {
            icon(p, "battery-charge-linear", {top.x + 22, top.y + 28, 32, 32}, sec(0.6));
            text(p, "No battery: on mains power", {top.x + 70, top.y + 26, top.width - 80, 18}, 14, 700, tok::text);
            text(p, haveCommand("upower") ? "Device batteries show below when connected."
                                          : "Install upower to read device batteries.",
                 {top.x + 70, top.y + 46, top.width - 80, 16}, 12, 500, sec(0.6));
        }
        double y = top.bottom() + 12;
        int rows = 0;
        for (const auto &d : w.power) {
            if (&d == main)
                continue;
            const bool charging = d.state == "charging";
            icon(p, powerIcon(d), {20, y + 10, 20, 20}, tok::text);
            std::string name = d.model.empty() ? d.vendor : d.model;
            if (name.empty())
                name = d.kind;
            text(p, name, {50, y + 4, s.width - 190, 18}, 13, 600, tok::text);
            text(p, stateText(d).empty() ? d.kind : stateText(d), {50, y + 22, s.width - 190, 14}, 11, 500, sec(0.55));
            meter(p, {s.width - 132, y + 16, 70, 8}, d.percent / 100, levelColor(d.percent, charging));
            text(p, std::to_string(int(std::lround(d.percent))) + "%", {s.width - 56, y + 10, 40, 18}, 12.5, 700,
                 tok::text, Align::Right, true);
            y += 44;
            ++rows;
        }
        for (const auto &name : w.bluetooth) {
            icon(p, "bluetooth-wave-linear", {20, y + 10, 20, 20}, tok::selectBlue);
            text(p, name, {50, y + 4, s.width - 120, 18}, 13, 600, tok::text);
            text(p, "Connected · no battery reading", {50, y + 22, s.width - 120, 14}, 11, 500, sec(0.55));
            y += 44;
            ++rows;
        }
        if (rows == 0) {
            text(p, "No other devices report a battery", {16, y + 10, s.width - 32, 18}, 12.5, 600, sec(0.55),
                 Align::Center);
            y += 44;
        }
        if (!w.powerProfile.empty()) {
            static const std::vector<std::string> ids = {"power-saver", "balanced", "performance"};
            const int sel = int(std::find(ids.begin(), ids.end(), w.powerProfile) - ids.begin());
            segmented(p, {16, y + 6, s.width - 32, 30}, {"Power saver", "Balanced", "Performance"}, sel,
                      [this](const RectF &r, std::function<void()> fn) { hit(r, std::move(fn)); },
                      [&island](int i) {
                          ws().powerProfile = ids[size_t(i)];
                          runAsync({"powerprofilesctl", "set", ids[size_t(i)]},
                                   [&island](int, std::string) { refreshPower(island, true); });
                      });
        }
    }

    bool m_opened = false;
};

void paintBatteryCard(ui::Painter &p, const RectF &r, Island &island)
{
    refreshPower(island);
    auto &w = ws();
    const PowerDevice *main = nullptr;
    for (const auto &d : w.power)
        if (d.kind == "battery" && d.powerSupply)
            main = &d;
    icon(p, "battery-full-linear", {r.x + 8, r.y + 8, 18, 18}, tok::green);
    text(p, "Battery", {r.x + 32, r.y + 9, r.width - 40, 16}, 12.5, 700, tok::text);
    if (main) {
        const bool charging = main->state == "charging";
        const Color c = levelColor(main->percent, charging);
        const PointF centre {r.x + 40, r.y + 70};
        ringArc(p, centre, 24, 5, main->percent / 100, c, c.withAlpha(0.2));
        text(p, std::to_string(int(std::lround(main->percent))) + "%", {centre.x - 24, centre.y - 9, 48, 18}, 13, 800,
             tok::text, Align::Center, true);
        text(p, charging ? "Charging" : stateText(*main), {r.x + 74, r.y + 54, r.width - 80, 16}, 11.5, 600, sec(0.7));
    } else {
        text(p, "On mains power", {r.x + 8, r.y + 50, r.width - 16, 16}, 12.5, 600, sec(0.7));
    }
    const size_t others = w.power.size() - (main ? 1 : 0) + w.bluetooth.size();
    text(p, others == 0 ? "No devices" : std::to_string(others) + (others == 1 ? " device" : " devices"),
         {r.x + (main ? 74 : 8), r.y + 74, r.width - 80, 16}, 11.5, 500, sec(0.55));
    // The two lowest devices as small meters.
    std::vector<const PowerDevice *> low;
    for (const auto &d : w.power)
        if (&d != main)
            low.push_back(&d);
    std::sort(low.begin(), low.end(), [](auto *a, auto *b) { return a->percent < b->percent; });
    double y = r.y + 102;
    for (size_t i = 0; i < low.size() && i < 1; ++i) {
        icon(p, powerIcon(*low[i]), {r.x + 8, y - 2, 14, 14}, sec(0.8));
        meter(p, {r.x + 28, y + 3, r.width - 70, 5}, low[i]->percent / 100, levelColor(low[i]->percent, false));
        text(p, std::to_string(int(low[i]->percent)) + "%", {r.right() - 40, y - 3, 34, 14}, 10.5, 700, sec(0.8),
             Align::Right, true);
        y += 16;
    }
}

// ---- Network -------------------------------------------------------------------------------

void refreshNetwork(Island &island, bool force = false)
{
    auto &w = ws();
    w.netSeenAt = Clock::now();
    if (w.netLoading || (!force && ago(w.netAt) < 15 && w.netAt != Clock::time_point {}))
        return;
    if (!haveCommand("nmcli"))
        return;
    w.netLoading = true;
    w.netAt = Clock::now();
    runAsync({"nmcli", "-t", "-f", "DEVICE,TYPE,STATE,CONNECTION", "device"}, [&island](int, std::string out) {
        auto &w = ws();
        w.devices = parseNmcliDevices(out);
        std::string dev;
        for (const auto &d : w.devices)
            if (d.state == "connected" && d.type != "loopback" && d.type != "bridge") {
                dev = d.device;
                break;
            }
        if (dev.empty()) {
            w.address.clear();
            island.refresh();
            return;
        }
        runAsync({"nmcli", "-g", "IP4.ADDRESS", "device", "show", dev}, [&island](int, std::string out) {
            const auto nl = out.find('\n');
            std::string a = out.substr(0, nl);
            const auto slash = a.find('/');
            ws().address = a.substr(0, slash);
            island.refresh();
        });
    });
    runAsync({"nmcli", "radio", "wifi"}, [](int, std::string out) { ws().wifiRadio = out.rfind("enabled", 0) == 0; });
    runAsync({"nmcli", "-t", "-f", "ACTIVE,SSID,SIGNAL,SECURITY", "device", "wifi", "list", "--rescan", force ? "yes" : "auto"},
             [&island](int, std::string out) {
                 auto &w = ws();
                 w.netLoading = false;
                 w.wifi = parseNmcliWifi(out);
                 island.refresh();
             });
}

// Called each second while the network widget shows: the throughput since the last sample.
void sampleThroughput()
{
    auto &w = ws();
    const NetCounters c = parseProcNetDev(readFile("/proc/net/dev", 64 << 10));
    const auto now = Clock::now();
    if (c.valid && w.counters.valid) {
        const double dt = std::max(0.2, std::chrono::duration<double>(now - w.countersAt).count());
        w.downRate = double(c.rx >= w.counters.rx ? c.rx - w.counters.rx : 0) / dt;
        w.upRate = double(c.tx >= w.counters.tx ? c.tx - w.counters.tx : 0) / dt;
        w.down.push_back(w.downRate);
        w.up.push_back(w.upRate);
        while (w.down.size() > 40)
            w.down.pop_front();
        while (w.up.size() > 40)
            w.up.pop_front();
    }
    w.counters = c;
    w.countersAt = now;
}

void runSpeedTest(Island &island)
{
    auto &w = ws();
    if (w.speedTesting)
        return;
    w.speedTesting = true;
    w.speedResult = "Measuring…";
    // 25 MB from Cloudflare's speed test service; the connect time stands in for latency.
    runAsync({"curl", "-s", "-o", "/dev/null", "--max-time", "30", "-w", "%{size_download} %{time_total} %{time_connect}",
              "https://speed.cloudflare.com/__down?bytes=25000000"},
             [&island](int code, std::string out) {
                 auto &w = ws();
                 w.speedTesting = false;
                 double bytes = 0, total = 0, connect = 0;
                 std::istringstream in(out);
                 in >> bytes >> total >> connect;
                 if (code != 0 && bytes <= 0) {
                     w.speedResult = "Could not reach the test server";
                 } else if (total > 0) {
                     char buf[96];
                     snprintf(buf, sizeof buf, "%.1f Mb/s down · %.0f ms to connect", bytes * 8 / total / 1e6,
                              connect * 1000);
                     w.speedResult = buf;
                 }
                 island.refresh();
             });
}

class NetworkPage : public Base
{
public:
    SizeF size(Island &) override
    {
        const size_t n = std::min<size_t>(5, ws().wifi.size());
        return {460, 238 + 38.0 * n + (m_password.empty() ? 0 : 44)};
    }
    std::string widgetIcon() const override { return "wi-fi-router-minimalistic-linear"; }
    void open(const std::string &) override { m_force = true; }
    bool wantsKeyboard(Island &) override { return !m_password.empty(); }
    bool key(uint32_t key, const std::string &t, Island &island) override
    {
        if (m_password.empty())
            return false;
        if (key == kEscape) {
            m_password.clear();
            m_secret.clear();
        } else if (key == kBackSpace) {
            popUtf8(m_secret);
        } else if (key == kReturn || key == kKpEnter) {
            connect(island, m_password, m_secret);
            m_password.clear();
            m_secret.clear();
        } else if (!t.empty() && static_cast<unsigned char>(t[0]) >= 0x20) {
            m_secret += t;
        }
        island.refresh();
        return true;
    }

protected:
    static void connect(Island &island, const std::string &ssid, const std::string &secret)
    {
        auto &w = ws();
        w.connecting = ssid;
        std::vector<std::string> cmd = {"nmcli", "device", "wifi", "connect", ssid};
        if (!secret.empty()) {
            cmd.push_back("password");
            cmd.push_back(secret);
        }
        runAsync(cmd, [&island, ssid](int code, std::string out) {
            ws().connecting.clear();
            if (code == 0)
                island.toast("Connected", ssid, "check-circle-bold");
            else
                island.toast("Could not connect", out.empty() ? ssid : out.substr(0, 80), "danger-triangle-bold");
            refreshNetwork(island, true);
        });
    }

    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        refreshNetwork(island, m_force);
        m_force = false;
        auto &w = ws();
        if (!haveCommand("nmcli")) {
            header(p, s, "wi-fi-router-minimalistic-linear", "Network", tok::selectBlue);
            text(p, "NetworkManager (nmcli) is not installed", {16, 80, s.width - 32, 18}, 13, 600, sec(0.7), Align::Center);
            return;
        }
        const WifiNetwork *active = nullptr;
        for (const auto &n : w.wifi)
            if (n.active)
                active = &n;
        std::string wired;
        for (const auto &d : w.devices)
            if (d.type == "ethernet" && d.state == "connected")
                wired = d.connection;
        header(p, s, "wi-fi-router-minimalistic-linear", "Network", tok::selectBlue, w.address);
        // Wi-Fi switch.
        const RectF sw {s.width - 60, 46, 44, 26};
        text(p, "Wi-Fi", {16, 48, 80, 22}, 13.5, 700, tok::text);
        toggleSwitch(p, sw, w.wifiRadio);
        hit(sw, [&island] {
            auto &w = ws();
            w.wifiRadio = !w.wifiRadio;
            runAsync({"nmcli", "radio", "wifi", w.wifiRadio ? "on" : "off"},
                     [&island](int, std::string) { refreshNetwork(island, true); });
        });
        std::string status = active ? active->ssid + " · " + std::to_string(active->signal) + "%"
                             : !wired.empty() ? "Wired: " + wired
                             : w.wifiRadio    ? "Not connected"
                                              : "Wi-Fi is off";
        if (!w.connecting.empty())
            status = "Joining " + w.connecting + "…";
        text(p, status, {80, 50, s.width - 150, 18}, 12.5, 600, sec(0.7));
        // Throughput: now, and the last 40 seconds.
        const RectF graph {16, 84, s.width - 32, 70};
        p.fillRoundedRect(graph, 14 * theme().roundness, tok::ink.withAlpha(0.06));
        sparkline(p, graph.adjusted(10, 26, -10, -8), w.down, tok::selectBlue);
        sparkline(p, graph.adjusted(10, 26, -10, -8), w.up, tok::green);
        icon(p, "arrow-down-linear", {graph.x + 10, graph.y + 8, 14, 14}, tok::selectBlue);
        text(p, bitRate(w.downRate), {graph.x + 28, graph.y + 6, 110, 18}, 12.5, 700, tok::text, Align::Left, true);
        icon(p, "arrow-up-linear", {graph.x + 140, graph.y + 8, 14, 14}, tok::green);
        text(p, bitRate(w.upRate), {graph.x + 158, graph.y + 6, 110, 18}, 12.5, 700, tok::text, Align::Left, true);
        // Speed test.
        const RectF test {16, graph.bottom() + 10, 120, 30};
        button(p, test, w.speedTesting ? "Testing…" : "Speed test", tok::control, tok::text);
        hit(test, [&island] { runSpeedTest(island); });
        text(p, w.speedResult, {test.right() + 12, test.y + 6, s.width - test.right() - 28, 18}, 12, 600, sec(0.75));
        // Nearby networks.
        double y = test.bottom() + 12;
        text(p, "Networks", {16, y, 120, 16}, 11.5, 700, sec(0.55));
        const RectF rescan {s.width - 40, y - 4, 24, 24};
        icon(p, "refresh-linear", rescan.adjusted(3, 3, -3, -3), w.netLoading ? sec(0.35) : sec(0.75));
        hit(rescan, [&island] { refreshNetwork(island, true); });
        y += 20;
        size_t shown = 0;
        for (const auto &n : w.wifi) {
            if (shown++ >= 5)
                break;
            const RectF row {12, y, s.width - 24, 34};
            if (n.active)
                p.fillRoundedRect(row, 10, tok::selectBlue.withAlpha(0.16));
            // Signal bars.
            for (int b = 0; b < 4; ++b) {
                const double h = 4 + b * 3;
                const bool lit = n.signal >= 15 + b * 22;
                p.fillRoundedRect({row.x + 10 + b * 5, row.y + 24 - h, 3, h}, 1.5, lit ? tok::text : tok::ink.withAlpha(0.2));
            }
            text(p, n.ssid, {row.x + 40, row.y + 8, row.width - 150, 18}, 13, n.active ? 700 : 600, tok::text);
            if (!n.security.empty() && n.security != "--")
                icon(p, "lock-keyhole-linear", {row.right() - 92, row.y + 10, 14, 14}, sec(0.5));
            text(p, n.active ? "Connected" : "Join", {row.right() - 72, row.y + 8, 62, 18}, 12, 700,
                 n.active ? tok::green : tok::selectBlue, Align::Right);
            if (!n.active)
                hit(row, [this, &island, n] {
                    // Known networks and open ones connect at once; a new secured one asks for its key.
                    runAsync({"nmcli", "-t", "-f", "NAME", "connection", "show"}, [this, &island, n](int, std::string out) {
                        std::istringstream in(out);
                        std::string line;
                        bool known = false;
                        while (std::getline(in, line))
                            known |= splitNmcli(line)[0] == n.ssid;
                        if (known || n.security.empty() || n.security == "--") {
                            connect(island, n.ssid, "");
                        } else {
                            m_password = n.ssid;
                            m_secret.clear();
                            island.grabKeyboard();
                        }
                        island.refresh();
                    });
                });
            y += 38;
        }
        if (w.wifi.empty() && w.wifiRadio)
            text(p, w.netLoading ? "Scanning…" : "No networks in range", {16, y + 6, s.width - 32, 18}, 12.5, 600, sec(0.55),
                 Align::Center);
        if (!m_password.empty()) {
            const RectF f {16, s.height - 40, s.width - 120, 30};
            field(p, f, std::string(m_secret.size(), '*'), "Password for " + m_password, true);
            const RectF join {f.right() + 8, f.y, s.width - f.right() - 24, 30};
            button(p, join, "Join", tok::selectBlue, tok::white);
            hit(join, [this, &island] {
                connect(island, m_password, m_secret);
                m_password.clear();
                m_secret.clear();
            });
        }
    }

    bool m_force = false;
    std::string m_password; // the network asking for its key
    std::string m_secret;
};

void paintNetworkCard(ui::Painter &p, const RectF &r, Island &island)
{
    refreshNetwork(island);
    auto &w = ws();
    const WifiNetwork *active = nullptr;
    for (const auto &n : w.wifi)
        if (n.active)
            active = &n;
    icon(p, "wi-fi-router-minimalistic-linear", {r.x + 8, r.y + 8, 18, 18}, tok::selectBlue);
    text(p, active ? active->ssid : w.address.empty() ? "Offline" : "Wired", {r.x + 32, r.y + 9, r.width - 40, 16}, 12.5,
         700, tok::text);
    sparkline(p, {r.x + 8, r.y + 34, r.width - 16, 40}, w.down, tok::selectBlue);
    sparkline(p, {r.x + 8, r.y + 34, r.width - 16, 40}, w.up, tok::green);
    text(p, "↓ " + bitRate(w.downRate), {r.x + 8, r.y + 84, r.width / 2, 16}, 11.5, 700, tok::text, Align::Left, true);
    text(p, "↑ " + bitRate(w.upRate), {r.x + r.width / 2, r.y + 84, r.width / 2 - 8, 16}, 11.5, 700, tok::text,
         Align::Right, true);
    text(p, w.address, {r.x + 8, r.y + 104, r.width - 16, 14}, 10.5, 500, sec(0.5));
}

// ---- Downloads -----------------------------------------------------------------------------

std::vector<std::string> downloadLogs()
{
    return {home() + "/.local/share/hi-fi/downloads.tsv", home() + "/.local/share/nexiloop/ask/downloads.tsv"};
}

std::string downloadsFolder()
{
    std::string dir = home() + "/Downloads";
    const std::string dirs = readFile(home() + "/.config/user-dirs.dirs", 16 << 10);
    std::istringstream in(dirs);
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("XDG_DOWNLOAD_DIR=", 0) != 0)
            continue;
        std::string v = line.substr(17);
        if (v.size() >= 2 && v.front() == '"')
            v = v.substr(1, v.size() - 2);
        if (v.rfind("$HOME", 0) == 0)
            v = home() + v.substr(5);
        if (!v.empty())
            dir = v;
    }
    return dir;
}

// Re-reads the browser's logs when they change and the folder at most every 5 seconds.
void refreshDownloads(bool force = false, bool folder = true)
{
    auto &w = ws();
    static long long stamps[2] = {-2, -2};
    const auto logs = downloadLogs();
    bool changed = force;
    for (size_t i = 0; i < logs.size(); ++i) {
        const long long m = mtimeOf(logs[i]);
        changed |= m != stamps[i];
        stamps[i] = m;
    }
    if (changed) {
        std::vector<DownloadEntry> all;
        for (const auto &log : logs)
            for (auto &d : parseDownloadsTsv(readFile(log, 1 << 20)))
                all.push_back(std::move(d));
        std::stable_sort(all.begin(), all.end(), [](const auto &a, const auto &b) { return a.id > b.id; });
        // The same file logged by both (Hi-Fi took over Ask's log) once.
        std::set<std::string> seen;
        std::vector<DownloadEntry> unique;
        for (auto &d : all)
            if (seen.insert(d.path + "|" + std::to_string(d.id)).second)
                unique.push_back(std::move(d));
        w.downloads = std::move(unique);
    }
    if (!folder || (!force && ago(w.downloadsAt) < 5 && w.downloadsAt != Clock::time_point {}))
        return;
    w.downloadsAt = Clock::now();
    std::vector<WidgetState::Recent> recent;
    std::error_code ec;
    for (const auto &e : fs::directory_iterator(downloadsFolder(), fs::directory_options::skip_permission_denied, ec)) {
        const std::string name = e.path().filename().string();
        if (name.empty() || name[0] == '.' || name.ends_with(".part") || name.ends_with(".crdownload"))
            continue;
        struct stat st {};
        if (::stat(e.path().c_str(), &st) != 0)
            continue;
        recent.push_back({e.path().string(), S_ISDIR(st.st_mode) ? 0 : uintmax_t(st.st_size), st.st_mtime});
    }
    std::sort(recent.begin(), recent.end(), [](const auto &a, const auto &b) { return a.mtime > b.mtime; });
    if (recent.size() > 12)
        recent.resize(12);
    w.recent = std::move(recent);
}

std::string fileIcon(const std::string &path)
{
    std::string ext = fs::path(path).extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".webp" || ext == ".gif" || ext == ".heic")
        return "gallery-linear";
    if (ext == ".mp3" || ext == ".flac" || ext == ".ogg" || ext == ".m4a" || ext == ".wav" || ext == ".opus")
        return "music-note-2-linear";
    if (ext == ".mp4" || ext == ".mkv" || ext == ".webm" || ext == ".mov")
        return "videocamera-linear";
    if (ext == ".zip" || ext == ".gz" || ext == ".xz" || ext == ".zst" || ext == ".7z" || ext == ".tar" || ext == ".deb")
        return "zip-file-linear";
    if (fs::is_directory(path))
        return "folder-linear";
    return "file-text-linear";
}

void openPath(const std::string &path)
{
    runAsync({"xdg-open", path});
}

// The file manager with the file selected, or its folder when no file manager answers.
void showInFolder(const std::string &path)
{
    runAsync({"dbus-send", "--session", "--print-reply", "--dest=org.freedesktop.FileManager1",
              "/org/freedesktop/FileManager1", "org.freedesktop.FileManager1.ShowItems",
              "array:string:" + base::url::fromLocalFile(path), "string:"},
             [path](int code, std::string) {
                 if (code != 0)
                     openPath(fs::path(path).parent_path().string());
             });
}

class DownloadsPage : public Base
{
public:
    SizeF size(Island &) override
    {
        const auto &w = ws();
        const size_t active = std::min<size_t>(3, std::count_if(w.downloads.begin(), w.downloads.end(),
                                                                [](const auto &d) { return d.state == "running"; }));
        return {480, 96 + 52.0 * active + 46.0 * std::min<size_t>(5, std::max<size_t>(1, w.recent.size()))};
    }
    std::string widgetIcon() const override { return "download-minimalistic-linear"; }
    void open(const std::string &) override { refreshDownloads(true); }
    bool animating(Island &) override
    {
        const auto &d = ws().downloads;
        return std::any_of(d.begin(), d.end(), [](const auto &e) { return e.state == "running"; });
    }
    bool dragStart(PointF pt, Island &, ui::DragSource &source) override
    {
        for (const auto &[r, path] : m_rows) {
            if (!r.contains(pt))
                continue;
            const std::string uri = base::url::fromLocalFile(path) + "\r\n";
            source.mimeTypes = {"text/uri-list"};
            source.data = [uri](const std::string &) { return uri; };
            source.actions = ui::CopyAction;
            return true;
        }
        return false;
    }

protected:
    void draw(ui::Painter &p, SizeF s, Island &) override
    {
        refreshDownloads();
        auto &w = ws();
        m_rows.clear();
        const std::string folder = downloadsFolder();
        header(p, s, "download-minimalistic-linear", "Downloads", tok::selectBlue);
        const RectF openFolder {s.width - 120, 12, 104, 26};
        button(p, openFolder, "Open folder", tok::control, tok::text, 12);
        hit(openFolder, [folder] { openPath(folder); });
        double y = 50;
        int active = 0;
        for (const auto &d : w.downloads) {
            if (d.state != "running" || active >= 3)
                continue;
            ++active;
            const RectF row {12, y, s.width - 24, 46};
            p.fillRoundedRect(row, 12, tok::ink.withAlpha(0.06));
            icon(p, fileIcon(d.path), {row.x + 12, row.y + 12, 22, 22}, tok::selectBlue);
            const std::string name = fs::path(d.path).filename().string();
            text(p, name.empty() ? d.url : name, {row.x + 44, row.y + 6, row.width - 140, 18}, 13, 600, tok::text);
            const double frac = d.total > 0 ? double(d.bytes) / double(d.total) : 0;
            meter(p, {row.x + 44, row.y + 30, row.width - 140, 5}, d.total > 0 ? frac : std::fmod(nowSeconds() * 0.4, 1.0),
                  tok::selectBlue);
            const std::string amount = humanBytes(double(d.bytes)) + (d.total > 0 ? " of " + humanBytes(double(d.total)) : "");
            text(p, amount, {row.right() - 92, row.y + 14, 80, 18}, 11, 600, sec(0.7), Align::Right, true);
            y += 52;
        }
        text(p, active ? "Recent" : "Recent in " + fs::path(folder).filename().string(), {16, y + 2, 240, 16}, 11.5, 700,
             sec(0.55));
        y += 22;
        if (w.recent.empty())
            text(p, "Nothing downloaded yet", {16, y + 10, s.width - 32, 18}, 12.5, 600, sec(0.55), Align::Center);
        size_t shown = 0;
        for (const auto &r : w.recent) {
            if (shown++ >= 5)
                break;
            const RectF row {12, y, s.width - 24, 40};
            m_rows.emplace_back(row, r.path);
            icon(p, fileIcon(r.path), {row.x + 10, row.y + 10, 20, 20}, sec(0.85));
            text(p, fs::path(r.path).filename().string(), {row.x + 40, row.y + 4, row.width - 150, 18}, 13, 600, tok::text);
            const long age = long(time(nullptr) - r.mtime);
            const std::string when = age < 60      ? "Just now"
                                     : age < 3600  ? std::to_string(age / 60) + " min ago"
                                     : age < 86400 ? std::to_string(age / 3600) + " h ago"
                                                   : std::to_string(age / 86400) + " d ago";
            text(p, (r.size ? humanBytes(double(r.size)) + " · " : "") + when, {row.x + 40, row.y + 22, row.width - 150, 14},
                 11, 500, sec(0.55));
            const RectF reveal {row.right() - 64, row.y + 8, 24, 24}, openBtn {row.right() - 34, row.y + 8, 24, 24};
            icon(p, "folder-open-linear", reveal.adjusted(3, 3, -3, -3), sec(0.75));
            icon(p, "square-arrow-right-up-linear", openBtn.adjusted(3, 3, -3, -3), sec(0.75));
            hit(row, [path = r.path] { openPath(path); });
            hit(reveal, [path = r.path] { showInFolder(path); });
            hit(openBtn, [path = r.path] { openPath(path); });
            y += 46;
        }
    }

    std::vector<std::pair<RectF, std::string>> m_rows;
};

void paintDownloadsCard(ui::Painter &p, const RectF &r, Island &island)
{
    (void)island;
    refreshDownloads();
    auto &w = ws();
    icon(p, "download-minimalistic-linear", {r.x + 8, r.y + 8, 18, 18}, tok::selectBlue);
    text(p, "Downloads", {r.x + 32, r.y + 9, r.width - 40, 16}, 12.5, 700, tok::text);
    double y = r.y + 34;
    for (const auto &d : w.downloads) {
        if (d.state != "running")
            continue;
        text(p, fs::path(d.path).filename().string(), {r.x + 8, y, r.width - 16, 16}, 12, 600, tok::text);
        meter(p, {r.x + 8, y + 19, r.width - 16, 4}, d.total > 0 ? double(d.bytes) / double(d.total) : 0.5, tok::selectBlue);
        y += 30;
        if (y > r.bottom() - 30)
            return;
    }
    for (const auto &f : w.recent) {
        icon(p, fileIcon(f.path), {r.x + 8, y + 1, 14, 14}, sec(0.7));
        text(p, fs::path(f.path).filename().string(), {r.x + 28, y, r.width - 36, 16}, 12, 500, sec(0.85));
        y += 22;
        if (y > r.bottom() - 18)
            break;
    }
    if (w.recent.empty() && w.downloads.empty())
        text(p, "Nothing downloaded yet", {r.x + 8, y, r.width - 16, 16}, 12, 500, sec(0.55));
}

// ---- Clock: timers, stopwatch, alarms ------------------------------------------------------

std::string clockFile()
{
    return dataDir() + "/clock.tsv";
}

ClockState &clockState()
{
    auto &w = ws();
    if (!w.clockLoaded) {
        w.clockLoaded = true;
        w.clock = parseClock(readFile(clockFile(), 1 << 20));
    }
    return w.clock;
}

void saveClock()
{
    std::error_code ec;
    fs::create_directories(dataDir(), ec);
    writeFileAtomic(clockFile(), serializeClock(clockState()));
}

int64_t nextId()
{
    static int64_t last = 0;
    last = std::max(last + 1, wallMs());
    return last;
}

void startTimer(int seconds, const std::string &label)
{
    ClockTimer t;
    t.id = nextId();
    t.duration = seconds;
    t.label = label.empty() ? mmssLong(seconds) + " timer" : label;
    t.endsAt = time(nullptr) + seconds;
    clockState().timers.push_back(t);
    saveClock();
}

std::string durationText(int secs)
{
    if (secs % 3600 == 0)
        return std::to_string(secs / 3600) + " h";
    if (secs % 60 == 0)
        return std::to_string(secs / 60) + " min";
    return mmssLong(secs);
}

class TimersPage : public Base
{
public:
    SizeF size(Island &) override
    {
        auto &c = clockState();
        const double ring = ws().ringing.empty() ? 0 : 56;
        if (m_tab == 0)
            return {480, 176 + ring + 46.0 * std::min<size_t>(4, c.timers.size())};
        if (m_tab == 1)
            return {480, 210 + ring + 26.0 * std::min<size_t>(5, c.stopwatch.laps.size())};
        return {480, (m_adding ? 268 : 120) + ring + 50.0 * std::min<size_t>(5, c.alarms.size())};
    }
    std::string widgetIcon() const override { return "alarm-linear"; }
    void open(const std::string &arg) override
    {
        m_tab = arg == "stopwatch" ? 1 : arg == "alarms" ? 2 : arg == "timers" ? 0 : m_tab;
    }
    bool animating(Island &) override
    {
        auto &c = clockState();
        return c.stopwatch.running || !c.timers.empty() || !ws().ringing.empty();
    }
    bool wantsKeyboard(Island &) override { return m_tab == 0 || (m_tab == 2 && m_adding); }
    bool key(uint32_t key, const std::string &t, Island &island) override
    {
        if (key == kEscape) {
            if (m_adding) {
                m_adding = false;
                return true;
            }
            return false;
        }
        std::string &f = m_tab == 0 ? m_custom : m_alarmLabel;
        if (key == kBackSpace)
            popUtf8(f);
        else if (key == kReturn || key == kKpEnter)
            submit(island);
        else if (!t.empty() && static_cast<unsigned char>(t[0]) >= 0x20)
            f += t;
        else
            return false;
        return true;
    }

protected:
    // "10", "10m", "1h30", "90s", "1:30", "25 min tea": seconds, and the rest as the label.
    static int parseDuration(const std::string &in, std::string &label)
    {
        std::istringstream ss(in);
        std::string word, rest;
        int total = 0;
        bool any = false;
        while (ss >> word) {
            std::string lw = word;
            std::transform(lw.begin(), lw.end(), lw.begin(), [](unsigned char c) { return char(std::tolower(c)); });
            int part = 0;
            size_t i = 0;
            bool parsed = false;
            if (lw.find(':') != std::string::npos) {
                int m = 0, s = 0;
                if (sscanf(lw.c_str(), "%d:%d", &m, &s) == 2) {
                    part = m * 60 + s;
                    parsed = true;
                }
            } else {
                while (i < lw.size()) {
                    size_t j = i;
                    while (j < lw.size() && std::isdigit(static_cast<unsigned char>(lw[j])))
                        ++j;
                    if (j == i)
                        break;
                    const int n = std::stoi(lw.substr(i, j - i));
                    size_t k = j;
                    while (k < lw.size() && std::isalpha(static_cast<unsigned char>(lw[k])))
                        ++k;
                    const std::string u = lw.substr(j, k - j);
                    if (u.empty() || u[0] == 'm')
                        part += n * 60;
                    else if (u[0] == 'h')
                        part += n * 3600;
                    else if (u[0] == 's')
                        part += n;
                    else
                        break;
                    parsed = true;
                    i = k;
                }
                if (i != lw.size())
                    parsed = false;
            }
            if (!parsed && (lw == "min" || lw == "mins" || lw == "minutes" || lw == "hours" || lw == "hour" ||
                            lw == "h" || lw == "sec" || lw == "seconds" || lw == "s")) {
                // "25 min": the unit after the number.
                if (any && (lw[0] == 'h'))
                    total = total / 60 * 3600 + total % 60;
                else if (any && lw[0] == 's')
                    total = total / 60;
                continue;
            }
            if (parsed && part > 0) {
                total += part;
                any = true;
            } else {
                rest += (rest.empty() ? "" : " ") + word;
            }
        }
        label = rest;
        return any ? total : 0;
    }

    void submit(Island &island)
    {
        if (m_tab == 0) {
            std::string label;
            const int secs = parseDuration(m_custom, label);
            if (secs <= 0) {
                island.toast("Type a length", "such as 10, 1h30 or 25 min tea", "hourglass-linear");
                return;
            }
            startTimer(std::min(secs, 24 * 3600 * 7), label);
            m_custom.clear();
        } else if (m_tab == 2 && m_adding) {
            Alarm a;
            a.id = nextId();
            a.hour = m_hour;
            a.minute = m_minute;
            a.days = m_days;
            a.label = m_alarmLabel.empty() ? "Alarm" : m_alarmLabel;
            clockState().alarms.push_back(a);
            std::sort(clockState().alarms.begin(), clockState().alarms.end(),
                      [](const Alarm &x, const Alarm &y) { return x.hour * 60 + x.minute < y.hour * 60 + y.minute; });
            saveClock();
            m_adding = false;
            m_alarmLabel.clear();
            const time_t at = nextAlarm(a, time(nullptr));
            const long mins = long((at - time(nullptr)) / 60);
            island.toast("Alarm set", "Rings in " + (mins >= 60 ? std::to_string(mins / 60) + " h " : "") +
                                              std::to_string(mins % 60) + " min",
                         "alarm-linear");
        }
    }

    void ringingBanner(ui::Painter &p, SizeF s, double &y, Island &island);
    void drawTimers(ui::Painter &p, SizeF s, double y, Island &island);
    void drawStopwatch(ui::Painter &p, SizeF s, double y);
    void drawAlarms(ui::Painter &p, SizeF s, double y);

    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        header(p, s, "alarm-linear", "Clock", tok::amber);
        segmented(p, {s.width - 250, 12, 234, 28}, {"Timers", "Stopwatch", "Alarms"}, m_tab,
                  [this](const RectF &r, std::function<void()> fn) { hit(r, std::move(fn)); },
                  [this](int i) {
                      m_tab = i;
                      m_adding = false;
                  });
        double y = 50;
        ringingBanner(p, s, y, island);
        if (m_tab == 0)
            drawTimers(p, s, y, island);
        else if (m_tab == 1)
            drawStopwatch(p, s, y);
        else
            drawAlarms(p, s, y);
    }

    int m_tab = 0;
    std::string m_custom;
    bool m_adding = false;
    int m_hour = 7, m_minute = 0, m_days = 0;
    std::string m_alarmLabel;
};

void dismissRinging()
{
    auto &w = ws();
    w.ringing.clear();
    auto &c = clockState();
    c.timers.erase(std::remove_if(c.timers.begin(), c.timers.end(), [](const ClockTimer &t) { return t.fired; }),
                   c.timers.end());
    saveClock();
}

void TimersPage::ringingBanner(ui::Painter &p, SizeF s, double &y, Island &island)
{
    auto &w = ws();
    if (w.ringing.empty())
        return;
    const RectF b {12, y, s.width - 24, 48};
    const double pulse = reduceMotion() ? 0.3 : 0.22 + 0.12 * std::sin(nowSeconds() * 5);
    p.fillRoundedRect(b, 14, tok::amber.withAlpha(pulse));
    icon(p, "alarm-play-linear", {b.x + 12, b.y + 13, 22, 22}, tok::amber);
    text(p, w.ringing, {b.x + 44, b.y + 15, b.width - 230, 18}, 14, 700, tok::text);
    const RectF snooze {b.right() - 178, b.y + 9, 82, 30}, stop {b.right() - 90, b.y + 9, 80, 30};
    button(p, snooze, "Snooze", tok::control, tok::text);
    button(p, stop, "Stop", tok::amber, tok::black);
    hit(snooze, [&island] {
        const std::string what = ws().ringing;
        dismissRinging();
        startTimer(9 * 60, what + " (snoozed)");
        island.clearActivity("alarm");
    });
    hit(stop, [&island] {
        dismissRinging();
        island.clearActivity("alarm");
    });
    y += 56;
}

void TimersPage::drawTimers(ui::Painter &p, SizeF s, double y, Island &island)
{
    auto &c = clockState();
    // Presets, then a typed length.
    static const int presets[] = {60, 180, 300, 600, 900, 1800, 3600};
    const double pw = (s.width - 24 - 6 * 6) / 7;
    for (int i = 0; i < 7; ++i) {
        const RectF r {12 + i * (pw + 6), y, pw, 30};
        button(p, r, durationText(presets[i]), tok::control, tok::text, 12);
        hit(r, [secs = presets[i]] { startTimer(secs, ""); });
    }
    y += 40;
    const RectF f {12, y, s.width - 110, 32};
    field(p, f, m_custom, "Type a length: 25 min tea, 1h30, 90s", true);
    const RectF go {f.right() + 8, y, s.width - f.right() - 20, 32};
    button(p, go, "Start", tok::amber, tok::black);
    hit(go, [this, &island] { submit(island); });
    y += 44;
    if (c.timers.empty()) {
        text(p, "No timers running", {12, y + 8, s.width - 24, 18}, 12.5, 600, sec(0.5), Align::Center);
        return;
    }
    const time_t now = time(nullptr);
    size_t shown = 0;
    for (auto &t : c.timers) {
        if (shown++ >= 4)
            break;
        const RectF row {12, y, s.width - 24, 40};
        const int left = timerRemaining(t, now);
        const bool paused = t.endsAt == 0;
        ringArc(p, {row.x + 20, row.y + 20}, 13, 3, t.duration > 0 ? double(left) / t.duration : 0,
                t.fired ? tok::red : tok::amber, tok::ink.withAlpha(0.12));
        text(p, t.fired ? "Done" : mmssLong(left), {row.x + 44, row.y + 2, 120, 22}, 18, 700,
             paused ? sec(0.6) : tok::text, Align::Left, true);
        text(p, t.label, {row.x + 44, row.y + 23, row.width - 150, 14}, 11, 500, sec(0.6));
        const RectF pp {row.right() - 70, row.y + 6, 28, 28}, x {row.right() - 36, row.y + 6, 28, 28};
        if (!t.fired) {
            circle(p, pp, paused ? "play-linear" : "pause-linear", tok::control, tok::text, 14);
            hit(pp, [id = t.id] {
                for (auto &tt : clockState().timers) {
                    if (tt.id != id)
                        continue;
                    const time_t n = time(nullptr);
                    if (tt.endsAt == 0) {
                        tt.endsAt = n + tt.remaining;
                    } else {
                        tt.remaining = timerRemaining(tt, n);
                        tt.endsAt = 0;
                    }
                }
                saveClock();
            });
        }
        circle(p, x, "close-circle-linear", tok::control, tok::text, 14);
        hit(x, [id = t.id, &island] {
            auto &ts = clockState().timers;
            ts.erase(std::remove_if(ts.begin(), ts.end(), [id](const ClockTimer &tt) { return tt.id == id; }), ts.end());
            saveClock();
            if (ts.empty())
                island.clearActivity("clock");
        });
        y += 46;
    }
}

void TimersPage::drawStopwatch(ui::Painter &p, SizeF s, double y)
{
    auto &sw = clockState().stopwatch;
    const int64_t now = wallMs();
    const int64_t el = sw.elapsedMs(now);
    text(p, stopwatchText(el), {12, y + 4, s.width - 24, 56}, 44, 300, tok::text, Align::Center, true);
    y += 70;
    const RectF left {s.width / 2 - 110, y, 100, 34}, right {s.width / 2 + 10, y, 100, 34};
    button(p, left, sw.running ? "Lap" : "Reset", tok::control, (sw.running || el > 0) ? tok::text : sec(0.4));
    button(p, right, sw.running ? "Stop" : (el > 0 ? "Resume" : "Start"), sw.running ? tok::red : tok::green,
           tok::white);
    hit(left, [] {
        auto &sw = clockState().stopwatch;
        const int64_t n = wallMs();
        if (sw.running)
            sw.laps.push_back(sw.elapsedMs(n));
        else
            sw = Stopwatch {};
        saveClock();
    });
    hit(right, [] {
        auto &sw = clockState().stopwatch;
        const int64_t n = wallMs();
        if (sw.running) {
            sw.accumulatedMs = sw.elapsedMs(n);
            sw.running = false;
        } else {
            sw.startedMs = n;
            sw.running = true;
        }
        saveClock();
    });
    y += 46;
    // Laps, newest first, with the split since the lap before; the best green, the worst red.
    const auto &laps = sw.laps;
    if (laps.empty()) {
        text(p, "Laps show here", {12, y + 4, s.width - 24, 16}, 12, 500, sec(0.45), Align::Center);
        return;
    }
    std::vector<int64_t> splits;
    for (size_t i = 0; i < laps.size(); ++i)
        splits.push_back(laps[i] - (i ? laps[i - 1] : 0));
    const auto best = std::min_element(splits.begin(), splits.end()) - splits.begin();
    const auto worst = std::max_element(splits.begin(), splits.end()) - splits.begin();
    for (size_t k = 0; k < laps.size() && k < 5; ++k) {
        const size_t i = laps.size() - 1 - k;
        const Color c = splits.size() > 1 && long(i) == best    ? tok::green
                        : splits.size() > 1 && long(i) == worst ? tok::red
                                                                : tok::text;
        text(p, "Lap " + std::to_string(i + 1), {40, y, 120, 18}, 12.5, 600, c);
        text(p, stopwatchText(splits[i]), {s.width / 2 - 60, y, 120, 18}, 12.5, 600, c, Align::Center, true);
        text(p, stopwatchText(laps[i]), {s.width - 160, y, 120, 18}, 12.5, 500, sec(0.6), Align::Right, true);
        p.drawHorizontalLine(40, y + 22, s.width - 80, tok::ink.withAlpha(0.06));
        y += 26;
    }
}

void TimersPage::drawAlarms(ui::Painter &p, SizeF s, double y)
{
    auto &c = clockState();
    const time_t now = time(nullptr);
    size_t shown = 0;
    for (auto &a : c.alarms) {
        if (shown++ >= 5)
            break;
        const RectF row {12, y, s.width - 24, 44};
        text(p, two(a.hour) + ":" + two(a.minute), {row.x + 8, row.y + 2, 110, 28}, 24, 300,
             a.enabled ? tok::text : sec(0.4), Align::Left, true);
        std::string sub = a.label + " · " + alarmDays(a.days);
        if (a.enabled) {
            const long mins = long((nextAlarm(a, now) - now) / 60);
            sub += " · in " + (mins >= 60 ? std::to_string(mins / 60) + " h " : "") + std::to_string(mins % 60) + " min";
        }
        text(p, sub, {row.x + 112, row.y + 14, row.width - 220, 16}, 11.5, 500, sec(0.6));
        const RectF sw {row.right() - 92, row.y + 10, 44, 24}, del {row.right() - 36, row.y + 8, 28, 28};
        toggleSwitch(p, sw, a.enabled);
        hit(sw, [id = a.id] {
            for (auto &x : clockState().alarms)
                if (x.id == id)
                    x.enabled = !x.enabled;
            saveClock();
        });
        circle(p, del, "trash-bin-minimalistic-linear", tok::control, tok::text, 14);
        hit(del, [id = a.id] {
            auto &as = clockState().alarms;
            as.erase(std::remove_if(as.begin(), as.end(), [id](const Alarm &x) { return x.id == id; }), as.end());
            saveClock();
        });
        p.drawHorizontalLine(row.x + 8, row.bottom() + 2, row.width - 16, tok::ink.withAlpha(0.06));
        y += 50;
    }
    if (c.alarms.empty() && !m_adding)
        text(p, "No alarms", {12, y + 4, s.width - 24, 18}, 12.5, 600, sec(0.5), Align::Center);
    if (!m_adding) {
        const RectF add {s.width / 2 - 70, std::max(y + 4, 98.0) + (c.alarms.empty() ? 22 : 0), 140, 32};
        button(p, add, "Add alarm", tok::amber, tok::black);
        hit(add, [this] {
            m_adding = true;
            std::tm tm {};
            const time_t n = time(nullptr) + 3600;
            localtime_r(&n, &tm);
            m_hour = tm.tm_hour;
            m_minute = 0;
            m_days = 0;
        });
        return;
    }
    // The new alarm: hour and minute steppers, days, a label.
    const RectF box {12, y + 4, s.width - 24, 214};
    p.fillRoundedRect(box, 14, tok::ink.withAlpha(0.06));
    const double cx = s.width / 2;
    auto stepper = [&](double x, int &value, int mod, int step) {
        const RectF up {x, box.y + 10, 64, 20}, down {x, box.y + 76, 64, 20};
        icon(p, "alt-arrow-up-linear", up.adjusted(22, 0, -22, 0), sec(0.8));
        icon(p, "alt-arrow-down-linear", down.adjusted(22, 0, -22, 0), sec(0.8));
        text(p, two(value), {x, box.y + 32, 64, 42}, 36, 300, tok::text, Align::Center, true);
        hit(up, [&value, mod, step] { value = (value + step) % mod; });
        hit(down, [&value, mod, step] { value = (value - step + mod) % mod; });
    };
    stepper(cx - 76, m_hour, 24, 1);
    text(p, ":", {cx - 10, box.y + 32, 20, 42}, 34, 300, tok::text, Align::Center);
    stepper(cx + 12, m_minute, 60, 5);
    static const char *names[] = {"S", "M", "T", "W", "T", "F", "S"};
    const double dw = 30, gap = 8, dx = cx - (7 * dw + 6 * gap) / 2;
    for (int d = 0; d < 7; ++d) {
        const RectF r {dx + d * (dw + gap), box.y + 104, dw, dw};
        const bool on = m_days & (1 << d);
        p.fillEllipse(r, on ? tok::amber : tok::control);
        text(p, names[d], r, 12, 700, on ? tok::black : tok::text, Align::Center);
        hit(r, [this, d] { m_days ^= 1 << d; });
    }
    field(p, {box.x + 12, box.y + 144, box.width - 24, 28}, m_alarmLabel, "Label (optional)", true);
    const RectF cancel {box.right() - 196, box.y + 178, 88, 28}, save {box.right() - 100, box.y + 178, 88, 28};
    text(p, alarmDays(m_days), {box.x + 14, box.y + 184, 160, 16}, 11.5, 600, sec(0.6));
    button(p, cancel, "Cancel", tok::control, tok::text);
    button(p, save, "Save", tok::amber, tok::black);
    hit(cancel, [this] { m_adding = false; });
    hit(save, [this] {
        // submit() needs the island only for its toast; the tick shows it ringing later.
        Alarm a;
        a.id = nextId();
        a.hour = m_hour;
        a.minute = m_minute;
        a.days = m_days;
        a.label = m_alarmLabel.empty() ? "Alarm" : m_alarmLabel;
        auto &as = clockState().alarms;
        as.push_back(a);
        std::sort(as.begin(), as.end(),
                  [](const Alarm &x, const Alarm &y) { return x.hour * 60 + x.minute < y.hour * 60 + y.minute; });
        saveClock();
        m_adding = false;
        m_alarmLabel.clear();
    });
}

void paintTimersCard(ui::Painter &p, const RectF &r, Island &)
{
    auto &c = clockState();
    auto &w = ws();
    icon(p, "alarm-linear", {r.x + 8, r.y + 8, 18, 18}, tok::amber);
    text(p, "Clock", {r.x + 32, r.y + 9, r.width - 40, 16}, 12.5, 700, tok::text);
    const time_t now = time(nullptr);
    if (!w.ringing.empty()) {
        text(p, w.ringing, {r.x + 8, r.y + 44, r.width - 16, 20}, 15, 700, tok::amber);
        text(p, "Click to stop", {r.x + 8, r.y + 70, r.width - 16, 16}, 11.5, 500, sec(0.6));
        return;
    }
    if (!c.timers.empty()) {
        const auto &t = c.timers.front();
        const int left = timerRemaining(t, now);
        text(p, mmssLong(left), {r.x + 8, r.y + 40, r.width - 16, 34}, 26, 700, tok::text, Align::Left, true);
        text(p, t.label, {r.x + 8, r.y + 78, r.width - 16, 16}, 11.5, 500, sec(0.6));
        meter(p, {r.x + 8, r.y + 102, r.width - 16, 5}, t.duration > 0 ? 1 - double(left) / t.duration : 0, tok::amber);
        return;
    }
    if (c.stopwatch.running || c.stopwatch.accumulatedMs > 0) {
        text(p, stopwatchText(c.stopwatch.elapsedMs(wallMs())), {r.x + 8, r.y + 40, r.width - 16, 34}, 24, 600, tok::text,
             Align::Left, true);
        text(p, c.stopwatch.running ? "Stopwatch" : "Stopwatch paused", {r.x + 8, r.y + 78, r.width - 16, 16}, 11.5, 500,
             sec(0.6));
        return;
    }
    time_t soonest = 0;
    const Alarm *next = nullptr;
    for (const auto &a : c.alarms) {
        const time_t at = a.enabled ? nextAlarm(a, now) : 0;
        if (at && (!soonest || at < soonest)) {
            soonest = at;
            next = &a;
        }
    }
    if (next) {
        text(p, two(next->hour) + ":" + two(next->minute), {r.x + 8, r.y + 40, r.width - 16, 34}, 26, 600, tok::text,
             Align::Left, true);
        text(p, next->label + " · " + alarmDays(next->days), {r.x + 8, r.y + 78, r.width - 16, 16}, 11.5, 500, sec(0.6));
    } else {
        text(p, "No timers", {r.x + 8, r.y + 44, r.width - 16, 18}, 14, 700, tok::text);
        text(p, "Click to start one", {r.x + 8, r.y + 68, r.width - 16, 16}, 11.5, 500, sec(0.6));
    }
}

// ---- World clock ---------------------------------------------------------------------------

std::vector<std::string> worldZones()
{
    auto zones = split(nexiloop::Config::instance().value("Island/WorldClocks", "Europe/London,America/New_York,Asia/Tokyo"),
                       ',');
    std::vector<std::string> valid;
    const time_t now = time(nullptr);
    for (const auto &z : zones)
        if (zoneTime(z, now).valid && std::find(valid.begin(), valid.end(), z) == valid.end())
            valid.push_back(z);
    return valid;
}

int localOffsetMinutes(time_t now)
{
    std::tm tm {};
    localtime_r(&now, &tm);
    return int(tm.tm_gmtoff / 60);
}

void analogClock(ui::Painter &p, PointF c, double radius, int hour, int minute, bool day)
{
    p.fillEllipse({c.x - radius, c.y - radius, radius * 2, radius * 2}, day ? tok::white : tok::ink.withAlpha(0.1));
    const Color hand = day ? tok::black : tok::text;
    for (int i = 0; i < 12; ++i) {
        const double a = i * M_PI / 6;
        const double r1 = radius * 0.82, r2 = radius * (i % 3 == 0 ? 0.66 : 0.74);
        p.drawLine({c.x + std::sin(a) * r1, c.y - std::cos(a) * r1}, {c.x + std::sin(a) * r2, c.y - std::cos(a) * r2},
                   day ? Color::rgb(0x8E8E93) : sec(0.4), 1);
    }
    const double ma = minute * M_PI / 30, ha = (hour % 12 + minute / 60.0) * M_PI / 6;
    p.drawLine(c, {c.x + std::sin(ha) * radius * 0.48, c.y - std::cos(ha) * radius * 0.48}, hand, 2.5);
    p.drawLine(c, {c.x + std::sin(ma) * radius * 0.72, c.y - std::cos(ma) * radius * 0.72}, hand, 1.5);
    p.fillEllipse({c.x - 2, c.y - 2, 4, 4}, tok::amber);
}

class WorldClockPage : public Base
{
public:
    SizeF size(Island &) override
    {
        const size_t n = worldZones().size();
        return {480, m_adding ? 330.0 : 70 + 54.0 * std::max<size_t>(1, n)};
    }
    std::string widgetIcon() const override { return "global-linear"; }
    bool scroll(double dy, Island &) override
    {
        if (!m_adding)
            return false;
        m_scroll = std::max(0.0, m_scroll + dy);
        return true;
    }

protected:
    void draw(ui::Painter &p, SizeF s, Island &) override
    {
        const auto zones = worldZones();
        header(p, s, "global-linear", "World Clock", tok::teal);
        const RectF add {s.width - 104, 12, 88, 26};
        button(p, add, m_adding ? "Done" : "Add city", tok::control, tok::text, 12);
        hit(add, [this] {
            m_adding = !m_adding;
            m_scroll = 0;
        });
        const time_t now = time(nullptr);
        const int local = localOffsetMinutes(now);
        if (m_adding) {
            const auto &all = commonZones();
            const double cw = (s.width - 24) / 3;
            const double top = 48;
            p.save();
            p.clip({0, top, s.width, s.height - top});
            const double rows = std::ceil(all.size() / 3.0);
            m_scroll = std::min(m_scroll, std::max(0.0, rows * 34 - (s.height - top - 8)));
            for (size_t i = 0; i < all.size(); ++i) {
                const RectF r {12 + cw * (i % 3), top + 34 * double(i / 3) - m_scroll, cw - 6, 30};
                if (r.bottom() < top || r.y > s.height)
                    continue;
                const bool on = std::find(zones.begin(), zones.end(), all[i]) != zones.end();
                p.fillRoundedRect(r, 9, on ? tok::teal.withAlpha(0.25) : tok::control);
                const ZoneTime zt = zoneTime(all[i], now);
                text(p, zoneCity(all[i]), r.adjusted(10, 0, -50, 0), 12, 600, tok::text);
                text(p, two(zt.hour) + ":" + two(zt.minute), r.adjusted(0, 0, -10, 0), 11.5, 600, sec(0.6),
                     Align::Right, true);
                hit(r, [zone = all[i], on] {
                    auto z = worldZones();
                    if (on)
                        z.erase(std::find(z.begin(), z.end(), zone));
                    else
                        z.push_back(zone);
                    setConfig("Island/WorldClocks", join(z, ','));
                });
            }
            p.restore();
            return;
        }
        if (zones.empty()) {
            text(p, "Add a city to see its time", {16, 60, s.width - 32, 18}, 13, 600, sec(0.55), Align::Center);
            return;
        }
        double y = 50;
        for (size_t i = 0; i < zones.size(); ++i) {
            const ZoneTime zt = zoneTime(zones[i], now);
            const bool day = zt.hour >= 6 && zt.hour < 18;
            analogClock(p, {34, y + 24}, 20, zt.hour, zt.minute, day);
            text(p, zoneCity(zones[i]), {66, y + 6, 200, 20}, 15, 700, tok::text);
            const std::string when = zt.dayDiff < 0 ? "Yesterday" : zt.dayDiff > 0 ? "Tomorrow" : "Today";
            text(p, when + ", " + offsetText(zt.offsetMinutes - local) + (zt.abbrev.empty() ? "" : " · " + zt.abbrev),
                 {66, y + 27, 240, 16}, 11.5, 500, sec(0.6));
            text(p, two(zt.hour) + ":" + two(zt.minute), {s.width - 190, y + 6, 120, 36}, 28, 300, tok::text, Align::Right,
                 true);
            const RectF del {s.width - 50, y + 12, 24, 24};
            icon(p, "close-circle-linear", del.adjusted(2, 2, -2, -2), sec(0.5));
            hit(del, [zone = zones[i]] {
                auto z = worldZones();
                z.erase(std::remove(z.begin(), z.end(), zone), z.end());
                setConfig("Island/WorldClocks", join(z, ','));
            });
            const size_t from = i;
            const RectF upBtn {s.width - 70, y + 14, 18, 20};
            if (from > 0) {
                icon(p, "alt-arrow-up-linear", upBtn, sec(0.4));
                hit(upBtn, [from] {
                    auto z = worldZones();
                    std::swap(z[from], z[from - 1]);
                    setConfig("Island/WorldClocks", join(z, ','));
                });
            }
            y += 54;
        }
    }

    bool m_adding = false;
    double m_scroll = 0;
};

void paintWorldClockCard(ui::Painter &p, const RectF &r, Island &)
{
    const auto zones = worldZones();
    const time_t now = time(nullptr);
    const size_t n = std::min<size_t>(r.width > 220 ? 4 : 2, zones.size());
    if (n == 0) {
        icon(p, "global-linear", {r.x + r.width / 2 - 14, r.y + 34, 28, 28}, tok::teal);
        text(p, "Add a city", {r.x, r.y + 70, r.width, 16}, 12.5, 700, tok::text, Align::Center);
        return;
    }
    const double cw = r.width / n;
    for (size_t i = 0; i < n; ++i) {
        const ZoneTime zt = zoneTime(zones[i], now);
        const PointF c {r.x + cw * (i + 0.5), r.y + 46};
        analogClock(p, c, std::min(30.0, cw / 2 - 8), zt.hour, zt.minute, zt.hour >= 6 && zt.hour < 18);
        text(p, zoneCity(zones[i]), {c.x - cw / 2, r.y + 84, cw, 16}, 11.5, 700, tok::text, Align::Center);
        text(p, two(zt.hour) + ":" + two(zt.minute), {c.x - cw / 2, r.y + 101, cw, 14}, 10.5, 600, sec(0.6),
             Align::Center, true);
    }
}

// ---- Reminders -----------------------------------------------------------------------------

std::string remindersFile()
{
    return dataDir() + "/reminders.tsv";
}

std::vector<Reminder> &reminders()
{
    auto &w = ws();
    if (!w.remindersLoaded) {
        w.remindersLoaded = true;
        w.reminders = parseReminders(readFile(remindersFile(), 1 << 20));
    }
    return w.reminders;
}

void saveReminders()
{
    std::error_code ec;
    fs::create_directories(dataDir(), ec);
    writeFileAtomic(remindersFile(), serializeReminders(reminders()));
}

std::string dueText(time_t due, time_t now)
{
    if (!due)
        return "";
    std::tm a {}, b {};
    localtime_r(&due, &a);
    localtime_r(&now, &b);
    const std::string t = two(a.tm_hour) + ":" + two(a.tm_min);
    const int days = (a.tm_year - b.tm_year) * 366 + (a.tm_yday - b.tm_yday);
    if (due < now)
        return days == 0 ? "Overdue · " + t : "Overdue";
    if (days == 0)
        return "Today " + t;
    if (days == 1)
        return "Tomorrow " + t;
    char buf[32];
    strftime(buf, sizeof buf, "%a %e %b ", &a);
    return buf + t;
}

class RemindersPage : public Base
{
public:
    SizeF size(Island &) override
    {
        const auto &list = reminders();
        const size_t open = std::count_if(list.begin(), list.end(), [](const Reminder &r) { return !r.done; });
        const size_t done = list.size() - open;
        return {480, 110 + 40.0 * std::min<size_t>(6, std::max<size_t>(1, open)) + (done ? 30 : 0)};
    }
    std::string widgetIcon() const override { return "checklist-minimalistic-linear"; }
    bool wantsKeyboard(Island &) override { return true; }
    bool key(uint32_t key, const std::string &t, Island &island) override
    {
        if (key == kBackSpace)
            popUtf8(m_input);
        else if (key == kReturn || key == kKpEnter)
            add(island);
        else if (key == kEscape)
            return false;
        else if (!t.empty() && static_cast<unsigned char>(t[0]) >= 0x20)
            m_input += t;
        else
            return false;
        return true;
    }

protected:
    void add(Island &island)
    {
        std::string title;
        time_t due = 0;
        parseReminderText(m_input, time(nullptr), title, due);
        if (title.empty())
            return;
        Reminder r;
        r.id = nextId();
        r.text = title;
        r.due = due;
        reminders().push_back(r);
        saveReminders();
        m_input.clear();
        if (due)
            island.toast("Reminder set", dueText(due, time(nullptr)), "checklist-minimalistic-linear");
    }

    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        auto &list = reminders();
        const time_t now = time(nullptr);
        const size_t doneCount = std::count_if(list.begin(), list.end(), [](const Reminder &r) { return r.done; });
        header(p, s, "checklist-minimalistic-linear", "Reminders", tok::orange,
               std::to_string(list.size() - doneCount) + " open");
        std::string title;
        time_t due = 0;
        parseReminderText(m_input, now, title, due);
        const RectF f {12, 48, s.width - 96, 34};
        field(p, f, m_input, "Remind me to… (call Sam at 5pm, stretch in 20 min)", true);
        const RectF go {f.right() + 8, 48, s.width - f.right() - 20, 34};
        button(p, go, "Add", tok::orange, tok::black);
        hit(go, [this, &island] { add(island); });
        if (due)
            text(p, "⏰ " + dueText(due, now), {16, 86, s.width - 32, 14}, 11, 600, tok::orange);
        // Open first by due time (no time last), then the done ones folded into a line.
        std::vector<Reminder *> open;
        for (auto &r : list)
            if (!r.done)
                open.push_back(&r);
        std::stable_sort(open.begin(), open.end(), [](auto *a, auto *b) {
            return (a->due ? a->due : LLONG_MAX) < (b->due ? b->due : LLONG_MAX);
        });
        double y = 104;
        if (open.empty())
            text(p, "All done", {12, y + 10, s.width - 24, 18}, 13, 600, sec(0.5), Align::Center);
        for (size_t i = 0; i < open.size() && i < 6; ++i) {
            Reminder &r = *open[i];
            const RectF check {20, y + 9, 20, 20};
            p.strokeRoundedRect(check, 10, tok::orange, 2);
            hit(check.adjusted(-6, -6, 6, 6), [id = r.id] {
                for (auto &x : reminders())
                    if (x.id == id)
                        x.done = true;
                saveReminders();
            });
            const bool overdue = r.due && r.due < now;
            text(p, r.text, {50, y + (r.due ? 3 : 10), s.width - 110, 18}, 13.5, 600, tok::text);
            if (r.due)
                text(p, dueText(r.due, now), {50, y + 21, s.width - 110, 14}, 11, 600, overdue ? tok::red : sec(0.55));
            const RectF del {s.width - 44, y + 8, 22, 22};
            icon(p, "close-circle-linear", del.adjusted(2, 2, -2, -2), sec(0.35));
            hit(del, [id = r.id] {
                auto &l = reminders();
                l.erase(std::remove_if(l.begin(), l.end(), [id](const Reminder &x) { return x.id == id; }), l.end());
                saveReminders();
            });
            y += 40;
        }
        if (doneCount) {
            const RectF clear {12, y + 4, s.width - 24, 22};
            text(p, std::to_string(doneCount) + " done · Clear", clear, 11.5, 600, sec(0.5), Align::Center);
            hit(clear, [] {
                auto &l = reminders();
                l.erase(std::remove_if(l.begin(), l.end(), [](const Reminder &x) { return x.done; }), l.end());
                saveReminders();
            });
        }
    }

    std::string m_input;
};

void paintRemindersCard(ui::Painter &p, const RectF &r, Island &)
{
    auto &list = reminders();
    const time_t now = time(nullptr);
    icon(p, "checklist-minimalistic-linear", {r.x + 8, r.y + 8, 18, 18}, tok::orange);
    text(p, "Reminders", {r.x + 32, r.y + 9, r.width - 40, 16}, 12.5, 700, tok::text);
    std::vector<const Reminder *> open;
    for (const auto &x : list)
        if (!x.done)
            open.push_back(&x);
    std::stable_sort(open.begin(), open.end(),
                     [](auto *a, auto *b) { return (a->due ? a->due : LLONG_MAX) < (b->due ? b->due : LLONG_MAX); });
    double y = r.y + 34;
    if (open.empty())
        text(p, "Nothing to do", {r.x + 8, y, r.width - 16, 16}, 12, 500, sec(0.55));
    for (const auto *x : open) {
        p.strokeRoundedRect({r.x + 8, y + 2, 12, 12}, 6, tok::orange, 1);
        text(p, x->text, {r.x + 26, y, r.width - 34, 16}, 12, 600, tok::text);
        if (x->due) {
            text(p, dueText(x->due, now), {r.x + 26, y + 15, r.width - 34, 13}, 10, 600,
                 x->due < now ? tok::red : sec(0.5));
            y += 14;
        }
        y += 22;
        if (y > r.bottom() - 18)
            break;
    }
}

// ---- Calculator and units ------------------------------------------------------------------

class CalcPage : public Base
{
public:
    SizeF size(Island &) override { return {460, m_units ? 300.0 : 330.0}; }
    std::string widgetIcon() const override { return "calculator-minimalistic-linear"; }
    void open(const std::string &arg) override
    {
        if (arg == "units")
            m_units = true;
        else if (arg == "calc")
            m_units = false;
    }
    bool wantsKeyboard(Island &) override { return true; }
    bool key(uint32_t key, const std::string &t, Island &) override
    {
        std::string &f = m_units ? m_amount : ws().calc;
        if (key == kBackSpace) {
            popUtf8(f);
        } else if (key == kReturn || key == kKpEnter) {
            if (!m_units)
                equals();
        } else if (key == kEscape) {
            if (f.empty())
                return false;
            f.clear();
        } else if (!t.empty() && static_cast<unsigned char>(t[0]) >= 0x20) {
            if (!m_units && t == "=")
                equals();
            else
                f += t;
        } else {
            return false;
        }
        return true;
    }

protected:
    static void equals()
    {
        auto &w = ws();
        if (w.calc.empty())
            return;
        // "12 km to mi" works here too.
        if (auto conv = convertQuery(w.calc)) {
            w.calcHistory.emplace_back(w.calc, *conv);
            w.calc = conv->substr(0, conv->find(' '));
        } else if (auto v = evaluate(w.calc)) {
            w.calcHistory.emplace_back(w.calc, formatNumber(*v));
            w.calc = formatNumber(*v);
            // formatNumber's minus is U+2212; keep the expression ASCII so it re-evaluates.
            const std::string minus = "\xe2\x88\x92";
            for (size_t pos; (pos = w.calc.find(minus)) != std::string::npos;)
                w.calc.replace(pos, minus.size(), "-");
        }
        if (w.calcHistory.size() > 20)
            w.calcHistory.erase(w.calcHistory.begin());
    }

    static void copy(const std::string &value, Island &island)
    {
        runAsync({"wl-copy", "--", value});
        island.toast("Copied", value, "copy-linear");
    }

    void drawCalc(ui::Painter &p, SizeF s, Island &island);
    void drawUnits(ui::Painter &p, SizeF s, Island &island);

    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        header(p, s, "calculator-minimalistic-linear", m_units ? "Units" : "Calculator", tok::orange);
        segmented(p, {s.width - 176, 12, 160, 28}, {"Calculator", "Units"}, m_units ? 1 : 0,
                  [this](const RectF &r, std::function<void()> fn) { hit(r, std::move(fn)); },
                  [this](int i) { m_units = i == 1; });
        if (m_units)
            drawUnits(p, s, island);
        else
            drawCalc(p, s, island);
    }

    bool m_units = false;
    std::string m_amount = "1";
    std::string m_category = "Length";
    std::string m_from = "km";
};

void CalcPage::drawCalc(ui::Painter &p, SizeF s, Island &island)
{
    auto &w = ws();
    // Display: the expression, and its value as you type.
    const RectF disp {12, 48, s.width - 24, 64};
    p.fillRoundedRect(disp, 14, tok::ink.withAlpha(0.06));
    text(p, w.calc.empty() ? "0" : w.calc, {disp.x + 12, disp.y + 6, disp.width - 24, 28}, 22, 500,
         w.calc.empty() ? sec(0.4) : tok::text, Align::Right, true);
    std::string err, preview;
    if (!w.calc.empty()) {
        if (auto conv = convertQuery(w.calc))
            preview = "= " + *conv;
        else if (auto v = evaluate(w.calc, &err))
            preview = "= " + formatNumber(*v);
    }
    text(p, preview, {disp.x + 12, disp.y + 38, disp.width - 24, 18}, 14, 600, tok::orange, Align::Right, true);
    if (!preview.empty()) {
        const RectF cp {disp.x + 8, disp.y + 36, 22, 22};
        icon(p, "copy-linear", cp.adjusted(3, 3, -3, -3), sec(0.6));
        hit(cp, [value = preview.substr(2), &island] { copy(value, island); });
    }
    // Keypad (left) and history (right).
    static const char *keys[5][4] = {{"C", "(", ")", "÷"}, {"7", "8", "9", "×"}, {"4", "5", "6", "−"},
                                     {"1", "2", "3", "+"}, {"0", ".", "⌫", "="}};
    const double kw = 58, kh = 34, gap = 6, top = 122;
    for (int r = 0; r < 5; ++r)
        for (int c = 0; c < 4; ++c) {
            const std::string k = keys[r][c];
            const RectF cell {12 + c * (kw + gap), top + r * (kh + gap), kw, kh};
            const bool op = c == 3;
            const bool eq = k == "=";
            button(p, cell, k, eq ? tok::orange : op ? tok::orange.withAlpha(0.3) : tok::control,
                   eq ? tok::black : tok::text, 15);
            hit(cell, [k] {
                auto &w = ws();
                if (k == "C")
                    w.calc.clear();
                else if (k == "⌫")
                    popUtf8(w.calc);
                else if (k == "=")
                    equals();
                else
                    w.calc += k;
            });
        }
    const double hx = 12 + 4 * (kw + gap) + 8;
    const RectF hist {hx, top, s.width - hx - 12, 5 * (kh + gap) - gap};
    p.fillRoundedRect(hist, 12, tok::ink.withAlpha(0.04));
    if (w.calcHistory.empty()) {
        text(p, "Type or tap. Try 12 km to mi", hist.adjusted(10, 0, -10, 0), 11.5, 500, sec(0.45), Align::Center);
        return;
    }
    double y = hist.bottom() - 40;
    for (auto it = w.calcHistory.rbegin(); it != w.calcHistory.rend() && y >= hist.y; ++it) {
        text(p, it->first, {hist.x + 10, y + 2, hist.width - 20, 14}, 10.5, 500, sec(0.5), Align::Right, true);
        text(p, it->second, {hist.x + 10, y + 16, hist.width - 20, 18}, 13.5, 700, tok::text, Align::Right, true);
        hit({hist.x, y, hist.width, 36}, [expr = it->first] { ws().calc = expr; });
        y -= 40;
    }
}

void CalcPage::drawUnits(ui::Painter &p, SizeF s, Island &island)
{
    const auto &cats = unitCategories();
    // Categories as chips.
    double x = 12;
    for (const auto &c : cats) {
        const double w = textWidth(c, 11.5, 600) + 18;
        const RectF chip {x, 48, w, 24};
        const bool on = c == m_category;
        p.fillRoundedRect(chip, 12, on ? tok::orange : tok::control);
        text(p, c, chip, 11.5, 600, on ? tok::black : tok::text, Align::Center);
        hit(chip, [this, c] {
            m_category = c;
            for (const auto &u : units())
                if (u.category == c) {
                    m_from = u.id;
                    break;
                }
        });
        x += w + 6;
    }
    const Unit *from = findUnit(m_from);
    if (!from || from->category != m_category) {
        for (const auto &u : units())
            if (u.category == m_category) {
                m_from = u.id;
                from = &u;
                break;
            }
    }
    // The amount and the unit it is in (click cycles through the category).
    const RectF f {12, 82, 180, 34};
    field(p, f, m_amount, "Amount", true);
    const RectF unitBtn {200, 82, s.width - 212, 34};
    button(p, unitBtn, from ? from->name + "  ⌄" : "", tok::control, tok::text, 13);
    hit(unitBtn, [this] {
        std::vector<const Unit *> list;
        for (const auto &u : units())
            if (u.category == m_category)
                list.push_back(&u);
        for (size_t i = 0; i < list.size(); ++i)
            if (list[i]->id == m_from) {
                m_from = list[(i + 1) % list.size()]->id;
                return;
            }
    });
    const auto amount = evaluate(m_amount);
    if (!amount || !from) {
        text(p, "Type a number (sums work too)", {12, 130, s.width - 24, 18}, 12.5, 600, sec(0.5), Align::Center);
        return;
    }
    // Every other unit of the category, two columns; click copies.
    std::vector<const Unit *> others;
    for (const auto &u : units())
        if (u.category == m_category && u.id != from->id)
            others.push_back(&u);
    const double cw = (s.width - 30) / 2;
    for (size_t i = 0; i < others.size() && i < 12; ++i) {
        const RectF r {12 + (cw + 6) * (i % 2), 126 + 28 * double(i / 2), cw, 24};
        const auto v = convertValue(*amount, *from, *others[i]);
        const std::string value = v ? formatNumber(*v) : "—";
        p.fillRoundedRect(r, 8, tok::ink.withAlpha(0.05));
        text(p, others[i]->name, r.adjusted(10, 0, -cw / 2, 0), 11.5, 500, sec(0.65));
        text(p, value + " " + others[i]->id, r.adjusted(cw / 2 - 20, 0, -10, 0), 12, 700, tok::text, Align::Right, true);
        hit(r, [value, &island] { copy(value, island); });
    }
}

void paintCalcCard(ui::Painter &p, const RectF &r, Island &)
{
    auto &w = ws();
    icon(p, "calculator-minimalistic-linear", {r.x + 8, r.y + 8, 18, 18}, tok::orange);
    text(p, "Calculator", {r.x + 32, r.y + 9, r.width - 40, 16}, 12.5, 700, tok::text);
    if (w.calcHistory.empty()) {
        text(p, "0", {r.x + 8, r.y + 40, r.width - 16, 34}, 28, 400, sec(0.5), Align::Right, true);
        text(p, "Click to calculate or convert", {r.x + 8, r.y + 84, r.width - 16, 16}, 11.5, 500, sec(0.55));
        return;
    }
    const auto &last = w.calcHistory.back();
    text(p, last.first, {r.x + 8, r.y + 40, r.width - 16, 16}, 11.5, 500, sec(0.6), Align::Right, true);
    text(p, last.second, {r.x + 8, r.y + 58, r.width - 16, 32}, 24, 600, tok::text, Align::Right, true);
}

// ---- Mirror (the camera) -------------------------------------------------------------------

// A camera read on its own thread (V4L2, YUYV at 640x480 halved, or MJPEG decoded), kept only
// while the page draws: a second and a half without a paint closes the device.
class CameraFeed
{
public:
    static CameraFeed &instance()
    {
        static CameraFeed feed;
        return feed;
    }
    ~CameraFeed() { stop(); }

    void want()
    {
        m_wantedAt = Clock::now();
        if (!m_thread.joinable()) {
            m_stop = false;
            {
                std::lock_guard lock(m_mutex);
                m_error.clear();
                m_frames = 0;
            }
            m_thread = std::thread([this] { run(); });
        }
    }
    void stop()
    {
        m_stop = true;
        if (m_thread.joinable())
            m_thread.join();
        std::lock_guard lock(m_mutex);
        m_frame = ui::Image();
    }
    // Stops the camera once nobody has looked for a while.
    void idleCheck()
    {
        if (m_thread.joinable() && ago(m_wantedAt) > 1.5)
            stop();
    }
    bool open() const { return m_thread.joinable(); }
    ui::Image frame(uint64_t *count = nullptr)
    {
        std::lock_guard lock(m_mutex);
        if (count)
            *count = m_frames;
        return m_frame;
    }
    std::string error()
    {
        std::lock_guard lock(m_mutex);
        return m_error;
    }
    std::string device()
    {
        std::lock_guard lock(m_mutex);
        return m_device;
    }

private:
    void fail(const std::string &why)
    {
        std::lock_guard lock(m_mutex);
        m_error = why;
    }

    static int xioctl(int fd, unsigned long req, void *arg)
    {
        int r;
        do
            r = ioctl(fd, req, arg);
        while (r == -1 && errno == EINTR);
        return r;
    }

    void run()
    {
        int fd = -1;
        std::string name;
        for (int i = 0; i < 8 && fd < 0; ++i) {
            const std::string path = "/dev/video" + std::to_string(i);
            const int f = ::open(path.c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
            if (f < 0)
                continue;
            v4l2_capability cap {};
            const uint32_t caps = xioctl(f, VIDIOC_QUERYCAP, &cap) == 0
                                          ? (cap.capabilities & V4L2_CAP_DEVICE_CAPS ? cap.device_caps : cap.capabilities)
                                          : 0;
            if ((caps & V4L2_CAP_VIDEO_CAPTURE) && (caps & V4L2_CAP_STREAMING)) {
                fd = f;
                name = reinterpret_cast<const char *>(cap.card);
            } else {
                ::close(f);
            }
        }
        if (fd < 0) {
            fail("No camera found");
            return;
        }
        {
            std::lock_guard lock(m_mutex);
            m_device = name;
        }
        v4l2_format fmt {};
        fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        fmt.fmt.pix.width = 640;
        fmt.fmt.pix.height = 480;
        fmt.fmt.pix.pixelformat = V4L2_PIX_FMT_YUYV;
        fmt.fmt.pix.field = V4L2_FIELD_ANY;
        if (xioctl(fd, VIDIOC_S_FMT, &fmt) < 0 || (fmt.fmt.pix.pixelformat != V4L2_PIX_FMT_YUYV &&
                                                   fmt.fmt.pix.pixelformat != V4L2_PIX_FMT_MJPEG)) {
            fmt.fmt.pix.pixelformat = V4L2_PIX_FMT_MJPEG;
            if (xioctl(fd, VIDIOC_S_FMT, &fmt) < 0 || fmt.fmt.pix.pixelformat != V4L2_PIX_FMT_MJPEG) {
                ::close(fd);
                fail("The camera offers no format the notch reads");
                return;
            }
        }
        const bool mjpeg = fmt.fmt.pix.pixelformat == V4L2_PIX_FMT_MJPEG;
        const int width = int(fmt.fmt.pix.width), height = int(fmt.fmt.pix.height);
        const int stride = fmt.fmt.pix.bytesperline ? int(fmt.fmt.pix.bytesperline) : width * 2;
        v4l2_requestbuffers req {};
        req.count = 4;
        req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        req.memory = V4L2_MEMORY_MMAP;
        if (xioctl(fd, VIDIOC_REQBUFS, &req) < 0 || req.count < 2) {
            ::close(fd);
            fail("The camera is busy in another app");
            return;
        }
        struct Buffer {
            void *start = MAP_FAILED;
            size_t length = 0;
        };
        std::vector<Buffer> buffers(req.count);
        bool ok = true;
        for (uint32_t i = 0; i < req.count && ok; ++i) {
            v4l2_buffer b {};
            b.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
            b.memory = V4L2_MEMORY_MMAP;
            b.index = i;
            ok = xioctl(fd, VIDIOC_QUERYBUF, &b) == 0;
            if (ok) {
                buffers[i].length = b.length;
                buffers[i].start = mmap(nullptr, b.length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, b.m.offset);
                ok = buffers[i].start != MAP_FAILED && xioctl(fd, VIDIOC_QBUF, &b) == 0;
            }
        }
        v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        ok = ok && xioctl(fd, VIDIOC_STREAMON, &type) == 0;
        if (!ok)
            fail("The camera did not start");
        const std::string jpegPath = runtimeDir() + "/nexiloop-mirror-" + std::to_string(getpid()) + ".jpg";
        while (ok && !m_stop) {
            pollfd pfd {fd, POLLIN, 0};
            const int r = poll(&pfd, 1, 200);
            if (r <= 0)
                continue;
            v4l2_buffer b {};
            b.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
            b.memory = V4L2_MEMORY_MMAP;
            if (xioctl(fd, VIDIOC_DQBUF, &b) < 0) {
                if (errno == EAGAIN)
                    continue;
                fail("The camera stopped");
                break;
            }
            const auto *src = static_cast<const uint8_t *>(buffers[b.index].start);
            ui::Image img;
            if (mjpeg) {
                if (FILE *f = fopen(jpegPath.c_str(), "wb")) {
                    fwrite(src, 1, b.bytesused, f);
                    fclose(f);
                    img = ui::Image::fromFile(jpegPath);
                }
            } else {
                img = yuyvHalf(src, width, height, stride);
            }
            xioctl(fd, VIDIOC_QBUF, &b);
            if (!img.isNull()) {
                std::lock_guard lock(m_mutex);
                m_frame = std::move(img);
                ++m_frames;
            }
        }
        xioctl(fd, VIDIOC_STREAMOFF, &type);
        for (auto &b : buffers)
            if (b.start != MAP_FAILED)
                munmap(b.start, b.length);
        ::close(fd);
        ::unlink(jpegPath.c_str());
    }

    // YUYV to ARGB at half size: one pixel of each 2x2 (BT.601, studio range).
    static ui::Image yuyvHalf(const uint8_t *src, int width, int height, int stride)
    {
        const int w = width / 2, h = height / 2;
        ui::Image out(w, h);
        uint32_t *dst = out.bits();
        auto clamp8 = [](int v) { return uint32_t(std::clamp(v, 0, 255)); };
        for (int y = 0; y < h; ++y) {
            const uint8_t *row = src + size_t(y * 2) * stride;
            for (int x = 0; x < w; ++x) {
                const uint8_t *m = row + x * 4;
                const int c = (m[0] - 16) * 298, d = m[1] - 128, e = m[3] - 128;
                const uint32_t r = clamp8((c + 409 * e + 128) >> 8);
                const uint32_t g = clamp8((c - 100 * d - 208 * e + 128) >> 8);
                const uint32_t bl = clamp8((c + 516 * d + 128) >> 8);
                dst[size_t(y) * w + x] = 0xFF000000u | r << 16 | g << 8 | bl;
            }
        }
        return out;
    }

    std::thread m_thread;
    std::atomic<bool> m_stop {false};
    std::mutex m_mutex;
    ui::Image m_frame;
    uint64_t m_frames = 0;
    std::string m_error, m_device;
    Clock::time_point m_wantedAt;
};

ui::Image mirrored(const ui::Image &in)
{
    ui::Image out(in.width(), in.height());
    const uint32_t *s = in.bits();
    uint32_t *d = out.bits();
    for (int y = 0; y < in.height(); ++y)
        for (int x = 0; x < in.width(); ++x)
            d[size_t(y) * in.width() + x] = s[size_t(y) * in.width() + (in.width() - 1 - x)];
    return out;
}

void paintCamera(ui::Painter &p, const RectF &r, double radius, bool flip)
{
    auto &cam = CameraFeed::instance();
    cam.want();
    ui::Image f = cam.frame();
    p.save();
    p.clipRoundedRect(r, radius);
    if (f.isNull()) {
        p.fillRect(r, tok::black);
        const std::string err = cam.error();
        icon(p, "videocamera-linear", {r.x + r.width / 2 - 14, r.y + r.height / 2 - 24, 28, 28}, sec(0.5));
        text(p, err.empty() ? "Starting camera…" : err, {r.x, r.y + r.height / 2 + 10, r.width, 18}, 12.5, 600, sec(0.7),
             Align::Center);
    } else {
        if (flip)
            f = mirrored(f);
        // Cover the rect, centred.
        const double sx = r.width / f.width(), sy = r.height / f.height(), k = std::max(sx, sy);
        const double w = f.width() * k, h = f.height() * k;
        p.drawImage(f, {r.x + (r.width - w) / 2, r.y + (r.height - h) / 2, w, h});
    }
    p.restore();
}

class CameraPage : public Base
{
public:
    SizeF size(Island &) override { return {460, 340}; }
    std::string widgetIcon() const override { return "videocamera-linear"; }
    bool animating(Island &) override { return true; }

protected:
    void draw(ui::Painter &p, SizeF s, Island &) override
    {
        auto &cfg = nexiloop::Config::instance();
        const bool flip = cfg.flag("Island/MirrorFlip", true);
        const RectF view {12, 12, s.width - 24, s.height - 62};
        paintCamera(p, view, 18 * theme().roundness, flip);
        const std::string dev = CameraFeed::instance().device();
        text(p, dev.empty() ? "Mirror" : dev, {16, s.height - 40, s.width - 160, 18}, 12.5, 600, sec(0.7));
        const RectF flipBtn {s.width - 132, s.height - 44, 116, 30};
        button(p, flipBtn, flip ? "Mirrored" : "As others see", tok::control, tok::text, 12);
        hit(flipBtn, [flip] { setConfig("Island/MirrorFlip", flip ? "false" : "true"); });
        icon(p, "flip-horizontal-linear", {flipBtn.x - 26, flipBtn.y + 6, 18, 18}, sec(0.6));
    }
};

void paintCameraCard(ui::Painter &p, const RectF &r, Island &)
{
    // The card shows a still: the camera only runs with the page open.
    icon(p, "videocamera-linear", {r.x + 8, r.y + 8, 18, 18}, tok::coral);
    text(p, "Mirror", {r.x + 32, r.y + 9, r.width - 40, 16}, 12.5, 700, tok::text);
    const RectF preview {r.x + 8, r.y + 34, r.width - 16, r.height - 44};
    p.fillRoundedRect(preview, 12, tok::ink.withAlpha(0.06));
    icon(p, "user-hand-up-linear", {preview.x + preview.width / 2 - 14, preview.y + preview.height / 2 - 20, 28, 28},
         sec(0.5));
    text(p, "Check how you look", {preview.x, preview.y + preview.height / 2 + 12, preview.width, 16}, 11.5, 600, sec(0.6),
         Align::Center);
}

// ---- Translate -----------------------------------------------------------------------------

const std::vector<std::pair<std::string, std::string>> &languages()
{
    static const std::vector<std::pair<std::string, std::string>> list = {
            {"en", "English"},  {"es", "Spanish"}, {"fr", "French"},  {"de", "German"},   {"it", "Italian"},
            {"pt", "Portuguese"}, {"nl", "Dutch"},  {"ja", "Japanese"}, {"zh", "Chinese"}, {"ko", "Korean"},
            {"hi", "Hindi"},    {"ar", "Arabic"},  {"ru", "Russian"}, {"tr", "Turkish"},  {"pl", "Polish"},
    };
    return list;
}

std::string languageName(const std::string &code)
{
    for (const auto &[c, n] : languages())
        if (c == code)
            return n;
    return code;
}

void translateNow(Island &island)
{
    auto &w = ws();
    if (w.trBusy || w.trSource.empty())
        return;
    if (!haveCommand("nl-intelligenced")) {
        w.trError = "nL Intelligence is not installed";
        return;
    }
    w.trBusy = true;
    w.trError.clear();
    const std::string asked = w.trSource, target = w.trTarget;
    runAsync({"nl-intelligenced", "translate", "--to", target, "--json", "--", asked},
             [&island, asked, target](int code, std::string out) {
                 auto &w = ws();
                 w.trBusy = false;
                 if (w.trSource != asked || w.trTarget != target) {
                     translateNow(island); // the text changed meanwhile
                     return;
                 }
                 const auto v = json::Value::parse(out);
                 if (code == 0 && v && v->isObject() && (*v)["text"].isString()) {
                     w.trResult = (*v)["text"].toString();
                     w.trDetected = (*v)["source"].toString();
                     w.trError.clear();
                 } else {
                     w.trResult.clear();
                     w.trError = v && v->isObject() ? (*v)["error"].toString("Translation failed")
                                                    : (out.empty() ? "Translation failed" : out.substr(0, 120));
                 }
                 island.refresh();
             });
}

class TranslatePage : public Base
{
public:
    SizeF size(Island &) override { return {500, 300}; }
    std::string widgetIcon() const override { return "translation-linear"; }
    void open(const std::string &arg) override
    {
        // "translate:clipboard" (the menu's Translate Selection) starts from the copied text.
        if (arg == "clipboard")
            m_fromClipboard = true;
    }
    bool animating(Island &) override { return ws().trBusy; }
    bool wantsKeyboard(Island &) override { return true; }
    bool key(uint32_t key, const std::string &t, Island &island) override
    {
        auto &w = ws();
        if (key == kBackSpace)
            popUtf8(w.trSource);
        else if (key == kReturn || key == kKpEnter)
            translateNow(island);
        else if (key == kEscape)
            return false;
        else if (!t.empty() && static_cast<unsigned char>(t[0]) >= 0x20)
            w.trSource += t;
        else
            return false;
        return true;
    }

protected:
    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        auto &w = ws();
        if (m_fromClipboard) {
            m_fromClipboard = false;
            const auto hist = island.sources().clipboard ? island.sources().clipboard() : std::vector<std::string> {};
            if (!hist.empty()) {
                w.trSource = hist.front();
                translateNow(island);
            }
        }
        header(p, s, "translation-linear", "Translate", tok::indigo, "On this device");
        if (!intelligenceEnabled()) {
            text(p, "Translate runs on nL Intelligence, which is off.", {16, 70, s.width - 32, 18}, 13, 600, tok::text,
                 Align::Center);
            const RectF on {s.width / 2 - 90, 100, 180, 32};
            button(p, on, "Open nL Intelligence settings", tok::indigo, tok::white, 12);
            hit(on, [&island] {
                island.collapse();
                runAsync({"cupertino-settings", "--pane", "intelligence"});
            });
            return;
        }
        // Target languages as chips (scrolling row).
        double x = 12;
        for (const auto &[code, name] : languages()) {
            const double cw = textWidth(name, 11.5, 600) + 18;
            if (x + cw > s.width - 12)
                break;
            const RectF chip {x, 46, cw, 24};
            const bool on = code == w.trTarget;
            p.fillRoundedRect(chip, 12, on ? tok::indigo : tok::control);
            text(p, name, chip, 11.5, 600, on ? tok::white : tok::text, Align::Center);
            hit(chip, [code = code, &island] {
                ws().trTarget = code;
                translateNow(island);
            });
            x += cw + 6;
        }
        // Source and result boxes.
        const RectF src {12, 80, s.width - 24, 88}, dst {12, 176, s.width - 24, 88};
        p.fillRoundedRect(src, 14, tok::control);
        p.strokeRoundedRect(src, 14, tok::indigo.withAlpha(0.6), 2);
        double y = src.y + 10;
        const auto lines = wrap(w.trSource.empty() ? "Type or paste text, then press Return" : w.trSource,
                                src.width - 24, 14, 500, 3);
        for (const auto &l : lines) {
            text(p, l, {src.x + 12, y, src.width - 24, 20}, 14, 500, w.trSource.empty() ? sec(0.4) : tok::text);
            y += 22;
        }
        if (!w.trSource.empty() && std::fmod(nowSeconds(), 1.0) < 0.6) {
            const double lw = textWidth(lines.empty() ? "" : lines.back(), 14, 500);
            p.fillRect({src.x + 13 + lw, y - 20, 1.5, 17}, tok::indigo);
        }
        if (!w.trDetected.empty())
            text(p, "From " + languageName(w.trDetected), {src.x + 12, src.bottom() - 20, 200, 14}, 10.5, 600, sec(0.5));
        const RectF clear {src.right() - 30, src.y + 8, 22, 22};
        if (!w.trSource.empty()) {
            icon(p, "close-circle-linear", clear.adjusted(2, 2, -2, -2), sec(0.45));
            hit(clear, [] {
                auto &w = ws();
                w.trSource.clear();
                w.trResult.clear();
                w.trError.clear();
                w.trDetected.clear();
            });
        }
        p.fillRoundedRect(dst, 14, tok::indigo.withAlpha(0.14));
        if (w.trBusy) {
            spinner(p, {dst.x + dst.width / 2, dst.y + dst.height / 2}, 9, std::fmod(nowSeconds(), 1.0), tok::indigo);
        } else if (!w.trError.empty()) {
            text(p, w.trError, dst.adjusted(12, 0, -12, 0), 12.5, 600, tok::red, Align::Center);
        } else {
            double ry = dst.y + 10;
            for (const auto &l : wrap(w.trResult, dst.width - 60, 15, 600, 3)) {
                text(p, l, {dst.x + 12, ry, dst.width - 60, 20}, 15, 600, tok::text);
                ry += 22;
            }
        }
        if (!w.trResult.empty() && !w.trBusy) {
            const RectF cp {dst.right() - 34, dst.y + 8, 26, 26}, sw {dst.right() - 34, dst.y + 40, 26, 26};
            circle(p, cp, "copy-linear", tok::control, tok::text, 14);
            circle(p, sw, "transfer-vertical-linear", tok::control, tok::text, 14);
            hit(cp, [&island] {
                runAsync({"wl-copy", "--", ws().trResult});
                island.toast("Copied", ws().trResult, "copy-linear");
            });
            hit(sw, [&island] {
                // Swap: the result becomes the text, translated back into its language.
                auto &w = ws();
                const std::string back = w.trDetected.empty() ? "en" : w.trDetected;
                w.trSource = w.trResult;
                w.trDetected = w.trTarget;
                w.trTarget = back;
                w.trResult.clear();
                translateNow(island);
            });
        }
    }

    bool m_fromClipboard = false;
};

void paintTranslateCard(ui::Painter &p, const RectF &r, Island &)
{
    auto &w = ws();
    icon(p, "translation-linear", {r.x + 8, r.y + 8, 18, 18}, tok::indigo);
    text(p, "Translate", {r.x + 32, r.y + 9, r.width - 40, 16}, 12.5, 700, tok::text);
    if (w.trResult.empty()) {
        text(p, "To " + languageName(w.trTarget), {r.x + 8, r.y + 44, r.width - 16, 18}, 14, 700, tok::text);
        text(p, "Private: runs on this device", {r.x + 8, r.y + 68, r.width - 16, 16}, 11.5, 500, sec(0.6));
        return;
    }
    double y = r.y + 34;
    for (const auto &l : wrap(w.trSource, r.width - 16, 11.5, 500, 2)) {
        text(p, l, {r.x + 8, y, r.width - 16, 15}, 11.5, 500, sec(0.6));
        y += 15;
    }
    y += 4;
    for (const auto &l : wrap(w.trResult, r.width - 16, 13, 700, 3)) {
        text(p, l, {r.x + 8, y, r.width - 16, 17}, 13, 700, tok::text);
        y += 17;
    }
}

// ---- Up Next -------------------------------------------------------------------------------

class UpNextPage : public Base
{
public:
    SizeF size(Island &island) override
    {
        const size_t n = island.services().queue().rows.size();
        return {460, 64 + 48.0 * std::clamp<size_t>(n, 1, 6)};
    }
    std::string widgetIcon() const override { return "playlist-minimalistic-linear"; }
    bool animating(Island &island) override { return isPlaying(island); }
    bool scroll(double dy, Island &) override
    {
        m_scroll = std::max(0.0, m_scroll + dy);
        return true;
    }

protected:
    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        MprisPlayer *pl = playerOf(island);
        const QueueList list = island.services().queue();
        header(p, s, "playlist-minimalistic-linear", list.heading.empty() ? "Up Next" : list.heading, tok::coral,
               pl ? pl->identity() : "");
        if (!pl) {
            text(p, "Nothing playing", {12, 70, s.width - 24, 18}, 13, 600, sec(0.55), Align::Center);
            return;
        }
        if (list.rows.empty()) {
            text(p, "This player doesn't share its queue", {12, 70, s.width - 24, 18}, 13, 600, sec(0.55), Align::Center);
            return;
        }
        // Start at the current track.
        size_t current = 0;
        for (size_t i = 0; i < list.rows.size(); ++i)
            if (list.rows[i].current)
                current = i;
        const double top = 48, rowH = 48;
        const double maxScroll = std::max(0.0, (list.rows.size() - current) * rowH - (s.height - top - 8));
        m_scroll = std::min(m_scroll, maxScroll);
        p.save();
        p.clip({0, top, s.width, s.height - top});
        double y = top - m_scroll;
        for (size_t i = current; i < list.rows.size(); ++i) {
            const auto &row = list.rows[i];
            const RectF rr {10, y, s.width - 20, rowH - 6};
            if (rr.bottom() >= top && rr.y <= s.height) {
                if (row.current)
                    p.fillRoundedRect(rr, 12, tok::ink.withAlpha(0.08));
                const RectF art {rr.x + 6, rr.y + 5, 32, 32};
                if (const ui::RasterImage *img = row.art.empty() ? nullptr : picture(row.art, 96)) {
                    p.save();
                    p.clipRoundedRect(art, 7);
                    drawCover(p, *img, art);
                    p.restore();
                } else {
                    p.fillRoundedRect(art, 7, tok::control);
                    icon(p, "music-note-2-linear", art.adjusted(8, 8, -8, -8), sec(0.6));
                }
                text(p, row.title, {art.right() + 10, rr.y + (row.artist.empty() ? 12 : 4), rr.width - 110, 18}, 13, 600,
                     tok::text);
                if (!row.artist.empty())
                    text(p, row.artist, {art.right() + 10, rr.y + 22, rr.width - 110, 16}, 11.5, 400, sec());
                if (row.current)
                    paintEqualiser(p, {rr.right() - 30, rr.y + 15, 18, 11}, isPlaying(island), tok::coral);
                else if (pl->hasTrackList())
                    hit(rr, [pl, id = row.id] { pl->goTo(id); });
                else
                    text(p, "#" + std::to_string(i - current), {rr.right() - 44, rr.y + 12, 34, 16}, 11, 600, sec(0.4),
                         Align::Right);
            }
            y += rowH;
        }
        p.restore();
    }

    double m_scroll = 0;
};

void paintUpNextCard(ui::Painter &p, const RectF &r, Island &island)
{
    icon(p, "playlist-minimalistic-linear", {r.x + 8, r.y + 8, 18, 18}, tok::coral);
    text(p, "Up Next", {r.x + 32, r.y + 9, r.width - 40, 16}, 12.5, 700, tok::text);
    if (!island.player()) {
        text(p, "Nothing playing", {r.x + 8, r.y + 50, r.width - 16, 16}, 12.5, 600, sec(0.55));
        return;
    }
    const QueueList list = island.services().queue();
    size_t current = 0;
    for (size_t i = 0; i < list.rows.size(); ++i)
        if (list.rows[i].current)
            current = i;
    double y = r.y + 34;
    size_t shown = 0;
    for (size_t i = current + 1; i < list.rows.size() && shown < 3; ++i, ++shown) {
        text(p, list.rows[i].title, {r.x + 8, y, r.width - 16, 16}, 12, 600, tok::text);
        text(p, list.rows[i].artist, {r.x + 8, y + 15, r.width - 16, 13}, 10.5, 500, sec(0.55));
        y += 30;
    }
    if (shown == 0)
        text(p, list.rows.empty() ? "No queue shared" : "Last in the queue", {r.x + 8, y + 10, r.width - 16, 16}, 12, 500,
             sec(0.55));
}

// ---- Agents (Hi-Fi's agent spaces) ---------------------------------------------------------

std::string agentsFile()
{
    return runtimeDir() + "/hi-fi/agents.json";
}

std::string hifiCommand()
{
    return haveCommand("hi-fi") ? "hi-fi" : "nexiloop-ask";
}

// Re-reads Hi-Fi's published list of agent spaces when it changes.
void refreshAgents()
{
    auto &w = ws();
    const long long m = mtimeOf(agentsFile());
    if (m == w.spacesStamp)
        return;
    w.spacesStamp = m;
    w.spaces.clear();
    if (m < 0)
        return;
    const auto v = json::Value::parse(readFile(agentsFile(), 1 << 20));
    if (!v || !v->isObject())
        return;
    for (const auto &s : (*v)["spaces"].toArray()) {
        if (!s.isObject())
            continue;
        WidgetState::Space sp;
        sp.id = s["id"].toString();
        sp.name = s["name"].toString("Agent");
        sp.owner = s["owner"].toString("agent");
        sp.state = s["state"].toString("idle");
        sp.task = s["task"].toString();
        sp.url = s["url"].toString();
        sp.title = s["title"].toString();
        sp.lastAction = s["lastAction"].toString();
        sp.step = int(s["step"].toInt());
        sp.steps = int(s["steps"].toInt());
        sp.needsYou = s["needsYou"].toBool();
        if (!sp.id.empty())
            w.spaces.push_back(std::move(sp));
    }
}

void agentCommand(Island &island, const std::string &verb, const std::string &id)
{
    runAsync({hifiCommand(), "agent", verb, id}, [&island, verb](int code, std::string out) {
        if (code != 0)
            island.toast("Hi-Fi did not answer", out.empty() ? verb : out.substr(0, 80), "danger-triangle-linear");
        ws().spacesStamp = -3; // read the list again
        refreshAgents();
        island.refresh();
    });
}

Color agentStateColor(const WidgetState::Space &s)
{
    if (s.needsYou)
        return tok::amber;
    if (s.state == "running")
        return tok::green;
    if (s.state == "paused" || s.state == "user")
        return tok::selectBlue;
    if (s.state == "failed")
        return tok::red;
    return sec(0.5);
}

std::string agentStateText(const WidgetState::Space &s)
{
    if (s.needsYou)
        return "Needs you";
    if (s.state == "running")
        return s.steps > 0 ? "Step " + std::to_string(s.step) + " of " + std::to_string(s.steps) : "Working";
    if (s.state == "user")
        return "You have control";
    if (s.state == "paused")
        return "Paused";
    if (s.state == "done")
        return "Done";
    if (s.state == "failed")
        return "Stopped with an error";
    return s.owner == "user" ? "Your space" : "Idle";
}

class AgentsPage : public Base
{
public:
    SizeF size(Island &) override
    {
        refreshAgents();
        return {520, 70 + 92.0 * std::clamp<size_t>(ws().spaces.size(), 1, 4)};
    }
    std::string widgetIcon() const override { return "cursor-square-linear"; }
    bool animating(Island &) override
    {
        const auto &sp = ws().spaces;
        return std::any_of(sp.begin(), sp.end(), [](const auto &s) { return s.state == "running"; });
    }

protected:
    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        refreshAgents();
        auto &w = ws();
        header(p, s, "cursor-square-linear", "Agent Spaces", tok::purple, "Hi-Fi");
        const RectF add {s.width - 124, 12, 108, 26};
        if (w.spaces.empty()) {
            text(p, "No agent spaces", {16, 60, s.width - 32, 20}, 14, 700, tok::text, Align::Center);
            text(p, "Give an agent its own space in Hi-Fi; it shows here while it works.", {16, 84, s.width - 32, 16}, 12,
                 500, sec(0.6), Align::Center);
            const RectF open {s.width / 2 - 70, 110, 140, 30};
            button(p, open, "Open Hi-Fi", tok::purple, tok::white);
            hit(open, [&island] {
                island.collapse();
                runAsync({hifiCommand(), "hifi://agents"});
            });
            return;
        }
        button(p, add, "Open in Hi-Fi", tok::control, tok::text, 12);
        hit(add, [&island] {
            island.collapse();
            runAsync({hifiCommand(), "hifi://agents"});
        });
        double y = 50;
        for (size_t i = 0; i < w.spaces.size() && i < 4; ++i) {
            const auto &sp = w.spaces[i];
            const RectF card {12, y, s.width - 24, 84};
            p.fillRoundedRect(card, 16 * theme().roundness, sp.needsYou ? tok::amber.withAlpha(0.14) : tok::ink.withAlpha(0.06));
            const Color sc = agentStateColor(sp);
            const bool running = sp.state == "running";
            if (running && !reduceMotion()) {
                const double pulse = 0.5 + 0.5 * std::sin(nowSeconds() * 4);
                p.fillEllipse({card.x + 14 - 3 * pulse, card.y + 16 - 3 * pulse, 10 + 6 * pulse, 10 + 6 * pulse},
                              sc.withAlpha(0.25));
            }
            p.fillEllipse({card.x + 16, card.y + 18, 6, 6}, sc);
            text(p, sp.name, {card.x + 30, card.y + 10, card.width - 250, 18}, 14, 700, tok::text);
            text(p, agentStateText(sp) + (sp.owner == "user" ? " · your space" : ""),
                 {card.x + 30, card.y + 29, card.width - 250, 14}, 11, 600, sc);
            text(p, sp.task.empty() ? sp.title : sp.task, {card.x + 14, card.y + 46, card.width - 28, 16}, 12, 500,
                 sec(0.8));
            text(p, sp.lastAction.empty() ? sp.url : sp.lastAction, {card.x + 14, card.y + 63, card.width - 28, 14}, 11,
                 500, sec(0.5));
            if (sp.steps > 0)
                meter(p, {card.x + 14, card.bottom() - 4, card.width - 28, 2}, double(sp.step) / sp.steps, sc);
            // Actions: Take over / Hand back, Stop, Show.
            double bx = card.right() - 10;
            auto action = [&](const std::string &label, Color bg, Color fg, const std::string &verb) {
                const double bw = textWidth(label, 11.5, 700) + 20;
                bx -= bw;
                const RectF b {bx, card.y + 10, bw, 26};
                button(p, b, label, bg, fg, 11.5);
                hit(b, [&island, verb, id = sp.id] { agentCommand(island, verb, id); });
                bx -= 6;
            };
            action("Show", tok::control, tok::text, "show");
            if (sp.state != "done" && sp.state != "failed")
                action("Stop", tok::red.withAlpha(0.85), tok::white, "stop");
            if (sp.state == "user")
                action("Hand back", tok::purple, tok::white, "handback");
            else if (sp.owner == "agent" && (running || sp.needsYou || sp.state == "paused"))
                action("Take over", tok::purple, tok::white, "takeover");
            y += 92;
        }
    }
};

void paintAgentsCard(ui::Painter &p, const RectF &r, Island &)
{
    refreshAgents();
    auto &w = ws();
    icon(p, "cursor-square-linear", {r.x + 8, r.y + 8, 18, 18}, tok::purple);
    text(p, "Agent Spaces", {r.x + 32, r.y + 9, r.width - 40, 16}, 12.5, 700, tok::text);
    if (w.spaces.empty()) {
        text(p, "No agents working", {r.x + 8, r.y + 48, r.width - 16, 16}, 12.5, 600, sec(0.6));
        text(p, "Start one in Hi-Fi", {r.x + 8, r.y + 68, r.width - 16, 16}, 11.5, 500, sec(0.5));
        return;
    }
    double y = r.y + 34;
    for (const auto &sp : w.spaces) {
        const Color sc = agentStateColor(sp);
        p.fillEllipse({r.x + 9, y + 5, 6, 6}, sc);
        text(p, sp.name, {r.x + 22, y, r.width - 30, 16}, 12, 700, tok::text);
        text(p, agentStateText(sp), {r.x + 22, y + 15, r.width - 30, 13}, 10.5, 600, sc);
        y += 32;
        if (y > r.bottom() - 28)
            break;
    }
}

// ---- Widget gallery ------------------------------------------------------------------------

const CatalogEntry *catalogEntry(const std::string &id)
{
    for (const auto &c : catalog())
        if (c.id == id)
            return &c;
    return nullptr;
}

void saveDashboard(const std::vector<DashSlot> &slots)
{
    setConfig("Island/Dashboard", serializeDashboard(slots));
}

class GalleryPage : public Base
{
public:
    SizeF size(Island &) override
    {
        const size_t n = catalog().size();
        return {640, 196 + 84.0 * std::ceil(n / 7.0)};
    }
    std::string widgetIcon() const override { return "widget-4-linear"; }

protected:
    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        auto slots = dashboardSlots();
        header(p, s, "widget-4-linear", "Widgets", tok::selectBlue,
               std::to_string(dashUnits(slots)) + " of " + std::to_string(kDashUnits) + " spaces used");
        // The home row as it will look: each widget's share of four units.
        const RectF row {12, 44, s.width - 24, 108};
        dashedRoundedRect(p, row, 16, tok::ink.withAlpha(0.25));
        const double unit = (row.width - 8) / kDashUnits;
        double x = row.x + 4;
        for (size_t i = 0; i < slots.size(); ++i) {
            const CatalogEntry *c = catalogEntry(slots[i].id);
            const double w = unit * (slots[i].medium ? 2 : 1);
            const RectF cell {x + 3, row.y + 4, w - 6, row.height - 8};
            const Color tint = c ? rgbOf(c->tint) : tok::selectBlue;
            p.fillRoundedRect(cell, 12 * theme().roundness + 2, tint.withAlpha(0.18));
            icon(p, c ? c->icon : "widget-4-linear", {cell.x + 10, cell.y + 10, 20, 20}, tint);
            text(p, c ? c->name : slots[i].id, {cell.x + 36, cell.y + 11, cell.width - 44, 18}, 12.5, 700, tok::text);
            // Controls: size, move left and right, remove.
            const double cy = cell.bottom() - 32;
            const RectF sizeBtn {cell.x + 8, cy, 44, 24};
            button(p, sizeBtn, slots[i].medium ? "M" : "S", tok::control, tok::text, 12);
            hit(sizeBtn, [i, &island] {
                auto sl = dashboardSlots();
                if (!dashResize(sl, i, !sl[i].medium)) {
                    island.toast("No room to widen", "Remove or shrink another widget", "widget-4-linear");
                    return;
                }
                saveDashboard(sl);
            });
            const RectF left {cell.right() - 88, cy, 24, 24}, right {cell.right() - 60, cy, 24, 24},
                    remove {cell.right() - 32, cy, 24, 24};
            if (i > 0) {
                circle(p, left, "alt-arrow-left-linear", tok::control, tok::text, 13);
                hit(left, [i] {
                    auto sl = dashboardSlots();
                    if (dashMove(sl, i, -1))
                        saveDashboard(sl);
                });
            }
            if (i + 1 < slots.size()) {
                circle(p, right, "alt-arrow-right-linear", tok::control, tok::text, 13);
                hit(right, [i] {
                    auto sl = dashboardSlots();
                    if (dashMove(sl, i, 1))
                        saveDashboard(sl);
                });
            }
            if (slots.size() > 1) {
                circle(p, remove, "minus-circle-linear", tok::red.withAlpha(0.85), tok::white, 13);
                hit(remove, [i] {
                    auto sl = dashboardSlots();
                    if (dashRemove(sl, i))
                        saveDashboard(sl);
                });
            }
            x += w;
        }
        // Free units.
        for (int u = dashUnits(slots); u < kDashUnits; ++u) {
            const RectF cell {x + 3, row.y + 4, unit - 6, row.height - 8};
            text(p, "Empty", cell, 11.5, 600, sec(0.35), Align::Center);
            x += unit;
        }
        // Every widget: click opens it; the corner adds or removes it from the home row.
        text(p, "All widgets", {16, 162, 200, 16}, 11.5, 700, sec(0.55));
        const auto &cat = catalog();
        const int perRow = 7;
        const double cw = (s.width - 24) / perRow;
        for (size_t i = 0; i < cat.size(); ++i) {
            const auto &c = cat[i];
            const double tx = 12 + cw * (i % perRow), ty = 184 + 84 * double(i / perRow);
            const RectF tile {tx + cw / 2 - 24, ty, 48, 48};
            p.fillRoundedRect(tile, 14 * theme().roundness + 2, rgbOf(c.tint).withAlpha(0.2));
            icon(p, c.icon, tile.adjusted(13, 13, -13, -13), rgbOf(c.tint));
            text(p, c.name, {tx + 2, ty + 54, cw - 4, 16}, 11, 600, sec(0.8), Align::Center);
            hit({tx, ty, cw, 72}, [&island, page = c.page] { island.expand(page); });
            const bool placed = std::any_of(slots.begin(), slots.end(), [&](const DashSlot &d) { return d.id == c.id; });
            const RectF badge {tile.right() - 12, tile.y - 6, 20, 20};
            p.fillEllipse(badge, placed ? tok::selectBlue : tok::controlActive);
            icon(p, placed ? "check-circle-linear" : "add-circle-linear", badge.adjusted(2, 2, -2, -2), tok::white);
            hit(badge.adjusted(-4, -4, 4, 4), [&island, id = c.id, placed] {
                auto sl = dashboardSlots();
                if (placed) {
                    for (size_t k = 0; k < sl.size(); ++k)
                        if (sl[k].id == id) {
                            if (!dashRemove(sl, k))
                                island.toast("Keep one widget", "The home row needs at least one", "widget-4-linear");
                            break;
                        }
                } else if (!dashAdd(sl, id, false)) {
                    island.toast("The home row is full", "Remove or shrink a widget first", "widget-4-linear");
                    return;
                }
                saveDashboard(sl);
            });
        }
    }
};

// ---- The tick: alarms, timers, reminders, downloads and agents as live activities -----------

struct ActivityMemo {
    std::map<std::string, std::string> shown;
};

ActivityMemo &memo()
{
    static ActivityMemo m;
    return m;
}

void showActivity(Island &island, const Island::Activity &a)
{
    char prog[16];
    snprintf(prog, sizeof prog, "%.3f", a.progress);
    const std::string sig = a.label + "|" + a.detail + "|" + std::to_string(a.color) + "|" + prog;
    auto &shown = memo().shown;
    if (shown[a.id] == sig)
        return;
    shown[a.id] = sig;
    island.setActivity(a);
}

void hideActivity(Island &island, const std::string &id)
{
    auto &shown = memo().shown;
    if (shown.erase(id))
        island.clearActivity(id);
}

void ring(Island &island, const std::string &what, const std::string &detail)
{
    auto &w = ws();
    w.ringing = what;
    static_cast<void>(detail);
    playSound("alarm-clock-elapsed");
    notify("Clock", "alarm-symbolic", what, detail);
    showActivity(island, {"alarm", what, detail, 0xFF9F0A, -1});
}

} // namespace

std::vector<DashSlot> dashboardSlots()
{
    auto slots = parseDashboard(nexiloop::Config::instance().value("Island/Dashboard", "media:m,calendar,weather"));
    std::vector<DashSlot> valid;
    for (const auto &s : slots)
        if (catalogEntry(s.id) && std::none_of(valid.begin(), valid.end(), [&](const DashSlot &v) { return v.id == s.id; }))
            if (dashUnits(valid) + (s.medium ? 2 : 1) <= kDashUnits)
                valid.push_back(s);
    if (valid.empty())
        valid = {{"media", true}, {"calendar", false}, {"weather", false}};
    return valid;
}

std::unique_ptr<Page> makeWidgetPage(const std::string &name)
{
    if (name == "battery")
        return std::make_unique<BatteryPage>();
    if (name == "network")
        return std::make_unique<NetworkPage>();
    if (name == "downloads")
        return std::make_unique<DownloadsPage>();
    if (name == "timers")
        return std::make_unique<TimersPage>();
    if (name == "worldclock")
        return std::make_unique<WorldClockPage>();
    if (name == "reminders")
        return std::make_unique<RemindersPage>();
    if (name == "calc")
        return std::make_unique<CalcPage>();
    if (name == "camera")
        return std::make_unique<CameraPage>();
    if (name == "translate")
        return std::make_unique<TranslatePage>();
    if (name == "upnext")
        return std::make_unique<UpNextPage>();
    if (name == "agents")
        return std::make_unique<AgentsPage>();
    if (name == "widgets")
        return std::make_unique<GalleryPage>();
    return nullptr;
}

bool paintWidgetCard(const std::string &id, ui::Painter &p, const RectF &r, Island &island)
{
    if (id == "battery")
        paintBatteryCard(p, r, island);
    else if (id == "network")
        paintNetworkCard(p, r, island);
    else if (id == "downloads")
        paintDownloadsCard(p, r, island);
    else if (id == "timers")
        paintTimersCard(p, r, island);
    else if (id == "worldclock")
        paintWorldClockCard(p, r, island);
    else if (id == "reminders")
        paintRemindersCard(p, r, island);
    else if (id == "calc")
        paintCalcCard(p, r, island);
    else if (id == "camera")
        paintCameraCard(p, r, island);
    else if (id == "translate")
        paintTranslateCard(p, r, island);
    else if (id == "upnext")
        paintUpNextCard(p, r, island);
    else if (id == "agents")
        paintAgentsCard(p, r, island);
    else
        return false;
    return true;
}

bool pressWidgetCard(const std::string &id, PointF, const RectF &, Island &island)
{
    // A ringing alarm stops from its card; everything else opens its page.
    if (id == "timers" && !ws().ringing.empty()) {
        dismissRinging();
        hideActivity(island, "alarm");
        island.refresh();
        return true;
    }
    return false;
}

void tickWidgets(Island &island)
{
    auto &w = ws();
    const time_t now = time(nullptr);

    // Timers and alarms.
    auto &c = clockState();
    bool changed = false;
    for (auto &t : c.timers) {
        if (!t.fired && t.endsAt != 0 && timerRemaining(t, now) <= 0) {
            t.fired = true;
            changed = true;
            ring(island, t.label.empty() ? "Timer done" : t.label, "Timer done");
        }
    }
    for (auto &a : c.alarms) {
        if (a.enabled && alarmDue(a, now)) {
            a.lastFired = minuteKey(now);
            if (a.days == 0)
                a.enabled = false;
            changed = true;
            ring(island, a.label.empty() ? "Alarm" : a.label, two(a.hour) + ":" + two(a.minute));
        }
    }
    if (changed)
        saveClock();
    static int ringFor = 0;
    if (!w.ringing.empty()) {
        // The sound again every four seconds for a minute; the activity stays until stopped.
        if (++ringFor % 4 == 0 && ringFor <= 60)
            playSound("alarm-clock-elapsed");
    } else {
        ringFor = 0;
        hideActivity(island, "alarm");
    }
    const ClockTimer *soonest = nullptr;
    for (const auto &t : c.timers)
        if (!t.fired && (!soonest || timerRemaining(t, now) < timerRemaining(*soonest, now)))
            soonest = &t;
    if (soonest) {
        const int left = timerRemaining(*soonest, now);
        showActivity(island, {"clock", mmssLong(left), soonest->label + (soonest->endsAt == 0 ? " · paused" : ""),
                              0xFF9F0A, soonest->duration > 0 ? 1 - double(left) / soonest->duration : -1});
    } else if (c.stopwatch.running) {
        showActivity(island, {"clock", stopwatchText(c.stopwatch.elapsedMs(wallMs())).substr(0, 5), "Stopwatch",
                              0xFF9F0A, -1});
    } else {
        hideActivity(island, "clock");
    }

    // Reminders that came due.
    bool remindersChanged = false;
    for (auto &r : reminders()) {
        if (!r.done && !r.notified && r.due && r.due <= now) {
            r.notified = true;
            remindersChanged = true;
            playSound("message-new-instant");
            notify("Reminders", "task-due", r.text, "Reminder");
            island.toast("Reminder", r.text, "checklist-minimalistic-linear");
            showActivity(island, {"reminder", r.text, "Reminder", 0xFF9F0A, -1});
            w.reminderShownAt = Clock::now();
        }
    }
    if (remindersChanged)
        saveReminders();
    if (w.reminderShownAt != Clock::time_point {} && ago(w.reminderShownAt) > 30) {
        w.reminderShownAt = {};
        hideActivity(island, "reminder");
    }

    // Downloads: progress while one runs, a toast when it lands.
    refreshDownloads(false, false);
    const DownloadEntry *running = nullptr;
    for (const auto &d : w.downloads) {
        if (d.state == "running" && !running)
            running = &d;
        if (d.state == "done" && w.announced.insert(d.id).second && w.downloadsPrimed &&
            now - time_t(d.id / 1000) < 3600) {
            island.toast("Downloaded", fs::path(d.path).filename().string(), "download-minimalistic-linear");
        }
    }
    if (!w.downloadsPrimed) {
        // What finished before the shell started is not news.
        for (const auto &d : w.downloads)
            w.announced.insert(d.id);
        w.downloadsPrimed = true;
    }
    if (running)
        showActivity(island, {"download", fs::path(running->path).filename().string(),
                              running->total > 0 ? humanBytes(double(running->bytes)) + " of " + humanBytes(double(running->total))
                                                 : humanBytes(double(running->bytes)),
                              0x0A84FF, running->total > 0 ? double(running->bytes) / double(running->total) : -1});
    else
        hideActivity(island, "download");

    // Network throughput while its page or card shows.
    if (w.netSeenAt != Clock::time_point {} && ago(w.netSeenAt) < 3)
        sampleThroughput();

    // Agent spaces: the busiest as a live activity, with Take over and Stop a tap away.
    refreshAgents();
    const WidgetState::Space *busy = nullptr;
    for (const auto &sp : w.spaces)
        if (sp.needsYou || (sp.state == "running" && (!busy || !busy->needsYou)))
            if (!busy || sp.needsYou)
                busy = &sp;
    if (busy)
        showActivity(island, {"web-agent", busy->name, busy->needsYou ? "Needs you: " + busy->lastAction : busy->lastAction,
                              busy->needsYou ? 0xFF9F0Au : 0xBF5AF2u,
                              busy->steps > 0 ? double(busy->step) / busy->steps : -1});
    else
        hideActivity(island, "web-agent");

    CameraFeed::instance().idleCheck();
}

} // namespace cutefish::shell::island
