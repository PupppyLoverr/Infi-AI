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
