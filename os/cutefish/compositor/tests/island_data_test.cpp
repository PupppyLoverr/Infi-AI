// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// The notch's pure parsers (master plan §10): lyrics, calendar, quick add,
// weather, AirPods adverts, AI usage reports and PipeWire dumps.

#include <gtest/gtest.h>

#include "shell/island/island_data.h"
#include "shell/dock/taskbar/taskbar.h"

using namespace cutefish::shell::island;

TEST(IslandData, LrcLineAndWordTags)
{
    const auto lines = parseLrc("[ar:Studio One]\n[00:01.00]<00:01.00>Harbour <00:01.50>lights\n[00:04.25]Second line\n");
    ASSERT_EQ(lines.size(), 2u);
    EXPECT_EQ(lines[0].atMs, 1000);
    EXPECT_EQ(lines[0].text, "Harbour lights");
    ASSERT_EQ(lines[0].words.size(), 2u);
    EXPECT_EQ(lines[0].words[1].atMs, 1500);
    EXPECT_EQ(lines[1].atMs, 4250);
    EXPECT_EQ(currentLyricLine(lines, 500), -1);
    EXPECT_EQ(currentLyricLine(lines, 2000), 0);
    EXPECT_EQ(currentLyricLine(lines, 5000), 1);
    const double p = lyricLineProgress(lines, 0, 1500, 10000);
    EXPECT_GT(p, 0.0);
    EXPECT_LT(p, 1.0);
    EXPECT_GE(lyricSungBytes(lines[0], 1.0), lines[0].text.size());
}

TEST(IslandData, PlainLyricsAreSpread)
{
    const auto lines = spacePlainLyrics("one\ntwo\nthree\n", 30000);
    ASSERT_EQ(lines.size(), 3u);
    EXPECT_LT(lines[0].atMs, lines[1].atMs);
    EXPECT_LT(lines[1].atMs, lines[2].atMs);
}

TEST(IslandData, IcsWeeklyRule)
{
    std::tm tm {};
    tm.tm_year = 2026 - 1900;
    tm.tm_mon = 11;
    tm.tm_mday = 1;
    tm.tm_hour = 0;
    tm.tm_isdst = -1;
    const time_t from = mktime(&tm);
    const std::string ics = "BEGIN:VCALENDAR\r\nBEGIN:VEVENT\r\nUID:a\r\nSUMMARY:Standup\r\nDTSTART:20261201T093000\r\n"
                            "DTEND:20261201T094500\r\nRRULE:FREQ=WEEKLY;COUNT=3\r\nEND:VEVENT\r\nEND:VCALENDAR\r\n";
    const auto events = parseIcs(ics, from, from + 40 * 86400);
    ASSERT_EQ(events.size(), 3u);
    EXPECT_EQ(events[0].title, "Standup");
    EXPECT_EQ(events[1].start - events[0].start, 7 * 86400);
    EXPECT_EQ(events[0].end - events[0].start, 15 * 60);
}

TEST(IslandData, IcsRoundTrip)
{
    const time_t start = 1796000000, end = start + 1800;
    const auto events = parseIcs(writeIcs("uid-1", "Lunch, with Sam", start, end), start - 10, end + 10);
    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].title, "Lunch, with Sam");
    EXPECT_EQ(events[0].start, start);
    EXPECT_EQ(events[0].end, end);
}

TEST(IslandData, QuickAdd)
{
    std::string title;
    time_t start = 0, end = 0;
    const time_t day = time(nullptr);
    ASSERT_TRUE(parseQuickAdd("Lunch 12:30-13:30", day, title, start, end));
    EXPECT_EQ(title, "Lunch");
    EXPECT_EQ(end - start, 3600);
    std::tm tm {};
    localtime_r(&start, &tm);
    EXPECT_EQ(tm.tm_hour, 12);
    EXPECT_EQ(tm.tm_min, 30);
    ASSERT_TRUE(parseQuickAdd("Gym 7-8", day, title, start, end));
    EXPECT_EQ(title, "Gym");
    EXPECT_FALSE(parseQuickAdd("No time here", day, title, start, end));
}

TEST(IslandData, IsoWeek)
{
    std::tm tm {};
    tm.tm_year = 2026 - 1900;
    tm.tm_mon = 0;
    tm.tm_mday = 1;
    tm.tm_hour = 12;
    tm.tm_isdst = -1;
    mktime(&tm);
    EXPECT_EQ(isoWeek(tm), 1);
}

TEST(IslandData, Weather)
{
    const auto w = parseWeather(R"({"place":"Melbourne","current":{"temperature_2m":21.4,"weather_code":1,"is_day":1},
        "daily":{"temperature_2m_max":[25.0],"temperature_2m_min":[14.0]},
        "hourly":{"time":["2026-12-03T19:00","2026-12-03T20:00"],"temperature_2m":[20,18],"weather_code":[2,3],"is_day":[1,0]}})");
    ASSERT_TRUE(w.present);
    EXPECT_NEAR(w.temperature, 21.4, 0.01);
    EXPECT_EQ(w.place, "Melbourne");
    EXPECT_NEAR(w.high, 25, 0.01);
    EXPECT_EQ(w.hours.size(), 2u);
    EXPECT_FALSE(weatherCondition(61).empty());
    EXPECT_EQ(weatherSky(61, true), WeatherSky::Rain);
    EXPECT_EQ(weatherSky(0, false), WeatherSky::Night);
}

TEST(IslandData, AirPodsAdvert)
{
    // AirPods Pro 2: left 80 %, right 70 %, case 50 % charging, lid open.
    std::vector<uint8_t> d = {0x07, 0x19, 0x01, 0x14, 0x20, 0x02, 0x78, 0x45, 0x00};
    const auto b = parseAirPodsAdvert(d);
    ASSERT_TRUE(b.valid);
    EXPECT_EQ(b.modelName, "AirPods Pro 2");
    EXPECT_EQ(b.left, 80);
    EXPECT_EQ(b.right, 70);
    EXPECT_EQ(b.box, 50);
    EXPECT_TRUE(b.boxCharging);
    EXPECT_TRUE(b.lidOpen);
    EXPECT_FALSE(parseAirPodsAdvert({0x10, 0x05}).valid);
}

TEST(IslandData, AiUsage)
{
    const auto p = parseAiUsage(R"({"providers":[
        {"id":"claude","name":"Claude","state":"signed-in","plan":"Max","primary":{"used_percent":42,"label":"5 h","resets_at":1796000000}},
        {"id":"codex","name":"Codex","state":"not-signed-in"}]})");
    ASSERT_EQ(p.size(), 2u);
    EXPECT_NEAR(p[0].primaryUsed, 42, 0.01);
    EXPECT_EQ(p[0].primaryLabel, "5 h");
    EXPECT_EQ(p[1].state, "not-signed-in");
    EXPECT_FALSE(aiStateText(p[1]).empty());
}

TEST(IslandData, PwDump)
{
    const auto nodes = parsePwDump(R"([
      {"id":40,"type":"PipeWire:Interface:Metadata","props":{"metadata.name":"default"},
       "metadata":[{"key":"default.audio.sink","value":{"name":"alsa_output.pci"}}]},
      {"id":50,"type":"PipeWire:Interface:Node","info":{"state":"running","props":{"media.class":"Audio/Sink",
        "node.name":"alsa_output.pci","node.description":"Built-in Audio"},"params":{"Props":[{"channelVolumes":[0.512],"mute":false}]}}},
      {"id":60,"type":"PipeWire:Interface:Node","info":{"state":"running","props":{"media.class":"Stream/Output/Audio",
        "node.name":"mpv","application.name":"mpv"},"params":{"Props":[{"channelVolumes":[1.0],"mute":false}]}}}])");
    ASSERT_EQ(nodes.size(), 2u);
    EXPECT_TRUE(nodes[0].isDefault);
    EXPECT_EQ(nodes[0].name, "Built-in Audio");
    EXPECT_NEAR(nodes[0].volume, 0.8, 0.01); // cubic: 0.512^(1/3)
    EXPECT_EQ(nodes[1].name, "mpv");
}

TEST(IslandData, Formatting)
{
    EXPECT_EQ(mmss(65), "1:05");
    EXPECT_EQ(humanBytes(1500), "1.5 KB");
    // Finder's wording for nothing (the cleaner's empty Trash row said "0 bytes").
    EXPECT_EQ(humanBytes(0), "Zero KB");
    EXPECT_EQ(humanBytes(512), "512 bytes");
}

// The System ring read /proc/meminfo as a fraction but drew it as bytes: always 0 %, "0 bytes of".
TEST(IslandData, MeminfoIsBytesInUse)
{
    const MemoryUse m = parseMeminfo("MemTotal:        3000000 kB\nMemFree:          200000 kB\n"
                                     "MemAvailable:    1800000 kB\nBuffers:           10000 kB\n"
                                     "Cached:          900000 kB\nSwapTotal:       1000000 kB\nSwapFree:         750000 kB\n");
    EXPECT_DOUBLE_EQ(m.total, 3000000.0 * 1024);
    EXPECT_DOUBLE_EQ(m.used, 1200000.0 * 1024);
    EXPECT_NEAR(m.used / m.total, 0.4, 1e-9);
    EXPECT_NEAR(m.swap, 0.25, 1e-9);
    EXPECT_EQ(humanBytes(m.used) + " of " + humanBytes(m.total), "1.2 GB of 3.1 GB");
    // No MemAvailable (old kernels): free + buffers + cached.
    const MemoryUse old = parseMeminfo("MemTotal: 1000 kB\nMemFree: 100 kB\nBuffers: 50 kB\nCached: 350 kB\n");
    EXPECT_DOUBLE_EQ(old.used, 500.0 * 1024);
    EXPECT_EQ(parseMeminfo("").total, 0);
}

// Calendar "Up Next": finished events are counted, not listed; the one in progress is marked.
TEST(IslandData, UpNextAgenda)
{
    auto ev = [](const char *t, time_t s, time_t e, bool allDay = false) {
        CalendarEvent c;
        c.title = t;
        c.start = s;
        c.end = e;
        c.allDay = allDay;
        return c;
    };
    const time_t now = 10000;
    const std::vector<CalendarEvent> day = {ev("Holiday", 0, 86400, true), ev("Standup", 3000, 4000),
                                            ev("Design sync", 9000, 12600), ev("Lunch", 13000, 15000),
                                            ev("Review", 20000, 23600)};
    Agenda a = upNext(day, now, 3);
    ASSERT_EQ(a.rows.size(), 3u);
    EXPECT_EQ(a.rows[0], 0u); // all day first
    EXPECT_EQ(a.rows[1], 2u); // in progress
    EXPECT_EQ(a.rows[2], 3u);
    EXPECT_EQ(a.current, 1);
    EXPECT_EQ(a.done, 1);
    // All over: nothing listed, everything counted.
    a = upNext({ev("A", 0, 10), ev("B", 20, 30)}, 100, 4);
    EXPECT_TRUE(a.rows.empty());
    EXPECT_EQ(a.done, 2);
    EXPECT_EQ(a.current, -1);
    // Details.
    EXPECT_EQ(agendaDetail(day[2], now, "02:30", "03:30"), "Now · 44 min left");
    EXPECT_EQ(agendaDetail(day[3], now, "03:36", "04:10"), "in 50 min · 03:36");
    EXPECT_EQ(agendaDetail(day[4], now, "05:33", "06:33"), "05:33\u201306:33");
    EXPECT_EQ(agendaDetail(ev("Long", 0, now + 2 * 3600 + 5 * 60), now, "", ""), "Now · 2 h 5 min left");
    EXPECT_EQ(agendaDetail(day[0], now, "", ""), "All day");
}

// The Dynamic Island tints the waveform from the cover: the vivid colour, readable on black.
TEST(IslandData, AccentFromCoverPalette)
{
    // Navy, a deep magenta, a pale pink: the magenta wins and is lifted to read on black.
    const uint32_t a = accentFromPalette(0x101830, 0x8A1F5C, 0xE8C8D0, 0xFF6B5E);
    EXPECT_GE(relativeLuminance(a), 0.30);
    const int r = (a >> 16) & 0xFF, g = (a >> 8) & 0xFF, b = a & 0xFF;
    EXPECT_GT(r, g); // still magenta
    EXPECT_GT(b, g);
    // A grey cover keeps the fallback.
    EXPECT_EQ(accentFromPalette(0x202020, 0x808080, 0xD0D0D0, 0xFF6B5E), 0xFF6B5Eu);
    // Already bright: kept as is.
    const uint32_t green = accentFromPalette(0x000000, 0x30D158, 0xFFFFFF, 0xFF6B5E);
    EXPECT_GE((green >> 8) & 0xFF, 0xD1u);
    EXPECT_LT((green >> 16) & 0xFF, 0x60u);
    EXPECT_NEAR(relativeLuminance(0xFFFFFF), 1.0, 1e-9);
    EXPECT_NEAR(relativeLuminance(0x000000), 0.0, 1e-9);
}

// W02: the taskbar's stock tile reads Stooq's CSV (the change from the day's open).
TEST(TaskbarStock, ParsesStooqCsv)
{
    const cutefish::shell::StockQuote q = cutefish::shell::parseStooq(
            "Symbol,Date,Time,Open,High,Low,Close,Volume\nMSFT.US,2026-12-02,22:00:12,410.5,415.2,409.1,414.61,18273645\n");
    ASSERT_TRUE(q.present);
    EXPECT_EQ(q.symbol, "MSFT");
    EXPECT_NEAR((q.close - q.open) / q.open * 100, 1.0012, 0.001);
    // Stooq answers N/D for an unknown symbol: no quote, the tile shows a dash.
    EXPECT_FALSE(cutefish::shell::parseStooq("Symbol,Date,Time,Open,High,Low,Close,Volume\nZZZZ.US,N/D,N/D,N/D,N/D,N/D,N/D,N/D\n").present);
    EXPECT_FALSE(cutefish::shell::parseStooq("").present);
}
