// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// The notch's newer widgets and its theme: the calculator and units, timers and alarms, world
// clocks, reminders, network and battery parsing, downloads, the dashboard layout and presets.

#include <gtest/gtest.h>

#include <cmath>
#include <ctime>

#include "shell/island/island_theme.h"
#include "shell/island/island_widget_data.h"

using namespace cutefish::shell::island;
namespace ui = cutefish::ui;

TEST(IslandCalculator, Precedence)
{
    EXPECT_DOUBLE_EQ(*evaluate("1 + 2 * 3"), 7);
    EXPECT_DOUBLE_EQ(*evaluate("(1 + 2) * 3"), 9);
    EXPECT_DOUBLE_EQ(*evaluate("2 ^ 3 ^ 2"), 512);
    EXPECT_DOUBLE_EQ(*evaluate("-2 ^ 2"), -4);
    EXPECT_DOUBLE_EQ(*evaluate("10 % 4"), 2);
    EXPECT_DOUBLE_EQ(*evaluate("12 × 3 ÷ 4 − 1"), 8);
    EXPECT_DOUBLE_EQ(*evaluate("1,000 + 1"), 1001);
    EXPECT_DOUBLE_EQ(*evaluate("1.5e3"), 1500);
}

TEST(IslandCalculator, FunctionsAndImplicitProducts)
{
    EXPECT_NEAR(*evaluate("2pi"), 2 * M_PI, 1e-12);
    EXPECT_DOUBLE_EQ(*evaluate("3(4+1)"), 15);
    EXPECT_DOUBLE_EQ(*evaluate("sqrt(16) + abs(-2)"), 6);
    EXPECT_NEAR(*evaluate("sin(pi/2)"), 1, 1e-12);
    EXPECT_DOUBLE_EQ(*evaluate("log(1000)"), 3);
    EXPECT_DOUBLE_EQ(*evaluate("√9"), 3);
}

TEST(IslandCalculator, Errors)
{
    std::string why;
    EXPECT_FALSE(evaluate("1 / 0", &why));
    EXPECT_EQ(why, "Division by zero");
    EXPECT_FALSE(evaluate("(1 + 2", &why));
    EXPECT_EQ(why, "Missing )");
    EXPECT_FALSE(evaluate("2 +", &why));
    EXPECT_FALSE(evaluate("hello(2)", &why));
    EXPECT_EQ(why, "Unknown function hello");
    EXPECT_FALSE(evaluate("", &why));
}

TEST(IslandCalculator, Formatting)
{
    EXPECT_EQ(formatNumber(7), "7");
    EXPECT_EQ(formatNumber(0.1 + 0.2), "0.3");
    EXPECT_EQ(formatNumber(-2.5), "−2.5");
    EXPECT_EQ(formatNumber(1.0 / 3), "0.3333333333");
    EXPECT_EQ(formatNumber(2e15), "2e+15");
}

TEST(IslandUnits, Conversions)
{
    EXPECT_EQ(*convertQuery("12 km to mi"), "7.456454307 mi");
    EXPECT_EQ(*convertQuery("100 c in f"), "212 f");
    EXPECT_EQ(*convertQuery("32 F to C"), "0 c");
    EXPECT_EQ(*convertQuery("1 GiB in MB"), "1073.741824 mb");
    EXPECT_EQ(*convertQuery("2 hours in min"), "120 min");
    EXPECT_EQ(*convertQuery("1 acre in m2"), "4046.856422 m2");
    EXPECT_FALSE(convertQuery("12 km to kg")); // different kinds
    EXPECT_FALSE(convertQuery("12 parsecs to km"));
    EXPECT_FALSE(convertQuery("just words"));
    const Unit *km = findUnit("kilometres"), *mi = findUnit("Miles");
    ASSERT_TRUE(km && mi);
    EXPECT_NEAR(*convertValue(1, *mi, *km), 1.609344, 1e-9);
    for (const auto &c : unitCategories()) {
        int n = 0;
        for (const auto &u : units())
            n += u.category == c;
        EXPECT_GE(n, 3) << c;
    }
}

TEST(IslandClock, RoundTripAndTimers)
{
    ClockState st;
    st.timers.push_back({1, "Tea", 180, 1000, 0, false});
    st.timers.push_back({2, "Pasta\tlong", 600, 0, 420, true});
    st.alarms.push_back({3, 6, 45, 0x3E, "Wake", true, "2026-12-01 06:45"});
    st.stopwatch = {true, 5000, 1200, {300, 900}};
    const ClockState back = parseClock(serializeClock(st));
    ASSERT_EQ(back.timers.size(), 2u);
    EXPECT_EQ(back.timers[1].label, "Pasta long");
    EXPECT_EQ(back.timers[1].remaining, 420);
    EXPECT_TRUE(back.timers[1].fired);
    ASSERT_EQ(back.alarms.size(), 1u);
    EXPECT_EQ(back.alarms[0].days, 0x3E);
    EXPECT_EQ(back.alarms[0].lastFired, "2026-12-01 06:45");
    EXPECT_EQ(back.stopwatch.laps.size(), 2u);
    EXPECT_EQ(back.stopwatch.elapsedMs(6000), 2200);
    EXPECT_EQ(timerRemaining(back.timers[0], 900), 100);
    EXPECT_EQ(timerRemaining(back.timers[0], 2000), 0);
    EXPECT_EQ(timerRemaining(back.timers[1], 2000), 420);
}

TEST(IslandClock, Alarms)
{
    setenv("TZ", "UTC", 1);
    tzset();
    // Sunday 6 December 2026, 06:44:30 UTC.
    std::tm tm {};
    tm.tm_year = 126;
    tm.tm_mon = 11;
    tm.tm_mday = 6;
    tm.tm_hour = 6;
    tm.tm_min = 44;
    tm.tm_sec = 30;
    const time_t now = timegm(&tm);
    Alarm weekdays {1, 6, 45, 0x3E, "", true, ""};
    // Sunday: the next weekday ring is Monday 06:45.
    EXPECT_EQ(nextAlarm(weekdays, now), now + 30 + 86400);
    Alarm once {2, 6, 45, 0, "", true, ""};
    EXPECT_EQ(nextAlarm(once, now), now + 30);
    EXPECT_FALSE(alarmDue(once, now));
    EXPECT_TRUE(alarmDue(once, now + 40));
    once.lastFired = minuteKey(now + 40);
    EXPECT_FALSE(alarmDue(once, now + 50));
    EXPECT_FALSE(alarmDue(weekdays, now + 40)); // not on Sundays
    once.enabled = false;
    EXPECT_EQ(nextAlarm(once, now), 0);
    EXPECT_EQ(alarmDays(0x3E), "Weekdays");
    EXPECT_EQ(alarmDays(0x7F), "Every day");
    EXPECT_EQ(alarmDays((1 << 1) | (1 << 3) | (1 << 5)), "Mon Wed Fri");
    EXPECT_EQ(stopwatchText(65430), "01:05.43");
    EXPECT_EQ(stopwatchText(3723000), "1:02:03");
}

TEST(IslandWorldClock, Zones)
{
    setenv("TZ", "UTC", 1);
    tzset();
    std::tm tm {};
    tm.tm_year = 126;
    tm.tm_mon = 11;
    tm.tm_mday = 6;
    tm.tm_hour = 20;
    const time_t now = timegm(&tm);
    const ZoneTime tokyo = zoneTime("Asia/Tokyo", now);
    ASSERT_TRUE(tokyo.valid);
    EXPECT_EQ(tokyo.offsetMinutes, 540);
    EXPECT_EQ(tokyo.hour, 5);
    EXPECT_EQ(tokyo.dayDiff, 1);
    const ZoneTime melb = zoneTime("Australia/Melbourne", now); // summer: AEDT
    ASSERT_TRUE(melb.valid);
    EXPECT_EQ(melb.offsetMinutes, 660);
    EXPECT_EQ(melb.abbrev, "AEDT");
    const ZoneTime ny = zoneTime("America/New_York", now);
    EXPECT_EQ(ny.offsetMinutes, -300);
    EXPECT_EQ(ny.dayDiff, 0);
    EXPECT_FALSE(zoneTime("Nowhere/Atlantis", now).valid);
    EXPECT_EQ(zoneCity("America/New_York"), "New York");
    EXPECT_EQ(offsetText(330), "+5:30h");
    EXPECT_EQ(offsetText(-180), "−3h");
    EXPECT_EQ(offsetText(0), "Same time");
    for (const auto &z : commonZones())
        EXPECT_TRUE(zoneTime(z, now).valid) << z;
}

TEST(IslandReminders, ParseText)
{
    setenv("TZ", "UTC", 1);
    tzset();
    std::tm tm {};
    tm.tm_year = 126;
    tm.tm_mon = 11;
    tm.tm_mday = 6;
    tm.tm_hour = 14;
    const time_t now = timegm(&tm);
    std::string title;
    time_t due = 0;
    parseReminderText("Call Sam at 5pm", now, title, due);
    EXPECT_EQ(title, "Call Sam");
    EXPECT_EQ(due, now + 3 * 3600);
    parseReminderText("stretch in 20 min", now, title, due);
    EXPECT_EQ(title, "stretch");
    EXPECT_EQ(due, now + 1200);
    parseReminderText("remind me to pay rent tomorrow at 9:30", now, title, due);
    EXPECT_EQ(title, "pay rent");
    EXPECT_EQ(due, now + 86400 - 14 * 3600 + 9 * 3600 + 1800);
    parseReminderText("water plants at 9", now, title, due); // 09:00 has gone: tomorrow
    EXPECT_EQ(due, now + 86400 - 5 * 3600);
    parseReminderText("buy milk", now, title, due);
    EXPECT_EQ(title, "buy milk");
    EXPECT_EQ(due, 0);
    std::vector<Reminder> list = {{1, "buy milk", 0, false, false}, {2, "tab\there", now, true, true}};
    const auto back = parseReminders(serializeReminders(list));
    ASSERT_EQ(back.size(), 2u);
    EXPECT_EQ(back[1].text, "tab here");
    EXPECT_TRUE(back[1].done);
    EXPECT_EQ(back[1].due, now);
}

TEST(IslandNetwork, Parsers)
{
    const auto nets = parseNmcliWifi("no:Cafe:40:WPA2\nyes:Home\\:5G:78:WPA2\nno:Cafe:62:WPA2\nno::30:\n");
    ASSERT_EQ(nets.size(), 2u);
    EXPECT_TRUE(nets[0].active);
    EXPECT_EQ(nets[0].ssid, "Home:5G");
    EXPECT_EQ(nets[1].signal, 62);
    const auto devs = parseNmcliDevices("wlp2s0:wifi:connected:Home\nlo:loopback:connected (externally):lo\n");
    ASSERT_EQ(devs.size(), 2u);
    EXPECT_EQ(devs[0].connection, "Home");
    const auto c = parseProcNetDev(
            "Inter-|   Receive |  Transmit\n face |bytes    packets errs drop fifo frame compressed multicast|bytes ...\n"
            "    lo: 999 1 0 0 0 0 0 0 999 1 0 0 0 0 0 0\n"
            "wlp2s0: 1000 10 0 0 0 0 0 0 500 5 0 0 0 0 0 0\n"
            "  eth0: 24 1 0 0 0 0 0 0 6 1 0 0 0 0 0 0\n");
    EXPECT_TRUE(c.valid);
    EXPECT_EQ(c.rx, 1024u);
    EXPECT_EQ(c.tx, 506u);
    EXPECT_EQ(bitRate(1.55e6), "12.4 Mb/s");
    EXPECT_EQ(bitRate(100), "800 b/s");
}

TEST(IslandBattery, UpowerDump)
{
    const char *dump = R"(Device: /org/freedesktop/UPower/devices/line_power_AC
  native-path:          AC
  power supply:         yes
  line-power
    online:              yes

Device: /org/freedesktop/UPower/devices/battery_BAT0
  native-path:          BAT0
  vendor:               Example
  model:                Laptop Pack
  power supply:         yes
  battery
    present:             yes
    state:               discharging
    time to empty:       3.1 hours
    percentage:          64%

Device: /org/freedesktop/UPower/devices/mouse_dev_AA
  model:                Trackball
  power supply:         no
  mouse
    percentage:          20%
    state:               discharging

Device: /org/freedesktop/UPower/devices/DisplayDevice
  power supply:         yes
  battery
    percentage:          64%

Daemon:
  daemon-version:  1.90.2
)";
    const auto list = parseUpowerDump(dump);
    ASSERT_EQ(list.size(), 2u);
    EXPECT_EQ(list[0].model, "Laptop Pack");
    EXPECT_EQ(list[0].kind, "battery");
    EXPECT_DOUBLE_EQ(list[0].percent, 64);
    EXPECT_EQ(list[0].timeLeft, "3.1 hours");
    EXPECT_EQ(list[1].kind, "mouse");
    EXPECT_FALSE(list[1].powerSupply);
}

TEST(IslandDownloads, Tsv)
{
    const auto list = parseDownloadsTsv("100\tdone\t10\t10\t/home/u/Downloads/a.pdf\thttps://x/a.pdf\n"
                                        "200\trunning\t5\t20\t/home/u/Downloads/b.iso\thttps://x/b.iso\n"
                                        "bad line\n");
    ASSERT_EQ(list.size(), 2u);
    EXPECT_EQ(list[0].id, 200);
    EXPECT_EQ(list[0].state, "running");
    EXPECT_EQ(list[1].url, "https://x/a.pdf");
}

TEST(IslandDashboard, Layout)
{
    auto d = parseDashboard("media:m, calendar, weather, notes");
    ASSERT_EQ(d.size(), 3u); // notes does not fit in four units
    EXPECT_TRUE(d[0].medium);
    EXPECT_EQ(dashUnits(d), 4);
    EXPECT_FALSE(dashAdd(d, "notes", false));
    EXPECT_FALSE(dashResize(d, 1, true));
    EXPECT_TRUE(dashRemove(d, 2));
    EXPECT_TRUE(dashAdd(d, "notes", false));
    EXPECT_FALSE(dashAdd(d, "media", false)); // once only
    EXPECT_TRUE(dashMove(d, 2, -2));
    EXPECT_EQ(serializeDashboard(d), "notes,media:m,calendar");
    EXPECT_FALSE(dashMove(d, 0, -1));
    EXPECT_TRUE(dashResize(d, 1, false));
    EXPECT_TRUE(dashResize(d, 2, true));
    EXPECT_EQ(serializeDashboard(d), "notes,media,calendar:m");
    EXPECT_EQ(parseDashboard("media,media,calendar").size(), 2u);
    std::vector<DashSlot> one = {{"media", false}};
    EXPECT_FALSE(dashRemove(one, 0)); // never empty
}

TEST(IslandTheme, Presets)
{
    ThemeInputs in;
    in.preset = "midnight";
    Theme t = resolveTheme(in);
    EXPECT_FALSE(t.light);
    EXPECT_EQ(t.body.r, 0);
    EXPECT_EQ(t.material, "black");

    in.preset = "light";
    t = resolveTheme(in);
    EXPECT_TRUE(t.light);
    EXPECT_GT(luminance(t.body), 0.8);
    EXPECT_LT(luminance(t.text), 0.05);

    in.preset = "graphite";
    t = resolveTheme(in);
    EXPECT_EQ(t.body.r, 0x2C);

    in.preset = "accent";
    in.accent = "green";
    t = resolveTheme(in);
    EXPECT_GT(t.body.g, t.body.r); // tinted towards green
    EXPECT_EQ(t.accent.g, 0xD1);

    in.preset = "glass";
    in.material = "acrylic";
    t = resolveTheme(in);
    EXPECT_EQ(t.material, "acrylic");
    EXPECT_LT(t.body.a, 255);

    // Auto: a bright wallpaper gives the light look and its vivid colour as the accent.
    in = ThemeInputs {};
    in.preset = "auto";
    in.wallpaperKnown = true;
    in.wallA = ui::Color::rgb(0xC8D8E8);
    in.wallB = ui::Color::rgb(0xF0F0F0);
    in.wallC = ui::Color::rgb(0xFFB020);
    t = resolveTheme(in);
    EXPECT_TRUE(t.light);
    EXPECT_EQ(t.accent.r, 0xFF);
    in.wallA = ui::Color::rgb(0x101820);
    in.wallB = ui::Color::rgb(0x203040);
    in.wallC = ui::Color::rgb(0x3060C0);
    t = resolveTheme(in);
    EXPECT_FALSE(t.light);

    // Old configs: no Theme key, the material chooses.
    in = ThemeInputs {};
    in.material = "glass";
    EXPECT_EQ(resolveTheme(in).preset, "glass");

    in = ThemeInputs {};
    in.roundness = "square";
    in.size = "large";
    in.speed = "off";
    in.idle = "hardware";
    in.tabs = "off";
    in.tabLabels = "always";
    t = resolveTheme(in);
    EXPECT_DOUBLE_EQ(t.roundness, 0.35);
    EXPECT_DOUBLE_EQ(t.scale, 1.12);
    EXPECT_DOUBLE_EQ(t.speed, 0);
    EXPECT_EQ(t.idle, "notch");
    EXPECT_FALSE(t.tabs);
    EXPECT_EQ(t.tabLabels, "always");
    EXPECT_TRUE(parseAccent("#FF8800").has_value());
    EXPECT_FALSE(parseAccent("#GG0000").has_value());
}
