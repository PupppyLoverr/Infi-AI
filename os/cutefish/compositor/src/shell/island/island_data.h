// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// The notch's data parsers, free of the compositor so they are unit-tested on
// their own (tests/island_data_test.cpp): synced lyrics (line and word timed
// LRC), calendar files (VEVENT with daily/weekly RRULE), the Open-Meteo
// report, Apple's BLE proximity-pairing advert (AirPods L/R/case), the AI
// usage report the probe writes, PipeWire's pw-dump, and Stooq's CSV quote.

#ifndef CUTEFISH_SHELL_ISLAND_ISLAND_DATA_H_
#define CUTEFISH_SHELL_ISLAND_ISLAND_DATA_H_

#include <cstdint>
#include <ctime>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cutefish::shell::island {

// ---- Lyrics ----------------------------------------------------------------
struct LyricWord {
    int64_t atMs = 0;
    std::string text;
};
struct LyricLine {
    int64_t atMs = 0;
    std::string text;
    // Enhanced LRC <mm:ss.xx> word tags; empty when the line is only line-timed.
    std::vector<LyricWord> words;
};
std::vector<LyricLine> parseLrc(std::string_view text);
// Evenly spaced lines for plain (unsynced) lyrics over the track's length.
std::vector<LyricLine> spacePlainLyrics(std::string_view text, int64_t lengthMs);
// The line playing at the position; -1 before the first.
int currentLyricLine(const std::vector<LyricLine> &lines, int64_t positionMs);
// How much of the line is sung, 0..1: by the word tags when there are any;
// otherwise an estimate, linear in characters over the line's time span.
double lyricLineProgress(const std::vector<LyricLine> &lines, int index, int64_t positionMs, int64_t lengthMs);
// Where the sung part ends inside line.text, in bytes, for the word highlight.
size_t lyricSungBytes(const LyricLine &line, double progress);
// "<Artist> - <Title>.lrc" with path separators taken out.
std::string lyricFileName(const std::string &artist, const std::string &title);

// ---- Calendar ---------------------------------------------------------------
struct CalendarEvent {
    std::string uid;
    std::string title;
    std::string calendar;
    uint32_t color = 0x006FFA;
    time_t start = 0;
    time_t end = 0;
    bool allDay = false;
};
// Every occurrence of every VEVENT in the file between from and to (RRULE
// FREQ=DAILY/WEEKLY/MONTHLY/YEARLY with INTERVAL, COUNT and UNTIL).
std::vector<CalendarEvent> parseIcs(std::string_view text, time_t from, time_t to);
// A VCALENDAR with one VEVENT, local floating times, as the Calendar app writes.
std::string writeIcs(const std::string &uid, const std::string &title, time_t start, time_t end);
// "Lunch 12:30-13:30" -> title and today's times; false when no range is given.
bool parseQuickAdd(const std::string &text, time_t day, std::string &title, time_t &start, time_t &end);
// ISO 8601 week number.
int isoWeek(const std::tm &day);

// ---- Weather ---------------------------------------------------------------
struct WeatherHour {
    int hour = 0;
    double temperature = 0;
    int code = 0;
    bool day = true;
};
struct Weather {
    bool present = false;
    std::string place;
    double temperature = 0;
    int code = 0;
    bool day = true;
    double high = 0, low = 0;
    std::vector<WeatherHour> hours;
    int64_t updated = 0;
};
Weather parseWeather(std::string_view json);
// WMO code -> short condition text and Solar icon name.
std::string weatherCondition(int code);
std::string weatherIcon(int code, bool day);
enum class WeatherSky { Day, Night, Rain };
WeatherSky weatherSky(int code, bool day);

// ---- Bluetooth -------------------------------------------------------------
struct AirPodsBattery {
    bool valid = false;
    uint16_t model = 0;
    std::string modelName;
    int left = -1, right = -1, box = -1; // percent in steps of 10, -1 unknown
    bool leftCharging = false, rightCharging = false, boxCharging = false;
    bool lidOpen = false;
};
// Manufacturer data for company 0x004C (Apple), as BlueZ gives it (no company id).
AirPodsBattery parseAirPodsAdvert(const std::vector<uint8_t> &data);

// ---- AI usage ---------------------------------------------------------------
struct AiProvider {
    std::string id;     // claude, codex, cursor, gemini, grok
    std::string name;
    std::string state;  // signed-in, not-signed-in, expired, offline, unsupported, api-key, unavailable
    std::string plan;
    std::string account;
    double primaryUsed = -1;   // percent used of the primary window, -1 none
    std::string primaryLabel;  // "5 h", "Week", "Month"
    int64_t primaryReset = 0;  // unix seconds
    double secondaryUsed = -1;
    std::string secondaryLabel;
    int64_t secondaryReset = 0;
    int64_t todayTokens = -1;
    int64_t updated = 0;
    std::string note;
};
std::vector<AiProvider> parseAiUsage(std::string_view json);
std::string aiStateText(const AiProvider &provider);

// ---- PipeWire --------------------------------------------------------------
struct AudioNode {
    uint32_t id = 0;
    std::string name;     // description or application name
    std::string media;    // Audio/Sink, Audio/Source, Stream/Output/Audio, Stream/Input/Audio
    std::string icon;     // application.icon-name
    std::string binary;   // application.process.binary
    double volume = 1;    // cubic volume as wpctl shows it, 0..1.5
    bool muted = false;
    bool running = false;
    bool isDefault = false;
    bool bluetooth = false;
};
std::vector<AudioNode> parsePwDump(std::string_view json, const std::string &defaultSink = {},
                                   const std::string &defaultSource = {});

// ---- Stocks ----------------------------------------------------------------
struct StockQuote {
    bool valid = false;
    std::string symbol;
    double open = 0, close = 0;
};
StockQuote parseStooq(std::string_view csv);

// ---- Calendar "Up Next" ----------------------------------------------------
// The rows a day's agenda shows (indices into the events, which are sorted by start): all-day
// events, then the ones not over yet, at most maxRows; `done` counts the timed ones already
// over, `current` is the row index (into rows) of the first event in progress, or -1.
struct Agenda {
    std::vector<size_t> rows;
    int done = 0;
    int current = -1;
};
Agenda upNext(const std::vector<CalendarEvent> &events, time_t now, size_t maxRows);
// "Now · 25 min left", "in 40 min", "13:30–14:30" (hhmm is the clock text of each end).
std::string agendaDetail(const CalendarEvent &event, time_t now, const std::string &startText,
                         const std::string &endText);

// ---- System ----------------------------------------------------------------
// /proc/meminfo: bytes in use (total less available), the total, and the swap used 0..1.
struct MemoryUse {
    double used = 0, total = 0, swap = 0;
};
MemoryUse parseMeminfo(std::string_view text);

// ---- Colour ----------------------------------------------------------------
// The live-activity accent from a cover's palette (0xRRGGBB, dark first): the most colourful of
// the three, lifted until it reads on the black island (relative luminance >= 0.30); a grey
// cover gives the fallback.
uint32_t accentFromPalette(uint32_t a, uint32_t b, uint32_t c, uint32_t fallback);
double relativeLuminance(uint32_t rgb);

// ---- Misc ------------------------------------------------------------------
// Decimal units as Finder writes them; nothing at all is "Zero KB".
std::string humanBytes(double bytes);
std::string mmss(int64_t seconds); // m:ss

} // namespace cutefish::shell::island

#endif
