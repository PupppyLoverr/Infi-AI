// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// The data behind the notch's newer widgets, with no drawing in it so the tests can run it:
// the calculator and unit converter, timers, the stopwatch and alarms, world clocks, reminders,
// network and battery readings, downloads, and the home dashboard's layout.

#ifndef CUTEFISH_SHELL_ISLAND_ISLAND_WIDGET_DATA_H_
#define CUTEFISH_SHELL_ISLAND_ISLAND_WIDGET_DATA_H_

#include <cstdint>
#include <ctime>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cutefish::shell::island {

// ---- Calculator and units ------------------------------------------------------------------

// + - * / ^ % (remainder), parentheses, unary minus, × ÷ −, constants pi and e, and the
// functions sqrt cbrt abs round floor ceil exp ln log log2 sin cos tan asin acos atan (radians).
// Implicit products such as 2pi or 3(4+1) are understood. nullopt with the reason in *error.
std::optional<double> evaluate(std::string_view expr, std::string *error = nullptr);
// Up to 10 significant digits, no trailing zeros, "−" for negatives; scientific past 1e12.
std::string formatNumber(double v);

struct Unit {
    std::string id;       // "km"
    std::string name;     // "Kilometres"
    std::string category; // "Length"
    double factor = 1;    // to the category's base unit (temperature is special-cased)
    double offset = 0;
};
const std::vector<Unit> &units();
const std::vector<std::string> &unitCategories();
const Unit *findUnit(std::string_view idOrAlias);
std::optional<double> convertValue(double value, const Unit &from, const Unit &to);
// "12 km to mi", "70 f in c", "5GB in MiB": the answer as "7.45645 mi", or nullopt.
std::optional<std::string> convertQuery(std::string_view query);

// ---- Timers, stopwatch, alarms -------------------------------------------------------------

struct ClockTimer {
    int64_t id = 0;
    std::string label;
    int duration = 0;   // seconds
    time_t endsAt = 0;  // wall clock while running, 0 while paused
    int remaining = 0;  // seconds left while paused
    bool fired = false; // rang and not yet dismissed
};
struct Alarm {
    int64_t id = 0;
    int hour = 7, minute = 0;
    int days = 0; // bit 0 Sunday … bit 6 Saturday; 0 rings once
    std::string label;
    bool enabled = true;
    std::string lastFired; // "2026-12-06 07:00" so it rings once a minute at most
};
struct Stopwatch {
    bool running = false;
    int64_t startedMs = 0; // wall clock ms when (re)started
    int64_t accumulatedMs = 0;
    std::vector<int64_t> laps; // lap times in ms, newest last
    int64_t elapsedMs(int64_t nowMs) const { return accumulatedMs + (running ? nowMs - startedMs : 0); }
};
struct ClockState {
    std::vector<ClockTimer> timers;
    std::vector<Alarm> alarms;
    Stopwatch stopwatch;
};
std::string serializeClock(const ClockState &state);
ClockState parseClock(std::string_view text);
int timerRemaining(const ClockTimer &t, time_t now);
// When the alarm next rings after `now` (local time), or 0 when off.
time_t nextAlarm(const Alarm &a, time_t now);
// Whether it rings in the minute of `now` and has not rung in that minute yet.
bool alarmDue(const Alarm &a, time_t now);
std::string minuteKey(time_t t);
// "Mon Wed Fri", "Weekdays", "Every day", "Once".
std::string alarmDays(int days);
// "1:05:09" or "05:09.42" for a stopwatch.
std::string stopwatchText(int64_t ms);

// ---- World clock ---------------------------------------------------------------------------

struct ZoneTime {
    bool valid = false;
    int offsetMinutes = 0; // from UTC
    int hour = 0, minute = 0;
    int dayDiff = 0;       // the zone's date minus the local date: -1, 0, 1
    std::string abbrev;    // "AEDT"
};
ZoneTime zoneTime(const std::string &tz, time_t now);
// The city of a zone ("America/New_York" -> "New York").
std::string zoneCity(const std::string &tz);
// Zones a user can pick from.
const std::vector<std::string> &commonZones();
// "+5h", "−3:30h", "Same time".
std::string offsetText(int minutesFromLocal);

// ---- Reminders -----------------------------------------------------------------------------

struct Reminder {
    int64_t id = 0;
    std::string text;
    time_t due = 0; // 0: no time
    bool done = false;
    bool notified = false;
};
std::string serializeReminders(const std::vector<Reminder> &list);
std::vector<Reminder> parseReminders(std::string_view text);
// "Call Sam at 5pm", "stretch in 20 min", "pay rent tomorrow at 9": the text without the time
// and when it is due (0 when the text names no time).
void parseReminderText(const std::string &input, time_t now, std::string &title, time_t &due);

// ---- Network -------------------------------------------------------------------------------

struct WifiNetwork {
    bool active = false;
    std::string ssid;
    int signal = 0; // 0..100
    std::string security;
};
// `nmcli -t -f ACTIVE,SSID,SIGNAL,SECURITY device wifi list` (colons in names come as \:).
std::vector<WifiNetwork> parseNmcliWifi(std::string_view out);
std::vector<std::string> splitNmcli(std::string_view line);
struct NetDevice {
    std::string device, type, state, connection;
};
// `nmcli -t -f DEVICE,TYPE,STATE,CONNECTION device`.
std::vector<NetDevice> parseNmcliDevices(std::string_view out);
// /proc/net/dev: received and sent bytes summed over every interface but lo.
struct NetCounters {
    uint64_t rx = 0, tx = 0;
    bool valid = false;
};
NetCounters parseProcNetDev(std::string_view text);
// "12.4 Mb/s", "820 kb/s" from bytes per second.
std::string bitRate(double bytesPerSecond);

// ---- Battery and devices -------------------------------------------------------------------

struct PowerDevice {
    std::string path, model, vendor, kind; // kind: battery, mouse, keyboard, headset, phone, gaming-input, ups, other
    double percent = -1;
    std::string state; // charging, discharging, fully-charged, pending-charge, unknown
    bool powerSupply = false;
    std::string timeLeft; // "2.3 hours"
};
// `upower --dump`: every device with a percentage (the line power and DisplayDevice left out).
std::vector<PowerDevice> parseUpowerDump(std::string_view out);

// ---- Downloads -----------------------------------------------------------------------------

struct DownloadEntry {
    int64_t id = 0;
    std::string state; // running, done, failed
    int64_t bytes = 0, total = 0;
    std::string path, url;
};
// Hi-Fi's downloads.tsv (start, state, bytes, total, path, URL), newest first.
std::vector<DownloadEntry> parseDownloadsTsv(std::string_view text);

// ---- Home dashboard ------------------------------------------------------------------------

// A dashboard row is four units wide: a small widget takes one, a medium one two.
struct DashSlot {
    std::string id;
    bool medium = false;
};
constexpr int kDashUnits = 4;
std::vector<DashSlot> parseDashboard(std::string_view value);
std::string serializeDashboard(const std::vector<DashSlot> &slots);
int dashUnits(const std::vector<DashSlot> &slots);
// Each returns false and changes nothing when the row would not fit or the index is wrong.
bool dashAdd(std::vector<DashSlot> &slots, const std::string &id, bool medium);
bool dashRemove(std::vector<DashSlot> &slots, size_t index);
bool dashMove(std::vector<DashSlot> &slots, size_t index, int by);
bool dashResize(std::vector<DashSlot> &slots, size_t index, bool medium);

} // namespace cutefish::shell::island

#endif
