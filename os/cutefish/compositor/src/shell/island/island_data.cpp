// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/island/island_data.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <sstream>

#include "base/json.h"

namespace cutefish::shell::island {

namespace json = base::json;

static std::string trim(std::string_view s)
{
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n'))
        ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n'))
        --b;
    return std::string(s.substr(a, b - a));
}

static std::vector<std::string> lines(std::string_view text)
{
    std::vector<std::string> out;
    size_t start = 0;
    while (start <= text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string_view::npos)
            end = text.size();
        std::string line(text.substr(start, end - start));
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        out.push_back(std::move(line));
        if (end == text.size())
            break;
        start = end + 1;
    }
    return out;
}

// ---- Lyrics ----------------------------------------------------------------

// "mm:ss.xx" (or mm:ss / mm:ss:xx) -> ms; -1 when not a time.
static int64_t lrcTime(std::string_view t)
{
    int m = 0, s = 0, frac = 0, fracDigits = 0;
    size_t i = 0;
    auto digits = [&](int &v) {
        size_t n = 0;
        while (i < t.size() && t[i] >= '0' && t[i] <= '9') {
            v = v * 10 + (t[i] - '0');
            ++i;
            ++n;
        }
        return n;
    };
    if (!digits(m) || i >= t.size() || t[i] != ':')
        return -1;
    ++i;
    if (!digits(s))
        return -1;
    if (i < t.size() && (t[i] == '.' || t[i] == ':')) {
        ++i;
        const size_t before = i;
        digits(frac);
        fracDigits = int(i - before);
    }
    if (i != t.size())
        return -1;
    int64_t ms = (int64_t(m) * 60 + s) * 1000;
    if (fracDigits == 1)
        ms += frac * 100;
    else if (fracDigits == 2)
        ms += frac * 10;
    else if (fracDigits >= 3)
        ms += int64_t(frac / std::pow(10, fracDigits - 3));
    return ms;
}

std::vector<LyricLine> parseLrc(std::string_view text)
{
    std::vector<LyricLine> out;
    for (const std::string &raw : lines(text)) {
        std::string_view rest(raw);
        std::vector<int64_t> stamps;
        while (!rest.empty() && rest.front() == '[') {
            const size_t close = rest.find(']');
            if (close == std::string_view::npos)
                break;
            const int64_t t = lrcTime(rest.substr(1, close - 1));
            if (t < 0)
                break; // a tag such as [ar:...]
            stamps.push_back(t);
            rest.remove_prefix(close + 1);
        }
        if (stamps.empty())
            continue;
        LyricLine line;
        // Word tags: <mm:ss.xx>word <mm:ss.xx>word
        std::string plain;
        std::vector<LyricWord> words;
        size_t i = 0;
        while (i < rest.size()) {
            if (rest[i] == '<') {
                const size_t close = rest.find('>', i);
                if (close != std::string_view::npos) {
                    const int64_t t = lrcTime(rest.substr(i + 1, close - i - 1));
                    if (t >= 0) {
                        words.push_back({t, {}});
                        i = close + 1;
                        continue;
                    }
                }
            }
            plain += rest[i];
            if (!words.empty())
                words.back().text += rest[i];
            ++i;
        }
        line.text = trim(plain);
        line.words = std::move(words);
        for (int64_t t : stamps) {
            line.atMs = t;
            out.push_back(line);
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const LyricLine &a, const LyricLine &b) { return a.atMs < b.atMs; });
    return out;
}

std::vector<LyricLine> spacePlainLyrics(std::string_view text, int64_t lengthMs)
{
    std::vector<LyricLine> out;
    for (const std::string &l : lines(text)) {
        std::string t = trim(l);
        if (!t.empty())
            out.push_back({0, t, {}});
    }
    if (out.empty())
        return out;
    const int64_t step = lengthMs > 0 ? lengthMs / int64_t(out.size() + 1) : 4000;
    for (size_t i = 0; i < out.size(); ++i)
        out[i].atMs = step * int64_t(i + 1) / 2 + int64_t(i) * step / 2;
    return out;
}

int currentLyricLine(const std::vector<LyricLine> &lines, int64_t positionMs)
{
    int current = -1;
    for (size_t i = 0; i < lines.size(); ++i) {
        if (lines[i].atMs <= positionMs)
            current = int(i);
        else
            break;
    }
    return current;
}

double lyricLineProgress(const std::vector<LyricLine> &lines, int index, int64_t positionMs, int64_t lengthMs)
{
    if (index < 0 || index >= int(lines.size()))
        return 0;
    const LyricLine &line = lines[size_t(index)];
    const int64_t end = index + 1 < int(lines.size()) ? lines[size_t(index) + 1].atMs
                                                      : (lengthMs > line.atMs ? lengthMs : line.atMs + 4000);
    if (!line.words.empty()) {
        // Exact: the words sung so far, the current one in proportion.
        size_t total = 0;
        for (const LyricWord &w : line.words)
            total += w.text.size();
        if (!total)
            return 1;
        size_t done = 0;
        for (size_t i = 0; i < line.words.size(); ++i) {
            const LyricWord &w = line.words[i];
            const int64_t wEnd = i + 1 < line.words.size() ? line.words[i + 1].atMs : end;
            if (positionMs >= wEnd) {
                done += w.text.size();
                continue;
            }
            if (positionMs > w.atMs && wEnd > w.atMs)
                done += size_t(double(w.text.size()) * double(positionMs - w.atMs) / double(wEnd - w.atMs));
            break;
        }
        return std::clamp(double(done) / double(total), 0.0, 1.0);
    }
    // An estimate: linear by characters across the line's span.
    if (end <= line.atMs)
        return 1;
    return std::clamp(double(positionMs - line.atMs) / double(end - line.atMs), 0.0, 1.0);
}

size_t lyricSungBytes(const LyricLine &line, double progress)
{
    size_t n = size_t(std::lround(progress * double(line.text.size())));
    n = std::min(n, line.text.size());
    // Not inside a UTF-8 sequence.
    while (n < line.text.size() && (uint8_t(line.text[n]) & 0xC0) == 0x80)
        ++n;
    return n;
}

std::string lyricFileName(const std::string &artist, const std::string &title)
{
    std::string name = artist + " - " + title + ".lrc";
    std::replace(name.begin(), name.end(), '/', '_');
    return name;
}

// ---- Calendar ---------------------------------------------------------------

static std::vector<std::string> unfold(std::string_view text)
{
    std::vector<std::string> out;
    for (std::string &l : lines(text)) {
        if (!l.empty() && (l[0] == ' ' || l[0] == '\t') && !out.empty())
            out.back() += l.substr(1);
        else
            out.push_back(std::move(l));
    }
    return out;
}

static bool icsTime(const std::string &params, const std::string &value, time_t &out, bool &allDay)
{
    std::tm tm {};
    allDay = params.find("VALUE=DATE") != std::string::npos && params.find("DATE-TIME") == std::string::npos;
    if (value.size() >= 8 && sscanf(value.c_str(), "%4d%2d%2d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday) == 3) {
        tm.tm_year -= 1900;
        tm.tm_mon -= 1;
        if (value.size() >= 15 && value[8] == 'T') {
            sscanf(value.c_str() + 9, "%2d%2d%2d", &tm.tm_hour, &tm.tm_min, &tm.tm_sec);
            allDay = false;
        } else {
            allDay = true;
        }
        tm.tm_isdst = -1;
        out = value.back() == 'Z' ? timegm(&tm) : mktime(&tm);
        return true;
    }
    return false;
}

static std::string unescape(const std::string &s)
{
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            const char c = s[++i];
            out += c == 'n' || c == 'N' ? '\n' : c;
        } else {
            out += s[i];
        }
    }
    return out;
}

static time_t addPeriod(time_t t, const std::string &freq, int n)
{
    std::tm tm {};
    localtime_r(&t, &tm);
    if (freq == "DAILY")
        tm.tm_mday += n;
    else if (freq == "WEEKLY")
        tm.tm_mday += 7 * n;
    else if (freq == "MONTHLY")
        tm.tm_mon += n;
    else if (freq == "YEARLY")
        tm.tm_year += n;
    else
        return 0;
    tm.tm_isdst = -1;
    return mktime(&tm);
}

std::vector<CalendarEvent> parseIcs(std::string_view text, time_t from, time_t to)
{
    std::vector<CalendarEvent> out;
    bool in = false;
    CalendarEvent ev;
    std::string rrule;
    bool hasEnd = false;
    for (const std::string &line : unfold(text)) {
        if (line == "BEGIN:VEVENT") {
            in = true;
            ev = {};
            rrule.clear();
            hasEnd = false;
            continue;
        }
        if (!in)
            continue;
        if (line == "END:VEVENT") {
            in = false;
            if (!ev.start)
                continue;
            if (!hasEnd)
                ev.end = ev.start + (ev.allDay ? 86400 : 3600);
            const time_t span = ev.end - ev.start;
            std::map<std::string, std::string> rule;
            std::stringstream ss(rrule);
            std::string part;
            while (std::getline(ss, part, ';')) {
                const size_t eq = part.find('=');
                if (eq != std::string::npos)
                    rule[part.substr(0, eq)] = part.substr(eq + 1);
            }
            const std::string freq = rule.count("FREQ") ? rule["FREQ"] : "";
            const int interval = rule.count("INTERVAL") ? std::max(1, atoi(rule["INTERVAL"].c_str())) : 1;
            int count = rule.count("COUNT") ? atoi(rule["COUNT"].c_str()) : -1;
            time_t until = 0;
            bool dummy;
            if (rule.count("UNTIL"))
                icsTime("", rule["UNTIL"], until, dummy);
            time_t at = ev.start;
            for (int i = 0; i < 2000 && at && at <= to; ++i) {
                if (count >= 0 && i >= count)
                    break;
                if (until && at > until)
                    break;
                if (at + span > from) {
                    CalendarEvent occ = ev;
                    occ.start = at;
                    occ.end = at + span;
                    out.push_back(occ);
                }
                if (freq.empty())
                    break;
                at = addPeriod(ev.start, freq, interval * (i + 1));
            }
            continue;
        }
        const size_t colon = line.find(':');
        if (colon == std::string::npos)
            continue;
        std::string name = line.substr(0, colon);
        const std::string value = line.substr(colon + 1);
        std::string params;
        if (const size_t semi = name.find(';'); semi != std::string::npos) {
            params = name.substr(semi + 1);
            name = name.substr(0, semi);
        }
        if (name == "SUMMARY")
            ev.title = unescape(value);
        else if (name == "UID")
            ev.uid = value;
        else if (name == "DTSTART")
            icsTime(params, value, ev.start, ev.allDay);
        else if (name == "DTEND") {
            bool allDay = false;
            hasEnd = icsTime(params, value, ev.end, allDay);
        } else if (name == "RRULE")
            rrule = value;
    }
    std::sort(out.begin(), out.end(), [](const CalendarEvent &a, const CalendarEvent &b) { return a.start < b.start; });
    return out;
}

static std::string icsLocal(time_t t)
{
    std::tm tm {};
    localtime_r(&t, &tm);
    char buf[32];
    strftime(buf, sizeof buf, "%Y%m%dT%H%M%S", &tm);
    return buf;
}

std::string writeIcs(const std::string &uid, const std::string &title, time_t start, time_t end)
{
    std::string escaped;
    for (char c : title) {
        if (c == ',' || c == ';' || c == '\\')
            escaped += '\\';
        escaped += c;
    }
    std::tm utc {};
    const time_t now = time(nullptr);
    gmtime_r(&now, &utc);
    char stamp[32];
    strftime(stamp, sizeof stamp, "%Y%m%dT%H%M%SZ", &utc);
    return "BEGIN:VCALENDAR\r\nVERSION:2.0\r\nPRODID:-//nexiloop//notch//EN\r\nBEGIN:VEVENT\r\nUID:" + uid +
           "\r\nDTSTAMP:" + stamp + "\r\nDTSTART:" + icsLocal(start) + "\r\nDTEND:" + icsLocal(end) +
           "\r\nSUMMARY:" + escaped + "\r\nEND:VEVENT\r\nEND:VCALENDAR\r\n";
}

bool parseQuickAdd(const std::string &text, time_t day, std::string &title, time_t &start, time_t &end)
{
    // The first valid "H[:MM]-H[:MM]" in the text; what precedes it is the title.
    int h1, m1 = 0, h2, m2 = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        if (!(text[i] >= '0' && text[i] <= '9') || (i > 0 && text[i - 1] >= '0' && text[i - 1] <= '9'))
            continue;
        const char *s = text.c_str() + i;
        int n = 0;
        if (sscanf(s, "%d:%d-%d:%d%n", &h1, &m1, &h2, &m2, &n) == 4 ||
            (m1 = 0, m2 = 0, sscanf(s, "%d-%d:%d%n", &h1, &h2, &m2, &n) == 3) ||
            (m2 = 0, sscanf(s, "%d:%d-%d%n", &h1, &m1, &h2, &n) == 3) ||
            (m1 = 0, m2 = 0, sscanf(s, "%d-%d%n", &h1, &h2, &n) == 2)) {
            if (h1 > 23 || h2 > 24 || m1 > 59 || m2 > 59)
                continue;
            title = trim(text.substr(0, i));
            if (title.empty())
                title = "New event";
            std::tm tm {};
            localtime_r(&day, &tm);
            tm.tm_sec = 0;
            tm.tm_isdst = -1;
            tm.tm_hour = h1;
            tm.tm_min = m1;
            start = mktime(&tm);
            localtime_r(&day, &tm);
            tm.tm_sec = 0;
            tm.tm_isdst = -1;
            tm.tm_hour = h2;
            tm.tm_min = m2;
            end = mktime(&tm);
            if (end <= start)
                end = start + 3600;
            return true;
        }
    }
    return false;
}

int isoWeek(const std::tm &day)
{
    char buf[8];
    strftime(buf, sizeof buf, "%V", &day);
    return atoi(buf);
}

// ---- Weather ---------------------------------------------------------------

Weather parseWeather(std::string_view text)
{
    Weather w;
    const auto v = json::Value::parse(text);
    if (!v || !v->isObject() || !(*v)["current"].isObject())
        return w;
    const json::Value &c = (*v)["current"];
    w.present = true;
    w.place = (*v)["place"].toString("");
    w.temperature = c["temperature_2m"].toDouble();
    w.code = int(c["weather_code"].toInt());
    w.day = c["is_day"].isNumber() ? c["is_day"].toInt() != 0 : true;
    w.updated = (*v)["updated"].toInt(0);
    const json::Value &d = (*v)["daily"];
    if (d.isObject()) {
        w.high = d["temperature_2m_max"][size_t(0)].toDouble();
        w.low = d["temperature_2m_min"][size_t(0)].toDouble();
    }
    const json::Value &h = (*v)["hourly"];
    if (h.isObject() && h["time"].isArray()) {
        for (size_t i = 0; i < h["time"].toArray().size() && i < 6; ++i) {
            WeatherHour hour;
            const std::string t = h["time"][i].toString();
            hour.hour = t.size() >= 13 ? atoi(t.c_str() + 11) : 0;
            hour.temperature = h["temperature_2m"][i].toDouble();
            hour.code = int(h["weather_code"][i].toInt());
            hour.day = h["is_day"][i].isNumber() ? h["is_day"][i].toInt() != 0 : true;
            w.hours.push_back(hour);
        }
    }
    return w;
}

std::string weatherCondition(int code)
{
    if (code == 0)
        return "Clear";
    if (code <= 2)
        return "Mostly Sunny";
    if (code == 3)
        return "Cloudy";
    if (code == 45 || code == 48)
        return "Fog";
    if (code >= 51 && code <= 57)
        return "Drizzle";
    if ((code >= 61 && code <= 67) || (code >= 80 && code <= 82))
        return "Rain";
    if ((code >= 71 && code <= 77) || code == 85 || code == 86)
        return "Snow";
    if (code >= 95)
        return "Thunderstorm";
    return "Cloudy";
}

std::string weatherIcon(int code, bool day)
{
    if (code == 0)
        return day ? "sun-bold" : "moon-bold";
    if (code <= 2)
        return day ? "cloud-sun-bold" : "moon-stars-bold";
    if (code == 45 || code == 48)
        return "fog-bold";
    if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82))
        return "cloud-rain-bold";
    if ((code >= 71 && code <= 77) || code == 85 || code == 86)
        return "snowflake-bold";
    if (code >= 95)
        return "cloud-bolt-bold";
    return "cloud-bold";
}

WeatherSky weatherSky(int code, bool day)
{
    if ((code >= 51 && code <= 67) || (code >= 71 && code <= 86) || code >= 95)
        return WeatherSky::Rain;
    return day ? WeatherSky::Day : WeatherSky::Night;
}

// ---- Bluetooth -------------------------------------------------------------

static const struct {
    uint16_t id;
    const char *name;
} kAirPodsModels[] = {
    {0x2002, "AirPods"},          {0x200F, "AirPods (2nd generation)"}, {0x2013, "AirPods (3rd generation)"},
    {0x200E, "AirPods Pro"},      {0x2014, "AirPods Pro 2"},            {0x2024, "AirPods Pro 2 (USB-C)"},
    {0x200A, "AirPods Max"},      {0x2019, "AirPods 4"},                {0x201B, "AirPods 4 (ANC)"},
    {0x201F, "AirPods Max (USB-C)"},
};

AirPodsBattery parseAirPodsAdvert(const std::vector<uint8_t> &d)
{
    AirPodsBattery b;
    // Proximity pairing: type 0x07, length 0x19 (25 bytes follow).
    if (d.size() < 9 || d[0] != 0x07 || d[1] != 0x19)
        return b;
    b.model = uint16_t(d[3] | (d[4] << 8));
    for (const auto &m : kAirPodsModels)
        if (m.id == b.model)
            b.modelName = m.name;
    if (b.modelName.empty())
        return b;
    // The pods' order: the low nibble is the left one unless "flipped" (bit 1 of byte 5 clear).
    const bool flipped = (d[5] & 0x02) == 0;
    const int hi = d[6] >> 4, lo = d[6] & 0x0F;
    const int left = flipped ? hi : lo, right = flipped ? lo : hi;
    const int box = d[7] & 0x0F;
    const auto pct = [](int n) { return n <= 10 ? n * 10 : -1; };
    b.left = pct(left);
    b.right = pct(right);
    b.box = pct(box);
    const int charge = d[7] >> 4;
    b.leftCharging = charge & (flipped ? 0b10 : 0b01);
    b.rightCharging = charge & (flipped ? 0b01 : 0b10);
    b.boxCharging = charge & 0b100;
    b.lidOpen = ((d[8] >> 3) & 1) == 0;
    b.valid = b.left >= 0 || b.right >= 0 || b.box >= 0;
    return b;
}

// ---- AI usage ---------------------------------------------------------------

std::vector<AiProvider> parseAiUsage(std::string_view text)
{
    std::vector<AiProvider> out;
    const auto v = json::Value::parse(text);
    if (!v || !(*v)["providers"].isArray())
        return out;
    for (const json::Value &p : (*v)["providers"].toArray()) {
        AiProvider a;
        a.id = p["id"].toString();
        a.name = p["name"].toString(a.id);
        a.state = p["state"].toString("not-signed-in");
        a.plan = p["plan"].toString();
        a.account = p["account"].toString();
        a.primaryUsed = p["primary"]["used_percent"].toDouble(-1);
        a.primaryLabel = p["primary"]["label"].toString();
        a.primaryReset = p["primary"]["resets_at"].toInt(0);
        a.secondaryUsed = p["secondary"]["used_percent"].toDouble(-1);
        a.secondaryLabel = p["secondary"]["label"].toString();
        a.secondaryReset = p["secondary"]["resets_at"].toInt(0);
        a.todayTokens = p["today_tokens"].toInt(-1);
        a.updated = p["updated"].toInt(0);
        a.note = p["note"].toString();
        out.push_back(std::move(a));
    }
    return out;
}

std::string aiStateText(const AiProvider &p)
{
    if (p.state == "signed-in") {
        if (p.primaryUsed < 0)
            return p.note.empty() ? "No plan limits" : p.note;
        return std::to_string(int(std::lround(std::max(0.0, 100 - p.primaryUsed)))) + "% left";
    }
    if (p.state == "expired")
        return "Sign-in expired";
    if (p.state == "offline")
        return "Offline";
    if (p.state == "unsupported")
        return "Unsupported for this account type";
    if (p.state == "api-key")
        return "API key sign-in: no plan limits";
    if (p.state == "unavailable")
        return "Unavailable · update needed";
    return "Not signed in";
}

// ---- PipeWire --------------------------------------------------------------

std::vector<AudioNode> parsePwDump(std::string_view text, const std::string &defaultSinkIn,
                                   const std::string &defaultSourceIn)
{
    std::vector<AudioNode> out;
    const auto v = json::Value::parse(text);
    if (!v || !v->isArray())
        return out;
    std::string defaultSink = defaultSinkIn, defaultSource = defaultSourceIn;
    for (const json::Value &o : v->toArray()) {
        if (o["type"].toString() != "PipeWire:Interface:Metadata" || o["props"]["metadata.name"].toString() != "default")
            continue;
        for (const json::Value &m : o["metadata"].toArray()) {
            const std::string key = m["key"].toString();
            const std::string name = m["value"]["name"].toString();
            if (key == "default.audio.sink" && defaultSink.empty())
                defaultSink = name;
            if (key == "default.audio.source" && defaultSource.empty())
                defaultSource = name;
        }
    }
    for (const json::Value &o : v->toArray()) {
        if (o["type"].toString() != "PipeWire:Interface:Node")
            continue;
        const json::Value &info = o["info"];
        const json::Value &props = info["props"];
        AudioNode n;
        n.media = props["media.class"].toString();
        if (n.media != "Audio/Sink" && n.media != "Audio/Source" && n.media != "Stream/Output/Audio" &&
            n.media != "Stream/Input/Audio")
            continue;
        n.id = uint32_t(o["id"].toInt());
        const std::string nodeName = props["node.name"].toString();
        n.name = props["application.name"].toString(props["node.description"].toString(nodeName));
        if (n.media.starts_with("Audio/"))
            n.name = props["node.description"].toString(nodeName);
        n.icon = props["application.icon-name"].toString();
        n.binary = props["application.process.binary"].toString();
        n.running = info["state"].toString() == "running";
        n.bluetooth = props["device.api"].toString() == "bluez5" || nodeName.starts_with("bluez_");
        n.isDefault = (n.media == "Audio/Sink" && nodeName == defaultSink) ||
                      (n.media == "Audio/Source" && nodeName == defaultSource);
        const json::Value &params = info["params"]["Props"];
        if (params.isArray() && !params.toArray().empty()) {
            const json::Value &pr = params[size_t(0)];
            const json::Value &vols = pr["channelVolumes"];
            if (vols.isArray() && !vols.toArray().empty()) {
                double sum = 0;
                for (const json::Value &x : vols.toArray())
                    sum += x.toDouble();
                n.volume = std::cbrt(sum / double(vols.toArray().size()));
            }
            n.muted = pr["mute"].toBool(false);
        }
        out.push_back(std::move(n));
    }
    return out;
}

// ---- Stocks ----------------------------------------------------------------

StockQuote parseStooq(std::string_view csv)
{
    StockQuote q;
    const auto ls = lines(csv);
    if (ls.size() < 2)
        return q;
    std::vector<std::string> f;
    std::stringstream ss(ls[1]);
    std::string cell;
    while (std::getline(ss, cell, ','))
        f.push_back(cell);
    // Symbol,Date,Time,Open,High,Low,Close,Volume
    if (f.size() < 7 || f[3] == "N/D")
        return q;
    q.symbol = f[0];
    if (const size_t dot = q.symbol.find('.'); dot != std::string::npos)
        q.symbol = q.symbol.substr(0, dot);
    q.open = atof(f[3].c_str());
    q.close = atof(f[6].c_str());
    q.valid = q.open > 0;
    return q;
}

// ---- Misc ------------------------------------------------------------------

Agenda upNext(const std::vector<CalendarEvent> &events, time_t now, size_t maxRows)
{
    Agenda a;
    for (size_t i = 0; i < events.size(); ++i)
        if (events[i].allDay && a.rows.size() < maxRows)
            a.rows.push_back(i);
    for (size_t i = 0; i < events.size(); ++i) {
        const CalendarEvent &e = events[i];
        if (e.allDay)
            continue;
        if (e.end <= now) {
            ++a.done;
            continue;
        }
        if (a.rows.size() >= maxRows)
            continue;
        if (a.current < 0 && e.start <= now)
            a.current = int(a.rows.size());
        a.rows.push_back(i);
    }
    return a;
}

std::string agendaDetail(const CalendarEvent &e, time_t now, const std::string &startText, const std::string &endText)
{
    if (e.allDay)
        return "All day";
    const auto minutes = [](time_t s) {
        const long m = long((s + 59) / 60);
        if (m < 60)
            return std::to_string(m) + " min";
        const long h = m / 60, r = m % 60;
        return std::to_string(h) + " h" + (r ? " " + std::to_string(r) + " min" : std::string());
    };
    if (e.start <= now && now < e.end)
        return "Now · " + minutes(e.end - now) + " left";
    if (e.start > now && e.start - now <= 3600)
        return "in " + minutes(e.start - now) + " · " + startText;
    return startText + "\u2013" + endText;
}

MemoryUse parseMeminfo(std::string_view text)
{
    double total = -1, avail = -1, free = 0, buffers = 0, cached = 0, swapTotal = 0, swapFree = 0;
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string_view::npos)
            end = text.size();
        const std::string_view line = text.substr(at, end - at);
        at = end + 1;
        const size_t colon = line.find(':');
        if (colon == std::string_view::npos)
            continue;
        const std::string key(line.substr(0, colon));
        const double kb = atof(std::string(line.substr(colon + 1)).c_str());
        if (key == "MemTotal")
            total = kb;
        else if (key == "MemAvailable")
            avail = kb;
        else if (key == "MemFree")
            free = kb;
        else if (key == "Buffers")
            buffers = kb;
        else if (key == "Cached")
            cached = kb;
        else if (key == "SwapTotal")
            swapTotal = kb;
        else if (key == "SwapFree")
            swapFree = kb;
    }
    MemoryUse m;
    if (total <= 0)
        return m;
    if (avail < 0) // kernels before 3.14
        avail = free + buffers + cached;
    m.total = total * 1024;
    m.used = std::clamp(total - avail, 0.0, total) * 1024;
    m.swap = swapTotal > 0 ? std::clamp(1 - swapFree / swapTotal, 0.0, 1.0) : 0;
    return m;
}

double relativeLuminance(uint32_t rgb)
{
    const auto lin = [](double c) {
        c /= 255;
        return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * lin((rgb >> 16) & 0xFF) + 0.7152 * lin((rgb >> 8) & 0xFF) + 0.0722 * lin(rgb & 0xFF);
}

uint32_t accentFromPalette(uint32_t a, uint32_t b, uint32_t c, uint32_t fallback)
{
    const auto saturation = [](uint32_t v) {
        const int r = (v >> 16) & 0xFF, g = (v >> 8) & 0xFF, bl = v & 0xFF;
        const int mx = std::max({r, g, bl}), mn = std::min({r, g, bl});
        return mx == 0 ? 0.0 : double(mx - mn) / mx;
    };
    uint32_t best = fallback;
    double bestScore = 0;
    for (uint32_t v : {a, b, c}) {
        const int mx = std::max({int((v >> 16) & 0xFF), int((v >> 8) & 0xFF), int(v & 0xFF)});
        // Colourful and not near black: a vivid mid-tone beats a pale or a dark one.
        const double score = saturation(v) * std::min(1.0, mx / 96.0);
        if (score > bestScore) {
            bestScore = score;
            best = v;
        }
    }
    if (bestScore < 0.22)
        return fallback;
    // Lift towards white until it reads on black.
    double r = (best >> 16) & 0xFF, g = (best >> 8) & 0xFF, bl = best & 0xFF;
    // First scale up to full brightness (keeps the hue), then mix with white.
    const double mx = std::max({r, g, bl});
    if (mx > 0 && mx < 235) {
        const double k = 235 / mx;
        r *= k;
        g *= k;
        bl *= k;
    }
    for (int i = 0; i < 12; ++i) {
        const uint32_t v = (uint32_t(r) << 16) | (uint32_t(g) << 8) | uint32_t(bl);
        if (relativeLuminance(v) >= 0.30)
            return v;
        r += (255 - r) * 0.12;
        g += (255 - g) * 0.12;
        bl += (255 - bl) * 0.12;
    }
    return (uint32_t(r) << 16) | (uint32_t(g) << 8) | uint32_t(bl);
}

std::string humanBytes(double bytes)
{
    if (bytes < 1)
        return "Zero KB";
    const char *units[] = {"bytes", "KB", "MB", "GB", "TB"};
    int u = 0;
    while (bytes >= 1000 && u < 4) {
        bytes /= 1000;
        ++u;
    }
    char buf[32];
    if (u == 0)
        snprintf(buf, sizeof buf, "%d bytes", int(bytes));
    else if (bytes < 10)
        snprintf(buf, sizeof buf, "%.1f %s", bytes, units[u]);
    else
        snprintf(buf, sizeof buf, "%d %s", int(std::lround(bytes)), units[u]);
    return buf;
}

std::string mmss(int64_t seconds)
{
    if (seconds < 0)
        seconds = 0;
    char buf[16];
    snprintf(buf, sizeof buf, "%d:%02d", int(seconds / 60), int(seconds % 60));
    return buf;
}

} // namespace cutefish::shell::island
