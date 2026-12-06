// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// More notch widgets: Battery, Network, Timer, World Clock, Reminders, Downloads, Controls,
// Markets and Calculator. Each reads the device (sysfs, NetworkManager, BlueZ, PipeWire, the
// files on disk) or says there is nothing to show; Markets is the only one that goes online.

#include "shell/island/island_pages.h"

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

#include "base/json.h"
#include "shell/island/island.h"
#include "shell/island/island_kit.h"
#include "shell/nexiloop/nexiloop_config.h"
#include "ui/theme.h"

namespace cutefish::shell::island {

using ui::Color;
using ui::PointF;
using ui::RectF;
using ui::SizeF;

namespace {

namespace fs = std::filesystem;
namespace json = base::json;
using Clock = std::chrono::steady_clock;

constexpr uint32_t kReturn = 0xff0d, kKpEnter = 0xff8d, kBackSpace = 0xff08, kEscape = 0xff1b;

Color sec(double a = 0.62)
{
    return tok::white.withAlpha(a);
}

double since(Clock::time_point t)
{
    return std::chrono::duration<double>(Clock::now() - t).count();
}

std::string two(int v)
{
    return (v < 10 ? "0" : "") + std::to_string(v);
}

std::string trimmed(std::string s)
{
    while (!s.empty() && (s.back() == '\n' || s.back() == ' ' || s.back() == '\r'))
        s.pop_back();
    size_t i = 0;
    while (i < s.size() && s[i] == ' ')
        ++i;
    return s.substr(i);
}

std::string sysValue(const fs::path &p)
{
    return trimmed(readFile(p.string(), 256));
}

double sysNumber(const fs::path &p, double fallback = -1)
{
    const std::string v = sysValue(p);
    if (v.empty())
        return fallback;
    try {
        return std::stod(v);
    } catch (...) {
        return fallback;
    }
}

std::string bytes(double b)
{
    static const char *units[] = {"B", "KB", "MB", "GB", "TB"};
    int u = 0;
    while (b >= 1000 && u < 4) {
        b /= 1000;
        ++u;
    }
    char buf[32];
    snprintf(buf, sizeof buf, u == 0 || b >= 100 ? "%.0f %s" : "%.1f %s", b, units[u]);
    return buf;
}

std::vector<std::string> splitList(const std::string &s)
{
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == ',') {
            if (!cur.empty())
                out.push_back(cur);
            cur.clear();
        } else if (c != ' ') {
            cur += c;
        }
    }
    if (!cur.empty())
        out.push_back(cur);
    return out;
}

std::string joinList(const std::vector<std::string> &v)
{
    std::string out;
    for (const auto &s : v)
        out += (out.empty() ? "" : ",") + s;
    return out;
}

void capsule(ui::Painter &p, const RectF &r, Color bg)
{
    p.fillRoundedRect(r, r.height / 2, bg);
}

void roundIcon(ui::Painter &p, const RectF &r, const std::string &glyph, Color bg, Color fg, double size = 0)
{
    p.fillEllipse(r, bg);
    const double s = size > 0 ? size : r.width * 0.5;
    icon(p, glyph, {r.x + (r.width - s) / 2, r.y + (r.height - s) / 2, s, s}, fg);
}

// A page header: icon, title, and an optional note at the right.
void header(ui::Painter &p, SizeF s, const std::string &glyph, Color tint, const std::string &title,
            const std::string &note = {})
{
    icon(p, glyph, {16, 15, 18, 18}, tint);
    text(p, title, {40, 15, 220, 18}, 14, 700, tok::text);
    if (!note.empty())
        text(p, note, {s.width - 216, 16, 200, 16}, 12, 600, sec(0.55), Align::Right, true);
}

class Base : public Page
{
public:
    void paint(ui::Painter &p, const RectF &body, Island &island) final
    {
        m_hits.clear();
        p.save();
        p.translate({body.x, body.y});
        p.clip({0, 0, body.width, body.height});
        draw(p, {body.width, body.height}, island);
        p.restore();
    }
    bool press(PointF pt, Island &island) override
    {
        for (auto it = m_hits.rbegin(); it != m_hits.rend(); ++it) {
            if (it->first.contains(pt)) {
                auto fn = it->second;
                fn();
                island.refresh();
                return true;
            }
        }
        return false;
    }

protected:
    virtual void draw(ui::Painter &p, SizeF size, Island &island) = 0;
    void hit(const RectF &r, std::function<void()> fn) { m_hits.emplace_back(r, std::move(fn)); }
    std::vector<std::pair<RectF, std::function<void()>>> m_hits;
};

// ---------------------------------------------------------------------------
// What the widgets read, shared by the pages and their dashboard cards.

struct Battery {
    bool present = false, ac = false;
    int percent = -1;
    std::string status; // Charging, Discharging, Full, Not charging
    double watts = -1, hours = -1, health = -1;
};

Battery readBattery()
{
    Battery b;
    std::error_code ec;
    for (const auto &e : fs::directory_iterator("/sys/class/power_supply", ec)) {
        const fs::path dir = e.path();
        const std::string type = sysValue(dir / "type");
        if (type == "Mains" || type == "USB") {
            b.ac = b.ac || sysValue(dir / "online") == "1";
        } else if (type == "Battery" && !b.present && sysValue(dir / "scope") != "Device") {
            b.present = true;
            b.percent = int(sysNumber(dir / "capacity"));
            b.status = sysValue(dir / "status");
            double watts = sysNumber(dir / "power_now") / 1e6;
            if (watts < 0) {
                const double amps = sysNumber(dir / "current_now") / 1e6, volts = sysNumber(dir / "voltage_now") / 1e6;
                if (amps >= 0 && volts >= 0)
                    watts = amps * volts;
            }
            b.watts = watts;
            const double now = sysNumber(dir / "energy_now"), full = sysNumber(dir / "energy_full"),
                         design = sysNumber(dir / "energy_full_design");
            if (now >= 0 && full > 0 && watts > 0.2) {
                const double wh = (b.status == "Charging" ? full - now : now) / 1e6;
                b.hours = wh / watts;
            }
            if (full > 0 && design > 0)
                b.health = std::min(1.0, full / design);
        }
    }
    return b;
}

struct Net {
    std::string iface, ip;
    bool wireless = false;
    double down = 0, up = 0; // bytes per second
    uint64_t rx = 0, tx = 0;
    Clock::time_point at;
    bool sampled = false;
};

struct Polled {
    // nmcli / bluetoothctl / wpctl / powerprofilesctl / the notification service, every few seconds
    // while a widget that needs them is on screen. Empty strings mean the tool is not there.
    std::string wifiRadio, ssid, btPower, profile;
    std::vector<std::string> btDevices;
    int dnd = -1, muted = -1, micMuted = -1;
    Clock::time_point at;
    bool loading = false, loaded = false;
};

struct Quote {
    std::string id, symbol;
    double price = 0, change = 0;
    bool ok = false;
};

struct Countdown {
    int seconds = 300;
    bool running = false, paused = false;
    Clock::time_point endsAt;
    double left = 0; // when paused
    double remaining() const
    {
        if (running)
            return std::max(0.0, std::chrono::duration<double>(endsAt - Clock::now()).count());
        return paused ? left : seconds;
    }
};

struct Stopwatch {
    bool running = false;
    Clock::time_point startedAt;
    double banked = 0;
    std::vector<double> laps;
    double elapsed() const { return banked + (running ? since(startedAt) : 0); }
};

struct Reminder {
    std::string text;
    bool done = false;
};

struct Shared {
    Net net;
    Polled polled;
    Countdown countdown;
    Stopwatch stopwatch;
    std::vector<Reminder> reminders;
    bool remindersLoaded = false;
    std::vector<Quote> quotes;
    Clock::time_point quotesAt;
    bool quotesLoading = false, quotesTried = false, quotesFailed = false;
    std::string quotesFor;
};

Shared &shared()
{
    static Shared s;
    return s;
}

void sampleNet()
{
    Net &n = shared().net;
    if (n.sampled && since(n.at) < 1.0)
        return;
    std::string iface, ip;
    ifaddrs *list = nullptr;
    if (getifaddrs(&list) == 0) {
        for (ifaddrs *a = list; a; a = a->ifa_next) {
            if (!a->ifa_addr || a->ifa_addr->sa_family != AF_INET || (a->ifa_flags & IFF_LOOPBACK) ||
                !(a->ifa_flags & IFF_RUNNING))
                continue;
            char buf[INET_ADDRSTRLEN] = {};
            inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in *>(a->ifa_addr)->sin_addr, buf, sizeof buf);
            iface = a->ifa_name;
            ip = buf;
            break;
        }
        freeifaddrs(list);
    }
    const auto now = Clock::now();
    if (iface.empty()) {
        n = Net {};
        n.at = now;
        n.sampled = true;
        return;
    }
    const fs::path dir = fs::path("/sys/class/net") / iface;
    const uint64_t rx = uint64_t(sysNumber(dir / "statistics/rx_bytes", 0)), tx = uint64_t(sysNumber(dir / "statistics/tx_bytes", 0));
    if (n.sampled && n.iface == iface && rx >= n.rx && tx >= n.tx) {
        const double dt = std::max(0.2, since(n.at));
        n.down = (rx - n.rx) / dt;
        n.up = (tx - n.tx) / dt;
    } else {
        n.down = n.up = 0;
    }
    std::error_code ec;
    n.wireless = fs::exists(dir / "wireless", ec);
    n.iface = iface;
    n.ip = ip;
    n.rx = rx;
    n.tx = tx;
    n.at = now;
    n.sampled = true;
}

void poll(Island &island, bool force = false)
{
    Polled &pl = shared().polled;
    if (pl.loading || (!force && pl.loaded && since(pl.at) < 4))
        return;
    pl.loading = true;
    // Each probe runs on its own, so one slow tool does not hold the others back. Wi-Fi is only
    // reported when the machine has a wireless interface.
    static const char *script =
            "t() { timeout 2 \"$@\" 2>/dev/null; }\n"
            "if ls -d /sys/class/net/*/wireless >/dev/null 2>&1; then\n"
            "  (echo \"wifi=$(t nmcli -t radio wifi)\") &\n"
            "  (echo \"ssid=$(t nmcli -t -f active,ssid dev wifi | sed -n 's/^yes://p' | head -1)\") &\n"
            "fi\n"
            "(echo \"bt=$(t bluetoothctl show | sed -n 's/^[[:space:]]*Powered: //p' | head -1)\") &\n"
            "(t bluetoothctl devices Connected | sed -n 's/^Device [^ ]* /btdev=/p') &\n"
            "(echo \"dnd=$(t busctl --user get-property org.cutefish.Notification /Notification org.cutefish.Notification "
            "doNotDisturb)\") &\n"
            "(echo \"vol=$(t wpctl get-volume @DEFAULT_AUDIO_SINK@)\") &\n"
            "(echo \"mic=$(t wpctl get-volume @DEFAULT_AUDIO_SOURCE@)\") &\n"
            "(echo \"profile=$(t powerprofilesctl get)\") &\n"
            "wait\n";
    runAsync({"sh", "-c", script}, [&island](int, std::string out) {
        Polled next;
        std::istringstream in(out);
        std::string line;
        while (std::getline(in, line)) {
            const auto eq = line.find('=');
            if (eq == std::string::npos)
                continue;
            const std::string k = line.substr(0, eq), v = trimmed(line.substr(eq + 1));
            if (k == "wifi")
                next.wifiRadio = v;
            else if (k == "ssid")
                next.ssid = v;
            else if (k == "bt")
                next.btPower = v;
            else if (k == "btdev")
                next.btDevices.push_back(v);
            else if (k == "dnd" && !v.empty())
                next.dnd = v.find("true") != std::string::npos;
            else if (k == "vol" && !v.empty())
                next.muted = v.find("MUTED") != std::string::npos;
            else if (k == "mic" && !v.empty())
                next.micMuted = v.find("MUTED") != std::string::npos;
            else if (k == "profile")
                next.profile = v;
        }
        next.at = Clock::now();
        next.loaded = true;
        shared().polled = next;
        island.refresh();
    });
}

// Runs a command, then polls again so the page shows what the system now says.
void act(Island &island, const std::vector<std::string> &command)
{
    runAsync(command, [&island](int, std::string) { poll(island, true); });
}

// ---------------------------------------------------------------------------
// Battery: charge, state, draw, time left, health and the power profile.

Color batteryColor(const Battery &b)
{
    if (b.status == "Charging" || b.status == "Full")
        return tok::green;
    return b.percent <= 10 ? tok::red : b.percent <= 20 ? tok::amber : tok::green;
}

std::string batteryLine(const Battery &b)
{
    if (!b.present)
        return b.ac ? "On mains power" : "No battery in this computer";
    std::string line = b.status.empty() ? "Battery" : b.status;
    if (b.hours > 0 && b.hours < 48) {
        const int m = int(b.hours * 60);
        line += " · " + (m >= 60 ? std::to_string(m / 60) + " h " + two(m % 60) + " min" : std::to_string(m) + " min") +
                (b.status == "Charging" ? " to full" : " left");
    }
    return line;
}

class BatteryPage : public Base
{
public:
    SizeF size(Island &) override { return {420, 172}; }
    std::string widgetIcon() const override { return "battery-full-linear"; }
    bool animating(Island &) override { return true; }

protected:
    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        poll(island);
        const Battery b = readBattery();
        const Polled &pl = shared().polled;
        header(p, s, b.status == "Charging" ? "battery-charge-linear" : "battery-full-linear", tok::green, "Battery");
        const PointF c {66, 100};
        if (b.present) {
            ringArc(p, c, 40, 7, b.percent / 100.0, batteryColor(b), tok::white.withAlpha(0.10));
            text(p, std::to_string(b.percent), {c.x - 30, c.y - 15, 60, 24}, 22, 700, tok::text, Align::Center, true);
            text(p, "%", {c.x - 30, c.y + 8, 60, 14}, 11, 600, sec(0.55), Align::Center);
        } else {
            ringArc(p, c, 40, 7, 0, tok::green, tok::white.withAlpha(0.10));
            icon(p, "plug-circle-linear", {c.x - 13, c.y - 13, 26, 26}, sec(0.7));
        }
        const double x = 128;
        text(p, batteryLine(b), {x, 52, s.width - x - 16, 20}, 14, 700, tok::text);
        std::string detail;
        if (b.present) {
            char buf[64];
            if (b.watts > 0.05) {
                snprintf(buf, sizeof buf, "%.1f W %s", b.watts, b.status == "Charging" ? "in" : "out");
                detail = buf;
            }
            if (b.health > 0) {
                snprintf(buf, sizeof buf, "%sHealth %d%%", detail.empty() ? "" : " · ", int(std::lround(b.health * 100)));
                detail += buf;
            }
        } else {
            detail = "Charge and time left show on a laptop";
        }
        text(p, detail, {x, 74, s.width - x - 16, 16}, 12, 500, sec(0.6), Align::Left, true);
        // Power profile (power-profiles-daemon); the row is left out without it.
        if (pl.profile.empty()) {
            text(p, pl.loaded ? "Power profiles are not available here" : "Reading power profile…", {x, 112, s.width - x - 16, 16},
                 12, 500, sec(0.45));
            return;
        }
        static const std::pair<const char *, const char *> profiles[] = {
                {"power-saver", "Saver"}, {"balanced", "Balanced"}, {"performance", "Performance"}};
        const double w = (s.width - x - 16 - 12) / 3;
        for (int i = 0; i < 3; ++i) {
            const RectF r {x + i * (w + 6), 106, w, 30};
            const bool on = pl.profile == profiles[i].first;
            capsule(p, r, on ? tok::green.withAlpha(0.22) : tok::control);
            text(p, profiles[i].second, r, 12, 700, on ? tok::green : sec(0.7), Align::Center);
            hit(r, [&island, name = std::string(profiles[i].first)] { act(island, {"powerprofilesctl", "set", name}); });
        }
    }
};

// ---------------------------------------------------------------------------
// Network: the active link, its address and live speed, Wi-Fi and Bluetooth.

std::string rate(double bytesPerSecond)
{
    return bytes(bytesPerSecond) + "/s";
}

class NetworkPage : public Base
{
public:
    SizeF size(Island &) override { return {430, 190}; }
    std::string widgetIcon() const override { return "wi-fi-router-minimalistic-linear"; }
    bool animating(Island &) override { return true; }

protected:
    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        poll(island);
        sampleNet();
        const Net &n = shared().net;
        const Polled &pl = shared().polled;
        header(p, s, "wi-fi-router-minimalistic-linear", tok::tileBlue, "Network", n.iface.empty() ? "" : n.ip);
        const bool online = !n.iface.empty();
        const std::string name = !online ? "Not connected" : n.wireless ? (pl.ssid.empty() ? "Wi-Fi" : pl.ssid) : "Wired";
        text(p, name, {16, 48, s.width - 32, 24}, 19, 700, online ? tok::text : sec(0.6));
        text(p, online ? n.iface : "No link with an address", {16, 74, 200, 16}, 12, 500, sec(0.55));
        if (online) {
            icon(p, "arrow-down-linear", {s.width - 196, 54, 14, 14}, tok::green);
            text(p, rate(n.down), {s.width - 178, 52, 78, 18}, 13, 700, tok::text, Align::Left, true);
            icon(p, "arrow-up-linear", {s.width - 96, 54, 14, 14}, tok::tileBlue);
            text(p, rate(n.up), {s.width - 78, 52, 70, 18}, 13, 700, tok::text, Align::Left, true);
        }
        // Radios.
        const double w = (s.width - 32 - 8) / 2;
        const RectF wifi {16, 104, w, 70}, bt {16 + w + 8, 104, w, 70};
        const bool wifiKnown = !pl.wifiRadio.empty(), wifiOn = pl.wifiRadio == "enabled";
        tile(p, wifi, "wi-fi-router-minimalistic-linear", "Wi-Fi",
             !pl.loaded ? "Checking…" : !wifiKnown ? "No Wi-Fi radio" : wifiOn ? (pl.ssid.empty() ? "On" : pl.ssid) : "Off", wifiOn,
             tok::tileBlue);
        if (wifiKnown)
            hit(wifi, [&island, wifiOn] { act(island, {"nmcli", "radio", "wifi", wifiOn ? "off" : "on"}); });
        const bool btKnown = !pl.btPower.empty(), btOn = pl.btPower == "yes";
        std::string btLine = !pl.loaded ? "Checking…" : !btKnown ? "No Bluetooth adapter" : btOn ? "On" : "Off";
        if (btOn && !pl.btDevices.empty())
            btLine = pl.btDevices.size() == 1 ? pl.btDevices.front() : std::to_string(pl.btDevices.size()) + " devices";
        tile(p, bt, "bluetooth-linear", "Bluetooth", btLine, btOn, tok::selectBlue);
        if (btKnown)
            hit(bt, [&island, btOn] { act(island, {"bluetoothctl", "power", btOn ? "off" : "on"}); });
    }

    static void tile(ui::Painter &p, const RectF &r, const std::string &glyph, const std::string &title, const std::string &line,
                     bool on, Color tint)
    {
        p.fillRoundedRect(r, 16, on ? tint.withAlpha(0.20) : tok::white.withAlpha(0.06));
        roundIcon(p, {r.x + 12, r.y + 17, 36, 36}, glyph, on ? tint : tok::control, tok::white, 18);
        text(p, title, {r.x + 58, r.y + 17, r.width - 66, 18}, 13.5, 700, tok::text);
        text(p, line, {r.x + 58, r.y + 37, r.width - 66, 16}, 12, 500, sec(0.6));
    }
};

// ---------------------------------------------------------------------------
// Timer and stopwatch. The countdown keeps running with the page closed (tickWidgets).

std::string clockText(double seconds, bool tenths = false)
{
    const int total = int(seconds);
    std::string out = total >= 3600 ? std::to_string(total / 3600) + ":" + two(total / 60 % 60) : two(total / 60);
    out += ":" + two(total % 60);
    if (tenths)
        out += "." + std::to_string(int((seconds - total) * 10));
    return out;
}

class TimerPage : public Base
{
public:
    SizeF size(Island &) override { return {420, 190}; }
    std::string widgetIcon() const override { return "alarm-linear"; }
    bool animating(Island &) override { return shared().countdown.running || shared().stopwatch.running; }
    void open(const std::string &arg) override { m_stopwatch = arg == "stopwatch"; }
    bool scroll(double dy, Island &island) override
    {
        Countdown &c = shared().countdown;
        if (m_stopwatch || c.running || c.paused)
            return false;
        c.seconds = std::clamp(c.seconds + (dy > 0 ? 60 : -60), 60, 12 * 3600);
        island.refresh();
        return true;
    }

protected:
    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        const RectF a {16, 14, 70, 26}, b {92, 14, 92, 26};
        capsule(p, a, m_stopwatch ? tok::control : tok::amber.withAlpha(0.22));
        text(p, "Timer", a, 13, 700, m_stopwatch ? sec(0.6) : tok::amber, Align::Center);
        capsule(p, b, m_stopwatch ? tok::tileBlue.withAlpha(0.22) : tok::control);
        text(p, "Stopwatch", b, 13, 700, m_stopwatch ? tok::tileBlue : sec(0.6), Align::Center);
        hit(a, [this] { m_stopwatch = false; });
        hit(b, [this] { m_stopwatch = true; });
        m_stopwatch ? drawStopwatch(p, s, island) : drawTimer(p, s, island);
    }

    void drawTimer(ui::Painter &p, SizeF s, Island &island)
    {
        Countdown &c = shared().countdown;
        const bool active = c.running || c.paused;
        text(p, clockText(c.remaining()), {16, 50, 200, 54}, 46, 700, tok::text, Align::Left, true);
        if (active) {
            const double f = c.seconds > 0 ? c.remaining() / c.seconds : 0;
            const RectF track {220, 74, s.width - 236, 6};
            capsule(p, track, tok::white.withAlpha(0.10));
            capsule(p, {track.x, track.y, std::max(6.0, track.width * f), 6}, tok::amber);
        } else {
            static const int presets[] = {1, 5, 10, 25, 60};
            double x = 220;
            const double w = (s.width - 236 - 4 * 5) / 5;
            for (int m : presets) {
                const RectF r {x, 62, w, 30};
                const bool on = c.seconds == m * 60;
                capsule(p, r, on ? tok::amber.withAlpha(0.22) : tok::control);
                text(p, std::to_string(m), r, 12.5, 700, on ? tok::amber : sec(0.75), Align::Center, true);
                hit(r, [&c, m] { c.seconds = m * 60; });
                x += w + 5;
            }
        }
        const RectF start {16, 132, 130, 40}, reset {154, 132, 40, 40}, minus {s.width - 104, 132, 40, 40},
                plus {s.width - 56, 132, 40, 40};
        capsule(p, start, tok::amber.withAlpha(0.22));
        text(p, c.running ? "Pause" : c.paused ? "Resume" : "Start", start, 14, 700, tok::amber, Align::Center);
        hit(start, [&c, &island] {
            if (c.running) {
                c.left = c.remaining();
                c.running = false;
                c.paused = true;
                island.clearActivity("countdown");
            } else {
                const double left = c.paused ? c.left : c.seconds;
                c.endsAt = Clock::now() + std::chrono::milliseconds(int64_t(left * 1000));
                c.running = true;
                c.paused = false;
            }
        });
        if (active) {
            roundIcon(p, reset, "restart-linear", tok::control, tok::text, 18);
            hit(reset, [&c, &island] {
                c.running = c.paused = false;
                island.clearActivity("countdown");
            });
        } else {
            roundIcon(p, minus, "minus-circle-linear", tok::control, tok::text, 18);
            roundIcon(p, plus, "add-circle-linear", tok::control, tok::text, 18);
            hit(minus, [&c] { c.seconds = std::max(60, c.seconds - 60); });
            hit(plus, [&c] { c.seconds = std::min(12 * 3600, c.seconds + 60); });
            text(p, "minutes", {220, 96, s.width - 236, 14}, 11, 500, sec(0.45), Align::Center);
        }
    }

    void drawStopwatch(ui::Painter &p, SizeF s, Island &)
    {
        Stopwatch &w = shared().stopwatch;
        text(p, clockText(w.elapsed(), true), {16, 50, 230, 54}, 46, 700, tok::text, Align::Left, true);
        double y = 52;
        const size_t first = w.laps.size() > 4 ? w.laps.size() - 4 : 0;
        for (size_t i = w.laps.size(); i > first; --i) {
            text(p, "Lap " + std::to_string(i), {s.width - 170, y, 60, 16}, 12, 600, sec(0.55));
            text(p, clockText(w.laps[i - 1], true), {s.width - 110, y, 94, 16}, 12.5, 700, tok::text, Align::Right, true);
            y += 18;
        }
        if (w.laps.empty())
            text(p, "No laps yet", {s.width - 170, 68, 154, 16}, 12, 500, sec(0.4), Align::Right);
        const RectF start {16, 132, 130, 40}, lap {154, 132, 84, 40}, reset {246, 132, 40, 40};
        capsule(p, start, tok::tileBlue.withAlpha(0.22));
        text(p, w.running ? "Stop" : w.banked > 0 ? "Resume" : "Start", start, 14, 700, tok::tileBlue, Align::Center);
        hit(start, [&w] {
            if (w.running) {
                w.banked = w.elapsed();
                w.running = false;
            } else {
                w.startedAt = Clock::now();
                w.running = true;
            }
        });
        capsule(p, lap, tok::control);
        text(p, "Lap", lap, 13.5, 700, w.running ? tok::text : sec(0.4), Align::Center);
        if (w.running)
            hit(lap, [&w] { w.laps.push_back(w.elapsed()); });
        roundIcon(p, reset, "restart-linear", tok::control, tok::text, 18);
        hit(reset, [&w] { w = Stopwatch {}; });
    }

    bool m_stopwatch = false;
};

// ---------------------------------------------------------------------------
// World Clock: the time in the cities picked (Island/WorldClocks, tz database names).

struct City {
    const char *zone, *name;
};
const City kCities[] = {
        {"Pacific/Honolulu", "Honolulu"},       {"America/Los_Angeles", "Los Angeles"}, {"America/Denver", "Denver"},
        {"America/Chicago", "Chicago"},         {"America/New_York", "New York"},       {"America/Sao_Paulo", "São Paulo"},
        {"Europe/London", "London"},            {"Europe/Paris", "Paris"},              {"Europe/Berlin", "Berlin"},
        {"Africa/Cairo", "Cairo"},              {"Africa/Johannesburg", "Johannesburg"}, {"Europe/Moscow", "Moscow"},
        {"Asia/Dubai", "Dubai"},                {"Asia/Kolkata", "Mumbai"},             {"Asia/Bangkok", "Bangkok"},
        {"Asia/Singapore", "Singapore"},        {"Asia/Shanghai", "Shanghai"},          {"Asia/Tokyo", "Tokyo"},
        {"Asia/Seoul", "Seoul"},                {"Australia/Perth", "Perth"},           {"Australia/Sydney", "Sydney"},
        {"Pacific/Auckland", "Auckland"},       {"America/Mexico_City", "Mexico City"}, {"America/Toronto", "Toronto"},
};

std::string cityName(const std::string &zone)
{
    for (const City &c : kCities)
        if (zone == c.zone)
            return c.name;
    std::string n = zone.substr(zone.rfind('/') + 1);
    std::replace(n.begin(), n.end(), '_', ' ');
    return n;
}

struct ZoneTime {
    bool ok = false;
    int hour = 0, minute = 0, dayDelta = 0;
    double offsetHours = 0; // against this computer's zone
};

ZoneTime zoneTime(const std::string &zone)
{
    ZoneTime z;
    try {
        using namespace std::chrono;
        const auto now = system_clock::now();
        const time_zone *tz = locate_zone(zone);
        const auto there = tz->get_info(now).offset;
        const auto here = current_zone()->get_info(now).offset;
        const auto local = floor<minutes>(now + there);
        const auto mine = floor<minutes>(now + here);
        const auto day = floor<days>(local);
        const hh_mm_ss hms {local - day};
        z.hour = int(hms.hours().count());
        z.minute = int(hms.minutes().count());
        z.dayDelta = int((day - floor<days>(mine)).count());
        z.offsetHours = duration<double, std::ratio<3600>>(there - here).count();
        z.ok = true;
    } catch (...) {
    }
    return z;
}

std::vector<std::string> worldZones()
{
    return splitList(nexiloop::Config::instance().value("Island/WorldClocks", "America/New_York,Europe/London,Asia/Tokyo"));
}

std::string offsetText(const ZoneTime &z)
{
    if (!z.ok)
        return "Time zone data missing";
    std::string day = z.dayDelta == 0 ? "Today" : z.dayDelta > 0 ? "Tomorrow" : "Yesterday";
    if (std::abs(z.offsetHours) < 0.01)
        return day + " · same time";
    char buf[48];
    const double a = std::abs(z.offsetHours);
    snprintf(buf, sizeof buf, std::fmod(a, 1.0) < 0.01 ? "%s · %c%.0f h" : "%s · %c%.1f h", day.c_str(), z.offsetHours > 0 ? '+' : '-', a);
    return buf;
}

void saveSetting(const std::string &key, const std::string &value);

class WorldClockPage : public Base
{
public:
    SizeF size(Island &) override
    {
        if (m_picking)
            return {560, 250};
        return {420, 62 + 44.0 * std::max<size_t>(1, std::min<size_t>(5, worldZones().size()))};
    }
    std::string widgetIcon() const override { return "global-linear"; }
    bool animating(Island &) override { return !m_picking; }

protected:
    void draw(ui::Painter &p, SizeF s, Island &) override
    {
        auto zones = worldZones();
        header(p, s, "global-linear", tok::teal, m_picking ? "Choose cities" : "World Clock");
        const RectF edit {s.width - 82, 12, 66, 26};
        capsule(p, edit, m_picking ? tok::teal.withAlpha(0.22) : tok::control);
        text(p, m_picking ? "Done" : "Cities", edit, 12.5, 700, m_picking ? tok::teal : tok::text, Align::Center);
        hit(edit, [this] { m_picking = !m_picking; });
        if (m_picking) {
            const int cols = 4;
            const double w = (s.width - 32 - 8 * (cols - 1)) / cols;
            int i = 0;
            for (const City &c : kCities) {
                const RectF r {16 + (i % cols) * (w + 8), 50 + (i / cols) * 32.0, w, 26};
                const bool on = std::find(zones.begin(), zones.end(), c.zone) != zones.end();
                capsule(p, r, on ? tok::teal.withAlpha(0.22) : tok::white.withAlpha(0.06));
                text(p, c.name, r, 12, 600, on ? tok::teal : sec(0.75), Align::Center);
                hit(r, [zones, zone = std::string(c.zone), on]() mutable {
                    if (on)
                        zones.erase(std::find(zones.begin(), zones.end(), zone));
                    else if (zones.size() < 5)
                        zones.push_back(zone);
                    else
                        zones.back() = zone;
                    saveSetting("Island/WorldClocks", joinList(zones));
                });
                ++i;
            }
            return;
        }
        if (zones.empty()) {
            text(p, "No cities chosen", {16, 56, s.width - 32, 18}, 13, 600, sec(0.5), Align::Center);
            return;
        }
        double y = 50;
        for (size_t i = 0; i < zones.size() && i < 5; ++i) {
            const ZoneTime z = zoneTime(zones[i]);
            const bool night = z.ok && (z.hour < 6 || z.hour >= 19);
            if (i > 0)
                p.fillRect({16, y - 2, s.width - 32, 1}, tok::white.withAlpha(0.07));
            icon(p, night ? "moon-linear" : "sun-linear", {16, y + 11, 18, 18}, night ? tok::indigo : tok::amber);
            text(p, cityName(zones[i]), {44, y + 3, 200, 18}, 14, 700, tok::text);
            text(p, offsetText(z), {44, y + 22, 220, 14}, 11.5, 500, sec(0.55), Align::Left, true);
            text(p, z.ok ? two(z.hour) + ":" + two(z.minute) : "—", {s.width - 136, y + 4, 120, 32}, 26, 600, tok::text, Align::Right,
                 true);
            y += 44;
        }
    }
    bool m_picking = false;
};

// ---------------------------------------------------------------------------
// Reminders: a short list kept in ~/.local/share/nexiloop/reminders.json.

std::string remindersFile()
{
    return home() + "/.local/share/nexiloop/reminders.json";
}

std::vector<Reminder> &reminders()
{
    Shared &sh = shared();
    if (!sh.remindersLoaded) {
        sh.remindersLoaded = true;
        const auto v = json::Value::parse(readFile(remindersFile()));
        if (v && v->isArray())
            for (const json::Value &item : v->toArray())
                if (item.isObject() && item["text"].isString())
                    sh.reminders.push_back({item["text"].toString(), item["done"].toBool()});
    }
    return sh.reminders;
}

void saveReminders()
{
    json::Value::Array items;
    for (const Reminder &r : shared().reminders) {
        json::Value o = json::Value::object();
        o.insert("text", json::Value(r.text));
        o.insert("done", json::Value(r.done));
        items.push_back(std::move(o));
    }
    std::error_code ec;
    fs::create_directories(fs::path(remindersFile()).parent_path(), ec);
    writeFileAtomic(remindersFile(), json::Value(std::move(items)).serialize());
}

void popUtf8(std::string &s)
{
    while (!s.empty()) {
        const unsigned char c = s.back();
        s.pop_back();
        if ((c & 0xC0) != 0x80)
            break;
    }
}

class RemindersPage : public Base
{
public:
    static constexpr size_t kRows = 4;
    SizeF size(Island &) override { return {420, 236}; }
    std::string widgetIcon() const override { return "checklist-minimalistic-linear"; }
    bool wantsKeyboard(Island &) override { return true; }
    bool animating(Island &) override { return true; }
    bool key(uint32_t key, const std::string &t, Island &island) override
    {
        if (key == kEscape) {
            if (m_draft.empty())
                return false;
            m_draft.clear();
        } else if (key == kBackSpace) {
            popUtf8(m_draft);
        } else if (key == kReturn || key == kKpEnter) {
            add();
        } else if (!t.empty() && static_cast<unsigned char>(t[0]) >= 0x20 && m_draft.size() < 200) {
            m_draft += t;
        } else {
            return false;
        }
        island.refresh();
        return true;
    }
    bool scroll(double dy, Island &island) override
    {
        const size_t n = reminders().size();
        if (n <= kRows)
            return false;
        m_top = size_t(std::clamp<long>(long(m_top) + (dy > 0 ? 1 : -1), 0, long(n - kRows)));
        island.refresh();
        return true;
    }

protected:
    void add()
    {
        const std::string t = trimmed(m_draft);
        if (t.empty())
            return;
        reminders().insert(reminders().begin(), {t, false});
        saveReminders();
        m_draft.clear();
        m_top = 0;
    }

    void draw(ui::Painter &p, SizeF s, Island &) override
    {
        auto &list = reminders();
        const size_t open = size_t(std::count_if(list.begin(), list.end(), [](const Reminder &r) { return !r.done; }));
        std::string note = list.empty() ? "" : std::to_string(open) + " to do";
        if (list.size() > kRows)
            note += " · " + std::to_string(m_top + 1) + "–" + std::to_string(std::min(list.size(), m_top + kRows)) + " of " +
                    std::to_string(list.size());
        header(p, s, "checklist-minimalistic-linear", tok::orange, "Reminders", note);
        const RectF field {16, 46, s.width - 32, 36};
        p.fillRoundedRect(field, 12, tok::control);
        if (m_draft.empty()) {
            text(p, "Type a reminder and press Enter", {field.x + 14, field.y, field.width - 60, field.height}, 13, 500, sec(0.45));
        } else {
            const double w = text(p, m_draft, {field.x + 14, field.y, field.width - 60, field.height}, 13, 600, tok::text);
            if (std::fmod(since(Clock::time_point {}), 1.0) < 0.6)
                p.fillRect({field.x + 15 + w, field.y + 10, 1.5, 16}, tok::orange);
        }
        const RectF addBtn {field.right() - 32, field.y + 4, 28, 28};
        roundIcon(p, addBtn, "add-circle-linear", m_draft.empty() ? tok::controlActive : tok::orange, tok::white, 16);
        hit(addBtn, [this] { add(); });
        if (list.empty()) {
            text(p, "Nothing to remember yet", {16, 136, s.width - 32, 18}, 13, 600, sec(0.45), Align::Center);
            return;
        }
        m_top = std::min(m_top, list.size() > kRows ? list.size() - kRows : 0);
        double y = 92;
        for (size_t i = m_top; i < list.size() && i < m_top + kRows; ++i) {
            const Reminder &r = list[i];
            const RectF row {16, y, s.width - 32, 32}, box {20, y + 6, 20, 20}, bin {s.width - 44, y + 6, 20, 20};
            if (r.done)
                icon(p, "check-circle-bold", box, tok::orange);
            else
                p.strokeRoundedRect(box.adjusted(1, 1, -1, -1), 9, sec(0.45));
            text(p, r.text, {50, y, s.width - 104, 32}, 13, 500, r.done ? sec(0.4) : tok::text);
            icon(p, "trash-bin-minimalistic-linear", bin.adjusted(2, 2, -2, -2), sec(0.4));
            hit(row, [i] {
                auto &l = reminders();
                if (i < l.size()) {
                    l[i].done = !l[i].done;
                    saveReminders();
                }
            });
            hit(bin.adjusted(-6, -6, 6, 6), [i] {
                auto &l = reminders();
                if (i < l.size()) {
                    l.erase(l.begin() + long(i));
                    saveReminders();
                }
            });
            y += 34;
        }
    }

    std::string m_draft;
    size_t m_top = 0;
};

// ---------------------------------------------------------------------------
// Downloads: the newest files in the Downloads folder; a click opens one.

struct Download {
    std::string path, name;
    uintmax_t size = 0;
    double age = 0; // seconds
    bool partial = false, folder = false;
};

std::string downloadsDir()
{
    const char *env = getenv("XDG_DOWNLOAD_DIR");
    if (env && *env)
        return env;
    const std::string conf = readFile(home() + "/.config/user-dirs.dirs", 8192);
    const auto at = conf.find("XDG_DOWNLOAD_DIR=\"");
    if (at != std::string::npos) {
        std::string v = conf.substr(at + 18, conf.find('"', at + 18) - at - 18);
        if (v.rfind("$HOME", 0) == 0)
            v = home() + v.substr(5);
        if (!v.empty())
            return v;
    }
    return home() + "/Downloads";
}

std::vector<Download> &downloads(bool force = false)
{
    static std::vector<Download> list;
    static Clock::time_point at;
    static bool loaded = false;
    if (loaded && !force && since(at) < 2)
        return list;
    loaded = true;
    at = Clock::now();
    list.clear();
    std::error_code ec;
    const auto now = fs::file_time_type::clock::now();
    size_t seen = 0;
    for (const auto &e : fs::directory_iterator(downloadsDir(), ec)) {
        if (++seen > 2000)
            break;
        const std::string name = e.path().filename().string();
        if (name.empty() || name.front() == '.')
            continue;
        Download d;
        d.path = e.path().string();
        d.name = name;
        d.folder = e.is_directory(ec);
        d.size = d.folder ? 0 : e.file_size(ec);
        d.age = std::chrono::duration<double>(now - e.last_write_time(ec)).count();
        const std::string ext = e.path().extension().string();
        d.partial = ext == ".part" || ext == ".crdownload" || ext == ".download" || ext == ".partial";
        list.push_back(std::move(d));
    }
    std::sort(list.begin(), list.end(), [](const Download &a, const Download &b) { return a.age < b.age; });
    if (list.size() > 40)
        list.resize(40);
    return list;
}

std::string ago(double seconds)
{
    if (seconds < 60)
        return "just now";
    if (seconds < 3600)
        return std::to_string(int(seconds / 60)) + " min ago";
    if (seconds < 86400)
        return std::to_string(int(seconds / 3600)) + " h ago";
    return std::to_string(int(seconds / 86400)) + " d ago";
}

std::string fileGlyph(const Download &d)
{
    if (d.folder)
        return "folder-linear";
    std::string ext = fs::path(d.name).extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
    if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".webp" || ext == ".gif" || ext == ".svg")
        return "gallery-linear";
    if (ext == ".zip" || ext == ".gz" || ext == ".xz" || ext == ".zst" || ext == ".7z" || ext == ".tar" || ext == ".deb")
        return "zip-file-linear";
    if (ext == ".mp3" || ext == ".flac" || ext == ".ogg" || ext == ".wav" || ext == ".m4a")
        return "music-note-2-linear";
    if (ext == ".txt" || ext == ".md" || ext == ".pdf" || ext == ".doc" || ext == ".docx" || ext == ".odt")
        return "file-text-linear";
    return "document-linear";
}

class DownloadsPage : public Base
{
public:
    static constexpr size_t kRows = 4;
    SizeF size(Island &) override { return {440, 60 + 40.0 * kRows}; }
    std::string widgetIcon() const override { return "download-minimalistic-linear"; }
    bool animating(Island &) override { return true; }
    bool scroll(double dy, Island &island) override
    {
        const size_t n = downloads().size();
        if (n <= kRows)
            return false;
        m_top = size_t(std::clamp<long>(long(m_top) + (dy > 0 ? 1 : -1), 0, long(n - kRows)));
        island.refresh();
        return true;
    }

protected:
    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        const auto &list = downloads();
        header(p, s, "download-minimalistic-linear", tok::selectBlue, "Downloads");
        const RectF open {s.width - 112, 12, 96, 26};
        capsule(p, open, tok::control);
        text(p, "Open Folder", open, 12, 700, tok::text, Align::Center);
        hit(open, [&island] {
            runAsync({"xdg-open", downloadsDir()});
            island.collapse();
        });
        if (list.empty()) {
            text(p, "No files in Downloads", {16, 110, s.width - 32, 18}, 13, 600, sec(0.45), Align::Center);
            return;
        }
        m_top = std::min(m_top, list.size() > kRows ? list.size() - kRows : 0);
        double y = 50;
        for (size_t i = m_top; i < list.size() && i < m_top + kRows; ++i) {
            const Download &d = list[i];
            const RectF row {12, y, s.width - 24, 38};
            p.fillRoundedRect({16, y + 3, 32, 32}, 9, tok::selectBlue.withAlpha(d.partial ? 0.30 : 0.16));
            icon(p, d.partial ? "download-minimalistic-linear" : fileGlyph(d), {23, y + 10, 18, 18}, tok::selectBlue);
            text(p, d.name, {58, y + 2, s.width - 74, 18}, 13, 600, tok::text);
            const std::string detail = d.partial ? "Downloading · " + bytes(double(d.size)) + " so far"
                                                 : (d.folder ? "Folder" : bytes(double(d.size))) + " · " + ago(d.age);
            text(p, detail, {58, y + 20, s.width - 74, 15}, 11.5, 500, d.partial ? tok::selectBlue : sec(0.55), Align::Left, true);
            hit(row, [&island, path = d.path] {
                runAsync({"xdg-open", path});
                island.collapse();
            });
            y += 40;
        }
    }
    size_t m_top = 0;
};

// ---------------------------------------------------------------------------
// Controls: the switches people reach for, each showing what the system reports.

class ControlsPage : public Base
{
public:
    SizeF size(Island &) override { return {456, 204}; }
    std::string widgetIcon() const override { return "tuning-2-linear"; }
    bool animating(Island &) override { return true; }

protected:
    struct Item {
        std::string glyph, name, state;
        bool on = false, known = true;
        Color tint;
        std::function<void()> toggle;
    };

    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        poll(island);
        const Polled &pl = shared().polled;
        const bool dark = ui::Theme::current().darkMode;
        const bool wifiOn = pl.wifiRadio == "enabled", btOn = pl.btPower == "yes";
        auto onOff = [&pl](bool known, bool on) { return !pl.loaded ? "…" : !known ? "Not available" : on ? "On" : "Off"; };
        const std::vector<Item> items = {
                {"moon-linear", "Dark Mode", dark ? "On" : "Off", dark, true, tok::indigo,
                 [&island, dark] {
                     act(island, {"busctl", "--user", "call", "org.cutefish.Services", "/org/cutefish/Services/Appearance",
                                  "org.cutefish.Services.Appearance", "setDarkMode", "b", dark ? "false" : "true"});
                 }},
                {"bell-off-linear", "Do Not Disturb", onOff(pl.dnd >= 0, pl.dnd == 1), pl.dnd == 1, pl.dnd >= 0, tok::purple,
                 [&island, on = pl.dnd == 1] {
                     act(island, {"busctl", "--user", "call", "org.cutefish.Notification", "/Notification",
                                  "org.cutefish.Notification", "setDoNotDisturb", "b", on ? "false" : "true"});
                 }},
                {"wi-fi-router-minimalistic-linear", "Wi-Fi", onOff(!pl.wifiRadio.empty(), wifiOn), wifiOn, !pl.wifiRadio.empty(),
                 tok::tileBlue, [&island, wifiOn] { act(island, {"nmcli", "radio", "wifi", wifiOn ? "off" : "on"}); }},
                {"bluetooth-linear", "Bluetooth", onOff(!pl.btPower.empty(), btOn), btOn, !pl.btPower.empty(), tok::selectBlue,
                 [&island, btOn] { act(island, {"bluetoothctl", "power", btOn ? "off" : "on"}); }},
                {"volume-cross-linear", "Mute Sound", onOff(pl.muted >= 0, pl.muted == 1), pl.muted == 1, pl.muted >= 0, tok::coral,
                 [&island] { act(island, {"wpctl", "set-mute", "@DEFAULT_AUDIO_SINK@", "toggle"}); }},
                {"microphone-2-linear", "Mute Mic", onOff(pl.micMuted >= 0, pl.micMuted == 1), pl.micMuted == 1, pl.micMuted >= 0,
                 tok::red, [&island] { act(island, {"wpctl", "set-mute", "@DEFAULT_AUDIO_SOURCE@", "toggle"}); }},
        };
        const double gap = 8, w = (s.width - 28 - 2 * gap) / 3, h = 84;
        for (size_t i = 0; i < items.size(); ++i) {
            const Item &it = items[i];
            const RectF r {14 + (i % 3) * (w + gap), 14 + double(i / 3) * (h + gap), w, h};
            p.fillRoundedRect(r, 18, it.on ? it.tint.withAlpha(0.22) : tok::white.withAlpha(0.06));
            roundIcon(p, {r.x + 12, r.y + 12, 32, 32}, it.glyph, it.on ? it.tint : tok::control,
                      it.known ? tok::white : sec(0.4), 16);
            text(p, it.name, {r.x + 12, r.y + 48, r.width - 20, 16}, 12.5, 700, it.known ? tok::text : sec(0.5));
            text(p, it.state, {r.x + 12, r.y + 64, r.width - 20, 14}, 11, 500, sec(0.55));
            if (it.known)
                hit(r, it.toggle);
        }
    }
};

// ---------------------------------------------------------------------------
// Markets: crypto prices from CoinGecko's public API (Island/MarketsOnline turns it off).

struct Coin {
    const char *id, *symbol, *name;
};
const Coin kCoins[] = {{"bitcoin", "BTC", "Bitcoin"},   {"ethereum", "ETH", "Ethereum"}, {"solana", "SOL", "Solana"},
                       {"ripple", "XRP", "XRP"},        {"binancecoin", "BNB", "BNB"},   {"dogecoin", "DOGE", "Dogecoin"},
                       {"cardano", "ADA", "Cardano"},   {"litecoin", "LTC", "Litecoin"}, {"monero", "XMR", "Monero"},
                       {"polkadot", "DOT", "Polkadot"}, {"chainlink", "LINK", "Chainlink"}, {"tron", "TRX", "TRON"}};

const Coin *coin(const std::string &id)
{
    for (const Coin &c : kCoins)
        if (id == c.id)
            return &c;
    return nullptr;
}

std::vector<std::string> marketIds()
{
    std::vector<std::string> out;
    for (const auto &id : splitList(nexiloop::Config::instance().value("Island/Markets", "bitcoin,ethereum,solana")))
        if (coin(id) && out.size() < 4)
            out.push_back(id);
    return out;
}

bool marketsOnline()
{
    return nexiloop::Config::instance().flag("Island/MarketsOnline", true);
}

void refreshQuotes(Island &island)
{
    Shared &sh = shared();
    const std::string want = joinList(marketIds());
    if (!marketsOnline() || want.empty() || sh.quotesLoading)
        return;
    if (sh.quotesTried && sh.quotesFor == want && since(sh.quotesAt) < (sh.quotesFailed ? 30 : 120))
        return;
    sh.quotesLoading = true;
    runAsync({"curl", "-fsS", "-m", "8",
              "https://api.coingecko.com/api/v3/simple/price?vs_currencies=usd&include_24hr_change=true&ids=" + want},
             [&island, want](int code, std::string out) {
                 Shared &sh = shared();
                 sh.quotesLoading = false;
                 sh.quotesTried = true;
                 sh.quotesAt = Clock::now();
                 sh.quotesFor = want;
                 const auto v = code == 0 ? json::Value::parse(out) : std::nullopt;
                 if (!v || !v->isObject()) {
                     sh.quotesFailed = true;
                     island.refresh();
                     return;
                 }
                 sh.quotesFailed = false;
                 sh.quotes.clear();
                 for (const auto &id : splitList(want)) {
                     const json::Value &q = (*v)[id];
                     Quote quote;
                     quote.id = id;
                     quote.symbol = coin(id) ? coin(id)->symbol : id;
                     quote.ok = q.isObject() && q["usd"].isNumber();
                     quote.price = q["usd"].toDouble();
                     quote.change = q["usd_24h_change"].toDouble();
                     sh.quotes.push_back(quote);
                 }
                 island.refresh();
             });
}

std::string money(double v)
{
    char buf[40];
    snprintf(buf, sizeof buf, v >= 1000 ? "$%.0f" : v >= 1 ? "$%.2f" : "$%.4f", v);
    std::string s = buf;
    if (v >= 1000)
        for (int i = int(s.size()) - 3; i > 1; i -= 3)
            s.insert(size_t(i), ",");
    return s;
}

std::string percent(double v)
{
    char buf[24];
    snprintf(buf, sizeof buf, "%+.2f%%", v);
    return buf;
}

const Quote *quoteOf(const std::string &id)
{
    for (const Quote &q : shared().quotes)
        if (q.id == id && q.ok)
            return &q;
    return nullptr;
}

std::string marketsNote()
{
    const Shared &sh = shared();
    if (!marketsOnline())
        return "Online prices are off";
    if (sh.quotesFailed)
        return sh.quotes.empty() ? "Can't reach CoinGecko" : "Offline · last known";
    if (!sh.quotesTried)
        return "Loading…";
    return "24 h · CoinGecko";
}

class MarketsPage : public Base
{
public:
    SizeF size(Island &) override
    {
        if (m_picking)
            return {480, 186};
        return {420, 62 + 42.0 * std::max<size_t>(1, marketIds().size())};
    }
    std::string widgetIcon() const override { return "graph-up-linear"; }
    bool animating(Island &) override { return shared().quotesLoading; }

protected:
    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        refreshQuotes(island);
        auto ids = marketIds();
        header(p, s, "graph-up-linear", tok::green, m_picking ? "Choose coins" : "Markets");
        const RectF edit {s.width - 82, 12, 66, 26};
        capsule(p, edit, m_picking ? tok::green.withAlpha(0.22) : tok::control);
        text(p, m_picking ? "Done" : "Coins", edit, 12.5, 700, m_picking ? tok::green : tok::text, Align::Center);
        hit(edit, [this] { m_picking = !m_picking; });
        if (m_picking) {
            const int cols = 4;
            const double w = (s.width - 32 - 8 * (cols - 1)) / cols;
            int i = 0;
            for (const Coin &c : kCoins) {
                const RectF r {16 + (i % cols) * (w + 8), 50 + (i / cols) * 32.0, w, 26};
                const bool on = std::find(ids.begin(), ids.end(), c.id) != ids.end();
                capsule(p, r, on ? tok::green.withAlpha(0.22) : tok::white.withAlpha(0.06));
                text(p, c.name, r, 12, 600, on ? tok::green : sec(0.75), Align::Center);
                hit(r, [ids, id = std::string(c.id), on]() mutable {
                    if (on) {
                        if (ids.size() > 1)
                            ids.erase(std::find(ids.begin(), ids.end(), id));
                    } else if (ids.size() < 4) {
                        ids.push_back(id);
                    } else {
                        ids.back() = id;
                    }
                    saveSetting("Island/Markets", joinList(ids));
                });
                ++i;
            }
            text(p, "Up to four. Prices come from CoinGecko over the internet.", {16, 154, s.width - 32, 16}, 11.5,
                 500, sec(0.45));
            return;
        }
        text(p, marketsNote(), {s.width - 290, 17, 196, 16}, 11.5, 600, sec(0.5), Align::Right);
        double y = 50;
        for (size_t i = 0; i < ids.size(); ++i) {
            const Coin *c = coin(ids[i]);
            const Quote *q = quoteOf(ids[i]);
            if (i > 0)
                p.fillRect({16, y - 2, s.width - 32, 1}, tok::white.withAlpha(0.07));
            text(p, c->symbol, {16, y + 3, 80, 18}, 14, 700, tok::text);
            text(p, c->name, {16, y + 21, 140, 14}, 11.5, 500, sec(0.55));
            if (q) {
                const Color tint = q->change >= 0 ? tok::green : tok::red;
                text(p, money(q->price), {s.width - 250, y + 6, 140, 24}, 18, 700, tok::text, Align::Right, true);
                const RectF chip {s.width - 96, y + 7, 80, 24};
                capsule(p, chip, tint.withAlpha(0.20));
                text(p, percent(q->change), chip, 12, 700, tint, Align::Center, true);
            } else {
                text(p, "—", {s.width - 136, y + 6, 120, 24}, 18, 700, sec(0.4), Align::Right);
            }
            y += 42;
        }
    }
    bool m_picking = false;
};

// ---------------------------------------------------------------------------
// Calculator: an expression (+ − × ÷ ^ %, brackets, sqrt) or a conversion ("12 km to mi").

class Parser
{
public:
    explicit Parser(const std::string &s) : m_s(s) {}
    bool run(double &out)
    {
        out = expr();
        skip();
        return m_ok && m_i == m_s.size() && std::isfinite(out);
    }

private:
    void skip()
    {
        while (m_i < m_s.size() && m_s[m_i] == ' ')
            ++m_i;
    }
    bool eat(char c)
    {
        skip();
        if (m_i < m_s.size() && m_s[m_i] == c) {
            ++m_i;
            return true;
        }
        return false;
    }
    double expr()
    {
        double v = term();
        for (;;) {
            if (eat('+'))
                v += term();
            else if (eat('-'))
                v -= term();
            else
                return v;
        }
    }
    double term()
    {
        double v = power();
        for (;;) {
            if (eat('*')) {
                v *= power();
            } else if (eat('/')) {
                const double d = power();
                if (d == 0)
                    m_ok = false;
                else
                    v /= d;
            } else {
                return v;
            }
        }
    }
    double power()
    {
        const double base = unary();
        if (eat('^'))
            return std::pow(base, power());
        return base;
    }
    double unary()
    {
        if (eat('-'))
            return -unary();
        if (eat('+'))
            return unary();
        double v = atom();
        while (eat('%'))
            v /= 100;
        return v;
    }
    double atom()
    {
        skip();
        if (eat('(')) {
            const double v = expr();
            if (!eat(')'))
                m_ok = false;
            return v;
        }
        if (m_s.compare(m_i, 4, "sqrt") == 0) {
            m_i += 4;
            const double v = atom();
            if (v < 0)
                m_ok = false;
            return std::sqrt(std::max(0.0, v));
        }
        if (m_s.compare(m_i, 2, "pi") == 0) {
            m_i += 2;
            return M_PI;
        }
        const size_t start = m_i;
        while (m_i < m_s.size() && (std::isdigit(static_cast<unsigned char>(m_s[m_i])) || m_s[m_i] == '.'))
            ++m_i;
        if (start == m_i) {
            m_ok = false;
            return 0;
        }
        try {
            return std::stod(m_s.substr(start, m_i - start));
        } catch (...) {
            m_ok = false;
            return 0;
        }
    }
    const std::string &m_s;
    size_t m_i = 0;
    bool m_ok = true;
};

struct Unit {
    const char *name, *kind;
    double factor; // to the kind's base unit
};
const Unit kUnits[] = {
        {"mm", "length", 0.001},   {"cm", "length", 0.01},    {"m", "length", 1},        {"km", "length", 1000},
        {"in", "length", 0.0254},  {"ft", "length", 0.3048},  {"yd", "length", 0.9144},  {"mi", "length", 1609.344},
        {"mg", "mass", 1e-6},      {"g", "mass", 0.001},      {"kg", "mass", 1},         {"oz", "mass", 0.028349523125},
        {"lb", "mass", 0.45359237}, {"t", "mass", 1000},      {"ml", "volume", 0.001},   {"l", "volume", 1},
        {"gal", "volume", 3.785411784}, {"cup", "volume", 0.2365882365}, {"s", "time", 1}, {"min", "time", 60},
        {"h", "time", 3600},       {"d", "time", 86400},      {"b", "data", 1},          {"kb", "data", 1e3},
        {"mb", "data", 1e6},       {"gb", "data", 1e9},       {"tb", "data", 1e12},      {"kmh", "speed", 1 / 3.6},
        {"mph", "speed", 0.44704}, {"ms", "speed", 1},        {"kn", "speed", 0.514444},
};

std::string number(double v)
{
    char buf[48];
    snprintf(buf, sizeof buf, "%.10g", v);
    return buf;
}

// "12 km to mi", "72 f in c". False when the text is not a conversion.
bool convert(const std::string &in, std::string &out)
{
    std::string s;
    for (char c : in)
        s += char(std::tolower(static_cast<unsigned char>(c)));
    size_t sep = s.find(" to ");
    if (sep == std::string::npos)
        sep = s.find(" in ");
    if (sep == std::string::npos)
        return false;
    std::string left = trimmed(s.substr(0, sep)), to = trimmed(s.substr(sep + 4));
    size_t i = left.size();
    while (i > 0 && (std::isalpha(static_cast<unsigned char>(left[i - 1])) || left[i - 1] == '/'))
        --i;
    std::string from = left.substr(i);
    from.erase(std::remove(from.begin(), from.end(), '/'), from.end());
    to.erase(std::remove(to.begin(), to.end(), '/'), to.end());
    double value = 0;
    const std::string amount = trimmed(left.substr(0, i));
    if (from.empty() || to.empty() || !Parser(amount).run(value))
        return false;
    auto temp = [](const std::string &u) { return u == "c" || u == "f" || u == "k"; };
    if (temp(from) && temp(to)) {
        const double c = from == "c" ? value : from == "f" ? (value - 32) * 5 / 9 : value - 273.15;
        const double r = to == "c" ? c : to == "f" ? c * 9 / 5 + 32 : c + 273.15;
        out = number(std::round(r * 100) / 100) + (to == "k" ? " K" : to == "c" ? " °C" : " °F");
        return true;
    }
    const Unit *a = nullptr, *b = nullptr;
    for (const Unit &u : kUnits) {
        if (from == u.name)
            a = &u;
        if (to == u.name)
            b = &u;
    }
    if (!a || !b || std::string(a->kind) != b->kind)
        return false;
    out = number(value * a->factor / b->factor) + " " + b->name;
    return true;
}

class CalculatorPage : public Base
{
public:
    SizeF size(Island &) override { return {420, 276}; }
    std::string widgetIcon() const override { return "calculator-linear"; }
    bool wantsKeyboard(Island &) override { return true; }
    bool key(uint32_t key, const std::string &t, Island &island) override
    {
        if (key == kEscape) {
            if (m_input.empty())
                return false;
            m_input.clear();
        } else if (key == kBackSpace) {
            popUtf8(m_input);
        } else if (key == kReturn || key == kKpEnter || t == "=") {
            commit(island);
        } else if (!t.empty() && static_cast<unsigned char>(t[0]) >= 0x20 && m_input.size() < 80) {
            m_input += t;
        } else {
            return false;
        }
        island.refresh();
        return true;
    }

protected:
    // The answer for what is typed; empty while it is not a whole expression.
    std::string answer() const
    {
        if (trimmed(m_input).empty())
            return {};
        std::string out;
        if (convert(m_input, out))
            return out;
        std::string expr;
        for (size_t i = 0; i < m_input.size(); ++i) {
            const unsigned char c = static_cast<unsigned char>(m_input[i]);
            if (c == 0xC3 && i + 1 < m_input.size()) { // × and ÷
                const unsigned char d = static_cast<unsigned char>(m_input[i + 1]);
                expr += d == 0x97 ? '*' : d == 0xB7 ? '/' : '?';
                ++i;
            } else if (c == 0xE2 && i + 2 < m_input.size()) { // − (U+2212)
                expr += '-';
                i += 2;
            } else {
                expr += char(c == 'x' || c == 'X' ? '*' : std::tolower(c));
            }
        }
        double v = 0;
        return Parser(expr).run(v) ? number(v) : std::string();
    }
    void commit(Island &island)
    {
        const std::string a = answer();
        if (a.empty())
            return;
        m_last = m_input + " = " + a;
        runAsync({"wl-copy"}, {}, a);
        island.toast("Copied", a, "check-circle-bold");
        const auto space = a.find(' ');
        m_input = space == std::string::npos ? a : a.substr(0, space);
    }

    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        const RectF field {14, 14, s.width - 28, 66};
        p.fillRoundedRect(field, 16, tok::white.withAlpha(0.06));
        const std::string a = answer();
        text(p, m_input.empty() ? (m_last.empty() ? "Type 12*(3+4) or 5 km to mi" : m_last) : m_input,
             {field.x + 14, field.y + 8, field.width - 28, 18}, 13, 500, sec(m_input.empty() ? 0.4 : 0.7), Align::Right, true);
        text(p, a.empty() ? (m_input.empty() ? "0" : "…") : a, {field.x + 14, field.y + 28, field.width - 28, 32}, 26, 700,
             a.empty() ? sec(0.4) : tok::text, Align::Right, true);
        static const char *keys[4][5] = {{"7", "8", "9", "÷", "C"},
                                        {"4", "5", "6", "×", "("},
                                        {"1", "2", "3", "−", ")"},
                                        {"0", ".", "%", "+", "="}};
        const double gap = 6, w = (s.width - 28 - 4 * gap) / 5, h = 38;
        for (int r = 0; r < 4; ++r) {
            for (int c = 0; c < 5; ++c) {
                const std::string k = keys[r][c];
                const RectF b {14 + c * (w + gap), 90 + r * (h + gap), w, h};
                const bool op = c == 3, eq = k == "=", clear = k == "C";
                capsule(p, b, eq ? tok::orange : op ? tok::orange.withAlpha(0.22) : c == 4 ? tok::controlActive : tok::control);
                text(p, k, b, 16, 600, eq ? tok::white : op ? tok::orange : clear ? tok::coral : tok::text, Align::Center, true);
                hit(b, [this, k, eq, clear, &island] {
                    if (clear)
                        m_input.clear();
                    else if (eq)
                        commit(island);
                    else if (m_input.size() < 80)
                        m_input += k;
                });
            }
        }
    }

    std::string m_input, m_last;
};

// ---------------------------------------------------------------------------

void small(ui::Painter &p, const RectF &r, const std::string &glyph, Color tint, const std::string &big, const std::string &line)
{
    icon(p, glyph, {r.x + 8, r.y + 8, 18, 18}, tint);
    text(p, big, {r.x + 8, r.y + 40, r.width - 16, 34}, 26, 700, tok::text, Align::Left, true);
    text(p, line, {r.x + 8, r.y + 80, r.width - 16, 16}, 11.5, 500, sec(0.6));
}

void saveSetting(const std::string &key, const std::string &value)
{
    setIslandConfig(key, value);
}

} // namespace

// ---------------------------------------------------------------------------
// Hi-Fi: the browser's tabs and its agents, read from the status file Hi-Fi keeps in the
// runtime directory. An action an agent waits on is approved or denied right here.

struct HifiSpace {
    std::string id, name, status;
    bool agent = false, busy = false;
    int tabs = 0;
};
struct HifiPending {
    int64_t id = 0;
    std::string space, action, reason;
};
struct HifiStatus {
    bool running = false;
    int tabs = 0, sleeping = 0, agents = 0, memory = 0;
    std::string title;
    std::vector<HifiSpace> spaces;
    std::vector<HifiPending> pending;
};

std::string hifiRuntime()
{
    const char *dir = getenv("XDG_RUNTIME_DIR");
    return dir && *dir ? dir : "/tmp";
}

const HifiStatus &hifiStatus(bool force = false)
{
    static HifiStatus st;
    static Clock::time_point at;
    static bool loaded = false;
    if (loaded && !force && since(at) < 1)
        return st;
    loaded = true;
    at = Clock::now();
    st = {};
    const auto v = json::Value::parse(readFile(hifiRuntime() + "/hifi-status.json", 256 * 1024));
    if (!v || !v->isObject())
        return st;
    // The file outlives a Hi-Fi that was killed: it counts only while that process is there.
    const int64_t pid = (*v)["pid"].toInt();
    std::error_code ec;
    if (pid <= 0 || !fs::exists("/proc/" + std::to_string(pid), ec))
        return st;
    st.running = true;
    st.tabs = int((*v)["tabs"].toInt());
    st.sleeping = int((*v)["sleeping"].toInt());
    st.agents = int((*v)["agents"].toInt());
    st.memory = int((*v)["memory_mb"].toInt());
    st.title = (*v)["title"].toString();
    if ((*v)["spaces"].isArray())
        for (const json::Value &s : (*v)["spaces"].toArray())
            st.spaces.push_back({s["id"].toString(), s["name"].toString(), s["status"].toString(), s["agent"].toBool(),
                                 s["busy"].toBool(), int(s["tabs"].toInt())});
    if ((*v)["pending"].isArray())
        for (const json::Value &q : (*v)["pending"].toArray())
            st.pending.push_back({q["id"].toInt(), q["space"].toString(), q["action"].toString(), q["reason"].toString()});
    return st;
}

std::string hifiLine(const HifiStatus &st)
{
    if (!st.running)
        return "Not open";
    std::string line = std::to_string(st.tabs) + (st.tabs == 1 ? " tab" : " tabs");
    if (st.sleeping > 0)
        line += " · " + std::to_string(st.sleeping) + " asleep";
    if (st.memory > 0)
        line += " · " + std::to_string(st.memory) + " MB";
    return line;
}

std::string hifiSpaceName(const HifiStatus &st, const std::string &id)
{
    for (const HifiSpace &s : st.spaces)
        if (s.id == id)
            return s.name;
    return id;
}

class HifiPage : public Base
{
public:
    SizeF size(Island &) override
    {
        const HifiStatus &st = hifiStatus();
        if (!st.running)
            return {440, 150};
        const size_t rows = std::min<size_t>(st.spaces.size(), 4);
        return {440, 62 + 40.0 * double(rows) + (st.pending.empty() ? 0.0 : 104.0)};
    }
    std::string widgetIcon() const override { return "global-linear"; }
    bool animating(Island &) override { return true; }

protected:
    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        const HifiStatus &st = hifiStatus();
        header(p, s, "global-linear", tok::indigo, "Hi-Fi", st.running ? hifiLine(st) : std::string());
        if (!st.running) {
            text(p, "Hi-Fi is not open", {16, 58, s.width - 32, 18}, 13, 600, sec(0.5), Align::Center);
            const RectF open {(s.width - 120) / 2, 92, 120, 30};
            capsule(p, open, tok::indigo);
            text(p, "Open Hi-Fi", open, 12.5, 700, tok::white, Align::Center);
            hit(open, [&island] {
                runAsync({"hifi"});
                island.collapse();
            });
            return;
        }
        double y = 50;
        if (!st.pending.empty()) {
            const HifiPending &q = st.pending.front();
            const RectF card {12, y, s.width - 24, 96};
            p.fillRoundedRect(card, 14, tok::amber.withAlpha(0.14));
            const std::string more = st.pending.size() > 1 ? " · " + std::to_string(st.pending.size() - 1) + " more" : "";
            text(p, "NEEDS YOUR APPROVAL · " + hifiSpaceName(st, q.space) + more, {card.x + 12, y + 9, card.width - 24, 14}, 10.5,
                 700, tok::amber);
            text(p, q.action, {card.x + 12, y + 26, card.width - 24, 18}, 13, 700, tok::text);
            text(p, q.reason, {card.x + 12, y + 45, card.width - 24, 15}, 11.5, 500, sec(0.6));
            const double w = (card.width - 24 - 8) / 2;
            const RectF deny {card.x + 12, y + 64, w, 26}, approve {card.x + 20 + w, y + 64, w, 26};
            capsule(p, deny, tok::control);
            text(p, "Deny", deny, 12, 700, tok::text, Align::Center);
            capsule(p, approve, tok::amber);
            text(p, "Approve", approve, 12, 700, tok::black, Align::Center);
            const std::string id = std::to_string(q.id);
            hit(deny, [&island, id] { runAsync({"hifi-browser", "deny", id}, [&island](int, std::string) { hifiStatus(true); island.refresh(); }); });
            hit(approve,
                [&island, id] { runAsync({"hifi-browser", "approve", id}, [&island](int, std::string) { hifiStatus(true); island.refresh(); }); });
            y += 104;
        }
        for (size_t i = 0; i < st.spaces.size() && i < 4; ++i) {
            const HifiSpace &sp = st.spaces[i];
            bool waiting = false;
            for (const HifiPending &q : st.pending)
                waiting = waiting || q.space == sp.id;
            const Color tint = waiting ? tok::amber : sp.agent ? tok::indigo : tok::selectBlue;
            const RectF row {12, y, s.width - 24, 38};
            p.fillRoundedRect({16, y + 3, 32, 32}, 9, tint.withAlpha(0.18));
            icon(p, sp.agent ? "magic-stick-3-linear" : "global-linear", {23, y + 10, 18, 18}, tint);
            text(p, sp.name, {58, y + 2, s.width - 150, 18}, 13, 600, tok::text);
            const std::string tabs = std::to_string(sp.tabs) + (sp.tabs == 1 ? " tab" : " tabs");
            const std::string detail = waiting ? "Waiting for you" : sp.agent ? (sp.status.empty() ? "Agent · idle" : sp.status) : "Yours";
            text(p, detail, {58, y + 20, s.width - 150, 15}, 11.5, 500, waiting ? tok::amber : sec(0.55));
            text(p, tabs, {s.width - 96, y + 10, 62, 16}, 11.5, 600, sec(0.55), Align::Right, true);
            if (sp.busy) {
                const double pulse = 0.5 + 0.5 * std::sin(since(Clock::time_point()) * 5.0);
                p.fillEllipse({s.width - 28, y + 14, 8, 8}, tok::indigo.withAlpha(0.45 + 0.55 * pulse));
            }
            hit(row, [&island, id = sp.id] {
                runAsync({"hifi-browser", "watch", id});
                island.collapse();
            });
            y += 40;
        }
    }
};

std::unique_ptr<Page> makeWidgetPage(const std::string &name)
{
    if (name == "battery")
        return std::make_unique<BatteryPage>();
    if (name == "network")
        return std::make_unique<NetworkPage>();
    if (name == "timer")
        return std::make_unique<TimerPage>();
    if (name == "worldclock")
        return std::make_unique<WorldClockPage>();
    if (name == "reminders")
        return std::make_unique<RemindersPage>();
    if (name == "downloads")
        return std::make_unique<DownloadsPage>();
    if (name == "controls")
        return std::make_unique<ControlsPage>();
    if (name == "markets")
        return std::make_unique<MarketsPage>();
    if (name == "calculator")
        return std::make_unique<CalculatorPage>();
    if (name == "hifi")
        return std::make_unique<HifiPage>();
    return nullptr;
}

bool paintWidgetCard(const std::string &id, ui::Painter &p, const RectF &r, Island &island)
{
    if (id == "battery") {
        const Battery b = readBattery();
        small(p, r, b.status == "Charging" ? "battery-charge-linear" : "battery-full-linear", b.present ? batteryColor(b) : tok::green,
              b.present ? std::to_string(b.percent) + "%" : "Mains", batteryLine(b));
    } else if (id == "network") {
        poll(island);
        sampleNet();
        const Net &n = shared().net;
        const std::string &ssid = shared().polled.ssid;
        small(p, r, "wi-fi-router-minimalistic-linear", tok::tileBlue,
              n.iface.empty() ? "Offline" : n.wireless ? (ssid.empty() ? "Wi-Fi" : ssid) : "Wired",
              n.iface.empty() ? "No link with an address" : "↓ " + rate(n.down) + "  ↑ " + rate(n.up));
    } else if (id == "timer") {
        const Countdown &c = shared().countdown;
        const Stopwatch &w = shared().stopwatch;
        if (w.running && !c.running)
            small(p, r, "stopwatch-linear", tok::tileBlue, clockText(w.elapsed()), "Stopwatch running");
        else
            small(p, r, "alarm-linear", tok::amber, clockText(c.remaining()),
                  c.running ? "Timer running" : c.paused ? "Timer paused" : "Click to set a timer");
    } else if (id == "worldclock") {
        icon(p, "global-linear", {r.x + 8, r.y + 8, 18, 18}, tok::teal);
        const auto zones = worldZones();
        double y = r.y + 34;
        if (zones.empty())
            text(p, "No cities chosen", {r.x + 8, y, r.width - 16, 16}, 12.5, 600, sec(0.6));
        for (size_t i = 0; i < zones.size() && i < 3; ++i) {
            const ZoneTime z = zoneTime(zones[i]);
            text(p, cityName(zones[i]), {r.x + 8, y, r.width - 80, 18}, 13, 600, sec(0.8));
            text(p, z.ok ? two(z.hour) + ":" + two(z.minute) : "—", {r.right() - 72, y, 64, 18}, 14, 700, tok::text, Align::Right, true);
            y += 28;
        }
    } else if (id == "reminders") {
        icon(p, "checklist-minimalistic-linear", {r.x + 8, r.y + 8, 18, 18}, tok::orange);
        text(p, "Reminders", {r.x + 32, r.y + 9, r.width - 40, 16}, 12.5, 700, tok::text);
        double y = r.y + 36;
        int shown = 0;
        for (const Reminder &rem : reminders()) {
            if (rem.done || shown == 3)
                continue;
            p.strokeRoundedRect({r.x + 9, y + 2, 13, 13}, 6.5, sec(0.45));
            text(p, rem.text, {r.x + 30, y, r.width - 38, 17}, 12.5, 500, sec(0.85));
            y += 26;
            ++shown;
        }
        if (shown == 0)
            text(p, "Nothing to do", {r.x + 8, y, r.width - 16, 16}, 12.5, 600, sec(0.5));
    } else if (id == "downloads") {
        icon(p, "download-minimalistic-linear", {r.x + 8, r.y + 8, 18, 18}, tok::selectBlue);
        text(p, "Downloads", {r.x + 32, r.y + 9, r.width - 40, 16}, 12.5, 700, tok::text);
        const auto &list = downloads();
        double y = r.y + 36;
        if (list.empty())
            text(p, "No files yet", {r.x + 8, y, r.width - 16, 16}, 12.5, 600, sec(0.5));
        for (size_t i = 0; i < list.size() && i < 3; ++i) {
            text(p, list[i].name, {r.x + 8, y, r.width - 84, 17}, 12.5, 500, sec(0.85));
            text(p, list[i].partial ? "…" : ago(list[i].age), {r.right() - 76, y, 68, 17}, 11, 500, sec(0.5), Align::Right, true);
            y += 26;
        }
    } else if (id == "controls") {
        poll(island);
        const Polled &pl = shared().polled;
        const bool states[] = {ui::Theme::current().darkMode, pl.dnd == 1, pl.wifiRadio == "enabled", pl.btPower == "yes"};
        static const char *glyphs[] = {"moon-linear", "bell-off-linear", "wi-fi-router-minimalistic-linear", "bluetooth-linear"};
        const Color tints[] = {tok::indigo, tok::purple, tok::tileBlue, tok::selectBlue};
        const double d = std::min(46.0, (r.width - 16 - 3 * 8) / 4);
        for (int i = 0; i < 4; ++i)
            roundIcon(p, {r.x + 8 + i * (d + 8), r.y + 30, d, d}, glyphs[i], states[i] ? tints[i] : tok::control, tok::white, d * 0.42);
        text(p, "Controls", {r.x + 8, r.y + 8, r.width - 16, 16}, 12.5, 700, tok::text);
        text(p, "Click for all switches", {r.x + 8, r.y + 86, r.width - 16, 16}, 11.5, 500, sec(0.55));
    } else if (id == "markets") {
        refreshQuotes(island);
        icon(p, "graph-up-linear", {r.x + 8, r.y + 8, 18, 18}, tok::green);
        double y = r.y + 34;
        const auto ids = marketIds();
        for (size_t i = 0; i < ids.size() && i < 3; ++i) {
            const Quote *q = quoteOf(ids[i]);
            text(p, coin(ids[i])->symbol, {r.x + 8, y, 60, 18}, 13, 700, tok::text);
            if (q) {
                text(p, money(q->price), {r.x + 60, y, r.width - 140, 18}, 13, 600, sec(0.85), Align::Right, true);
                text(p, percent(q->change), {r.right() - 76, y, 68, 18}, 12, 700, q->change >= 0 ? tok::green : tok::red, Align::Right,
                     true);
            } else {
                text(p, i == 0 ? marketsNote() : "—", {r.x + 60, y, r.width - 68, 18}, 11.5, 500, sec(0.5), Align::Right);
            }
            y += 28;
        }
    } else if (id == "calculator") {
        small(p, r, "calculator-linear", tok::orange, "Calculator", "Maths and unit conversions");
    } else if (id == "hifi") {
        const HifiStatus &st = hifiStatus();
        const bool waiting = !st.pending.empty();
        std::string line = hifiLine(st);
        if (waiting)
            line = st.pending.front().action;
        else if (st.agents > 0)
            line += " · " + std::to_string(st.agents) + (st.agents == 1 ? " agent" : " agents");
        small(p, r, "global-linear", waiting ? tok::amber : tok::indigo, waiting ? "Approve?" : "Hi-Fi", line);
    } else {
        return false;
    }
    return true;
}

bool widgetCardAnimates(const std::string &id)
{
    return id == "timer" || id == "network" || id == "worldclock" || id == "hifi";
}

// An agent in Hi-Fi that waits for approval, or is at work, shows in the idle notch.
void tickHifi(Island &island)
{
    static std::string shown;
    const HifiStatus &st = hifiStatus();
    std::string now;
    Island::Activity a {"hifi", "", "Hi-Fi", 0x797BF9u};
    if (!st.pending.empty()) {
        a.label = "Approve?";
        a.color = 0xFF9F0Au;
        now = "p" + std::to_string(st.pending.front().id);
    } else {
        for (const HifiSpace &sp : st.spaces)
            if (sp.busy) {
                a.label = sp.name;
                now = "b" + sp.id;
                break;
            }
    }
    if (now == shown)
        return;
    shown = now;
    if (now.empty())
        island.clearActivity("hifi");
    else
        island.setActivity(a);
}

void tickWidgets(Island &island)
{
    tickHifi(island);
    Countdown &c = shared().countdown;
    if (!c.running)
        return;
    const double left = c.remaining();
    Island::Activity a {"countdown", clockText(left), "Timer", 0xFF9F0Au};
    a.progress = c.seconds > 0 ? left / c.seconds : 0;
    island.setActivity(a);
    if (left > 0)
        return;
    c.running = c.paused = false;
    island.clearActivity("countdown");
    std::error_code ec;
    if (fs::exists("/usr/share/sounds/freedesktop/stereo/complete.oga", ec))
        runAsync({"pw-play", "/usr/share/sounds/freedesktop/stereo/complete.oga"});
    island.toast("Timer done", clockText(c.seconds), "alarm-linear");
    runAsync({"notify-send", "-a", "Timer", "-i", "alarm-symbolic", "Timer done", clockText(c.seconds) + " have passed."});
}

} // namespace cutefish::shell::island
