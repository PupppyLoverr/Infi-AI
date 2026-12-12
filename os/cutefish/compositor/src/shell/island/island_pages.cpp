// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// The notch's pages (master plan §6, refs 02-24). Every page paints in
// body-local coordinates and records its hit areas as it paints, so what is
// drawn is exactly what can be clicked.

#include "shell/island/island_pages.h"

#include <sys/stat.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

#include "base/url.h"
#include "shell/island/island.h"
#include "shell/island/island_kit.h"
#include "shell/menubar/mpris.h"
#include "shell/nexiloop/nexiloop_config.h"
#include "ui/drag.h"
#include "ui/keys.h"

namespace cutefish::shell::island {

namespace fs = std::filesystem;
using ui::Color;
using ui::PointF;
using ui::RectF;
using ui::SizeF;

namespace {

constexpr uint32_t kReturn = 0xff0d, kKpEnter = 0xff8d, kBackSpace = 0xff08, kEscape = 0xff1b;

double nowSeconds()
{
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

Color sec(double a = 0.62)
{
    return tok::white.withAlpha(a);
}

Color rgbOf(uint32_t c)
{
    return Color::rgb(c & 0xFFFFFF);
}

// The colour mixed towards white (text on a tinted card, ref-02).
Color brighter(Color c, double t)
{
    return Color {uint8_t(c.r + (255 - c.r) * t), uint8_t(c.g + (255 - c.g) * t), uint8_t(c.b + (255 - c.b) * t), c.a};
}

std::string two(int v)
{
    return (v < 10 ? "0" : "") + std::to_string(v);
}

std::string hhmm(time_t t)
{
    std::tm tm {};
    localtime_r(&t, &tm);
    return two(tm.tm_hour) + ":" + two(tm.tm_min);
}

// Writes Section/Key=value into the nexiloop shell config (the shell reloads it on change).
void setConfig(const std::string &key, const std::string &value)
{
    const auto slash = key.find('/');
    const std::string section = key.substr(0, slash), name = key.substr(slash + 1);
    const std::string path = nexiloop::Config::path();
    std::istringstream in(readFile(path));
    std::vector<std::string> lines;
    std::string line, current;
    bool done = false;
    int sectionEnd = -1;
    while (std::getline(in, line)) {
        if (!line.empty() && line.front() == '[') {
            if (current == section && !done)
                sectionEnd = int(lines.size());
            current = line.substr(1, line.find(']') - 1);
        } else if (current == section && !done && line.rfind(name + "=", 0) == 0) {
            line = name + "=" + value;
            done = true;
        }
        lines.push_back(line);
    }
    if (!done) {
        if (current == section && sectionEnd < 0)
            sectionEnd = int(lines.size());
        if (sectionEnd >= 0) {
            lines.insert(lines.begin() + sectionEnd, name + "=" + value);
        } else {
            lines.push_back("[" + section + "]");
            lines.push_back(name + "=" + value);
        }
    }
    std::string out;
    for (const auto &l : lines)
        out += l + "\n";
    fs::create_directories(fs::path(path).parent_path());
    writeFileAtomic(path, out);
}

std::vector<std::string> split(const std::string &s, char sep)
{
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == sep) {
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

std::string join(const std::vector<std::string> &v, char sep)
{
    std::string out;
    for (const auto &s : v)
        out += (out.empty() ? "" : std::string(1, sep)) + s;
    return out;
}

// Drops the last UTF-8 character.
void popUtf8(std::string &s)
{
    while (!s.empty()) {
        const unsigned char c = s.back();
        s.pop_back();
        if ((c & 0xC0) != 0x80)
            break;
    }
}

void circle(ui::Painter &p, const RectF &r, const std::string &glyph, Color bg, Color fg, double iconSize = 0)
{
    p.fillEllipse(r, bg);
    const double s = iconSize > 0 ? iconSize : r.width * 0.5;
    icon(p, glyph, {r.x + (r.width - s) / 2, r.y + (r.height - s) / 2, s, s}, fg);
}

void capsule(ui::Painter &p, const RectF &r, Color bg)
{
    p.fillRoundedRect(r, r.height / 2, bg);
}

// A filled call-to-action capsule (white on the accent; dimmed while busy).
void paintButton(ui::Painter &p, const RectF &r, const std::string &label, Color accent, bool busy)
{
    capsule(p, r, busy ? accent.withAlpha(0.45) : accent);
    if (busy)
        spinner(p, {r.x + 18, r.y + r.height / 2}, 6, std::fmod(nowSeconds(), 1.0), tok::white);
    text(p, label, busy ? r.adjusted(18, 0, 0, 0) : r, 13, 700, tok::white, Align::Center);
}

// Pages paint translated to the body; hits are recorded while painting.
class Base : public Page
{
public:
    void paint(ui::Painter &p, const RectF &body, Island &island) final
    {
        m_hits.clear();
        m_size = {body.width, body.height};
        p.save();
        p.translate({body.x, body.y});
        p.clip({0, 0, body.width, body.height});
        draw(p, m_size, island);
        // Hover state: the target under the pointer lights up (a halo on round and small
        // targets, a wash on rows); large areas (drop zones, whole cards) stay as they are.
        const int at = hoverTarget(island.hoverPoint(), island);
        if (at >= 0) {
            const RectF r = m_hits[size_t(at)].first;
            if (r.height <= 72 && r.width * r.height <= 0.3 * body.width * body.height) {
                const double radius = std::min({r.width, r.height}) / 2;
                p.fillRoundedRect(r, std::min(radius, 12.0),
                                  island.lightTone() ? tok::black.withAlpha(0.06) : tok::white.withAlpha(0.09));
            }
        }
        p.restore();
    }
    int hoverTarget(PointF pt, Island &) override
    {
        for (size_t i = m_hits.size(); i-- > 0;)
            if (m_hits[i].first.contains(pt))
                return int(i);
        return -1;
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
    SizeF m_size;
};

MprisPlayer *playerOf(Island &island)
{
    return island.player();
}

bool isPlaying(Island &island)
{
    MprisPlayer *pl = playerOf(island);
    return pl && pl->playbackStatus() == MprisPlayer::PlaybackStatus::Playing;
}

// ---------------------------------------------------------------------------
// Now Playing (ref-03): art, title + L badge, artist, equaliser, scrubber,
// transport; drawers for lyrics, the queue and the output picker.

class MediaPage : public Base
{
public:
    enum class Drawer { None, Lyrics, Queue, Output };

    SizeF size(Island &island) override
    {
        switch (m_drawer) {
        case Drawer::Lyrics:
            return {304, 324};
        case Drawer::Queue:
            return {304, 468};
        case Drawer::Output: {
            int n = 0;
            for (const auto &node : island.services().audio)
                n += node.media == "Audio/Sink";
            return {304, 163 + 12 + 40.0 * std::max(1, n)};
        }
        case Drawer::None:
            break;
        }
        return {304, 163};
    }
    bool animating(Island &island) override { return isPlaying(island) || island.services().lyricsFetching; }
    std::vector<RectF> liveRects(Island &) override
    {
        const double w = m_size.width, h = m_size.height;
        if (w <= 0)
            return {};
        // The equaliser, the scrubber row with its times, and the lyrics as they are sung.
        std::vector<RectF> out = {{w - 42, 30, 30, 20}, {0, 82, w, 20}};
        if (m_drawer == Drawer::Lyrics)
            out.push_back({0, 160, w, h - 160});
        return out;
    }
    void open(const std::string &arg) override
    {
        m_drawer = arg == "lyrics" ? Drawer::Lyrics : arg == "queue" ? Drawer::Queue : arg == "output" ? Drawer::Output
                                                                                                         : Drawer::None;
    }

    void move(PointF pt, Island &island) override
    {
        if (m_scrubbing)
            seekTo(pt.x, island);
    }
    void release(PointF pt, Island &island) override
    {
        if (m_scrubbing)
            seekTo(pt.x, island);
        m_scrubbing = false;
    }
    bool press(PointF pt, Island &island) override
    {
        if (m_scrub.contains(pt)) {
            m_scrubbing = true;
            seekTo(pt.x, island);
            return true;
        }
        return Base::press(pt, island);
    }
    bool scroll(double dy, Island &island) override
    {
        if (m_drawer == Drawer::Queue) {
            m_queueScroll = std::max(0.0, m_queueScroll + dy);
            island.refresh();
            return true;
        }
        return false;
    }

protected:
    void seekTo(double x, Island &island)
    {
        MprisPlayer *pl = playerOf(island);
        if (!pl || pl->lengthUs() <= 0)
            return;
        const double f = std::clamp((x - m_scrub.x) / m_scrub.width, 0.0, 1.0);
        pl->setPosition(int64_t(f * pl->lengthUs()));
        island.refresh();
    }

    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        MprisPlayer *pl = playerOf(island);
        Services &sv = island.services();
        if (!pl) {
            icon(p, "music-note-2-linear", {s.width / 2 - 14, 40, 28, 28}, sec(0.5));
            text(p, "Nothing playing", {0, 78, s.width, 20}, 14, 600, tok::text, Align::Center);
            text(p, "Play something in Music, a browser or any MPRIS player", {16, 98, s.width - 32, 18}, 11.5, 400,
                 sec(0.55), Align::Center);
            m_scrub = {};
            return;
        }
        {
            TimingScope t("m.art");
            paintArt(p, {16, 16, 52, 52}, 12, island);
        }
        TimingScope tHead("m.rest");
        const std::string title = pl->title().empty() ? pl->identity() : pl->title();
        const auto &lyr = sv.lyrics();
        const bool hasLyrics = !lyr.empty();
        double tw = std::min(textWidth(title, 15, 700), s.width - 80 - 60 - (hasLyrics ? 22 : 0));
        text(p, title, {80, 22, tw + 1, 20}, 15, 700, tok::text);
        if (hasLyrics) {
            const RectF badge {80 + tw + 7, 25, 15, 15};
            p.fillRoundedRect(badge, 3.5, m_drawer == Drawer::Lyrics ? tok::white : tok::white.withAlpha(0.9));
            text(p, "L", badge, 10, 800, tok::black, Align::Center);
            hit(badge.adjusted(-6, -6, 6, 6), [this] { toggle(Drawer::Lyrics); });
        }
        text(p, pl->artist().empty() ? pl->identity() : pl->artist(), {80, 43, s.width - 140, 18}, 13, 400, sec());
        paintEqualiser(p, {s.width - 16 - 22, 34, 22, 12}, isPlaying(island), musicAccent(island));

        // Scrubber.
        const double len = double(pl->lengthUs()) / 1e6, pos = std::clamp(double(pl->positionUs()) / 1e6, 0.0,
                                                                             len > 0 ? len : 1e9);
        const double y = 92;
        text(p, mmss(int64_t(pos)), {14, y - 8, 36, 16}, 11, 500, sec(0.7), Align::Left, true);
        text(p, len > 0 ? "−" + mmss(int64_t(len - pos)) : "--:--", {s.width - 54, y - 8, 40, 16}, 11, 500, sec(0.7),
             Align::Right, true);
        m_scrub = {54, y - 8, s.width - 108, 16};
        const RectF track {54, y - 4, s.width - 108, 8};
        p.fillRoundedRect(track, 4, tok::scrubTrack);
        if (len > 0)
            p.fillRoundedRect({track.x, track.y, std::max(8.0, track.width * pos / len), 8}, 4,
                              m_scrubbing ? tok::white : tok::scrubFill);

        std::vector<RectF> hits;
        paintTransport(p, 130, {0, 0, s.width, s.height}, island, hits);
        // hits: 0 queue, 1 prev, 2 play, 3 next, 4 output
        if (hits.size() == 5) {
            hit(hits[0], [this] { toggle(Drawer::Queue); });
            hit(hits[1], [pl] { pl->previous(); });
            hit(hits[2], [pl] { pl->playPause(); });
            hit(hits[3], [pl] { pl->next(); });
            hit(hits[4], [this, &island] {
                island.services().refreshAudio();
                toggle(Drawer::Output);
            });
        }
        if (m_drawer != Drawer::None)
            p.drawHorizontalLine(16, 158, s.width - 32, tok::white.withAlpha(0.08));
        TimingScope tDrawer("m.drawer");
        switch (m_drawer) {
        case Drawer::Lyrics:
            drawLyrics(p, {16, 166, s.width - 32, s.height - 180}, island);
            break;
        case Drawer::Queue:
            drawQueue(p, {12, 166, s.width - 24, s.height - 176}, island);
            break;
        case Drawer::Output:
            drawOutputs(p, {12, 170, s.width - 24, s.height - 176}, island);
            break;
        case Drawer::None:
            break;
        }
    }

    void toggle(Drawer d) { m_drawer = m_drawer == d ? Drawer::None : d; }

    void drawLyrics(ui::Painter &p, const RectF &r, Island &island)
    {
        Services &sv = island.services();
        MprisPlayer *pl = playerOf(island);
        const auto &lines = sv.lyrics();
        if (lines.empty()) {
            text(p, sv.lyricsFetching ? "Looking for lyrics…" : "No lyrics for this song", {r.x, r.y + 50, r.width, 20},
                 13, 600, sec(0.6), Align::Center);
            return;
        }
        const int64_t posMs = pl ? pl->positionUs() / 1000 : 0, lenMs = pl ? pl->lengthUs() / 1000 : 0;
        const int cur = currentLyricLine(lines, posMs);
        double y = r.y + 4;
        for (int i = std::max(0, cur - 1); i < int(lines.size()) && y < r.bottom() - 20; ++i) {
            const bool active = i == cur;
            const auto wrapped = wrap(lines[size_t(i)].text, r.width, active ? 17 : 15, 700, 2);
            for (const auto &w : wrapped) {
                const double h = active ? 24 : 21;
                if (active) {
                    const double prog = lyricLineProgress(lines, i, posMs, lenMs);
                    text(p, w, {r.x, y, r.width, h}, 17, 700, tok::white.withAlpha(0.35));
                    const size_t sung = lyricSungBytes(lines[size_t(i)], prog);
                    // The sung part of the line, brighter (only for the first wrapped row's span).
                    if (&w == &wrapped.front()) {
                        const std::string part = w.substr(0, std::min(sung, w.size()));
                        text(p, part, {r.x, y, r.width, h}, 17, 700, tok::white);
                    } else if (sung >= wrapped.front().size()) {
                        const std::string part = w.substr(0, std::min(sung - wrapped.front().size() - 1, w.size()));
                        text(p, part, {r.x, y, r.width, h}, 17, 700, tok::white);
                    }
                } else {
                    text(p, w, {r.x, y, r.width, h}, 15, 700, tok::white.withAlpha(i < cur ? 0.22 : 0.4));
                }
                y += h;
            }
            y += 6;
        }
        text(p, sv.lyricsSource == "lrclib" ? "Lyrics: LRCLIB" : "", {r.x, r.bottom() - 2, r.width, 14}, 10, 500,
             sec(0.35), Align::Right);
    }

    // The player's queue when it shares one (MPRIS TrackList), otherwise the
    // folder the track plays from, in the order a folder playlist runs.
    void drawQueue(ui::Painter &p, const RectF &r, Island &island)
    {
        MprisPlayer *pl = playerOf(island);
        const QueueList list = island.services().queue();
        const std::vector<QueueRow> &rows = list.rows;
        const std::string &heading = list.heading;
        text(p, heading, {r.x + 4, r.y, r.width, 18}, 12, 700, sec(0.55));
        if (rows.empty()) {
            text(p, "This player doesn't share its queue", {r.x, r.y + 60, r.width, 18}, 12.5, 500, sec(0.55),
                 Align::Center);
            return;
        }
        p.save();
        p.clip({r.x, r.y + 22, r.width, r.height - 22});
        const double rowH = 46;
        const double maxScroll = std::max(0.0, rows.size() * rowH - (r.height - 22));
        m_queueScroll = std::min(m_queueScroll, maxScroll);
        double y = r.y + 24 - m_queueScroll;
        for (const auto &row : rows) {
            const RectF rr {r.x, y, r.width, rowH - 4};
            if (row.current)
                p.fillRoundedRect(rr, 10, tok::white.withAlpha(0.08));
            const RectF art {rr.x + 6, rr.y + 5, 32, 32};
            if (const ui::RasterImage *img = row.art.empty() ? nullptr : picture(row.art, 96)) {
                p.save();
                p.clipRoundedRect(art, 6);
                drawCover(p, *img, art);
                p.restore();
            } else {
                p.fillRoundedRect(art, 6, tok::control);
                icon(p, "music-note-2-linear", art.adjusted(8, 8, -8, -8), sec(0.6));
            }
            text(p, row.title, {art.right() + 10, rr.y + (row.artist.empty() ? 12 : 5), rr.width - 90, 18}, 13, 600,
                 tok::text);
            if (!row.artist.empty())
                text(p, row.artist, {art.right() + 10, rr.y + 22, rr.width - 90, 16}, 11.5, 400, sec());
            if (row.current)
                paintEqualiser(p, {rr.right() - 30, rr.y + 15, 18, 11}, isPlaying(island), musicAccent(island));
            else if (pl && pl->hasTrackList())
                hit(rr, [pl, id = row.id] { pl->goTo(id); });
            y += rowH;
        }
        p.restore();
    }

    void drawOutputs(ui::Painter &p, const RectF &r, Island &island)
    {
        Services &sv = island.services();
        double y = r.y;
        int n = 0;
        for (const auto &node : sv.audio) {
            if (node.media != "Audio/Sink")
                continue;
            ++n;
            const RectF row {r.x, y, r.width, 36};
            if (node.isDefault)
                p.fillRoundedRect(row, 10, tok::white.withAlpha(0.08));
            icon(p, node.bluetooth ? "headphones-round-sound-linear" : "laptop-minimalistic-linear",
                 {row.x + 10, row.y + 8, 20, 20}, tok::text);
            text(p, node.name, {row.x + 40, row.y + 9, row.width - 80, 18}, 13, 600, tok::text);
            if (node.isDefault)
                icon(p, "check-circle-bold", {row.right() - 28, row.y + 9, 18, 18}, tok::selectBlue);
            else
                hit(row, [&sv, id = node.id] {
                    sv.setDefault(id);
                    sv.refreshAudio();
                });
            y += 40;
        }
        if (n == 0)
            text(p, sv.audioLoading ? "Looking for outputs…" : "No audio outputs", {r.x, r.y + 8, r.width, 18}, 12.5,
                 500, sec(0.55), Align::Center);
    }

    Drawer m_drawer = Drawer::None;
    RectF m_scrub;
    bool m_scrubbing = false;
    double m_queueScroll = 0;
};

// ---------------------------------------------------------------------------
// Calendar glance (ref-02): weekday, date and ISO week; the day's events as
// tinted cards; the month grid with today in red; quick add.

struct QuickAdd {
    bool active = false;
    std::string text;
    std::string error;
};

void paintMonth(ui::Painter &p, const RectF &r, int monthOffset, bool compact)
{
    time_t now = time(nullptr);
    std::tm today {};
    localtime_r(&now, &today);
    std::tm first = today;
    first.tm_mday = 1;
    first.tm_mon += monthOffset;
    first.tm_hour = 12;
    mktime(&first);
    static const char *names[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    text(p, names[first.tm_mon], {r.x, r.y, r.width, 16}, 12, 800, tok::red, Align::Right);
    const double cw = r.width / 7, top = r.y + 20, rh = compact ? 15 : 19;
    static const char *days[] = {"S", "M", "T", "W", "T", "F", "S"};
    for (int i = 0; i < 7; ++i)
        text(p, days[i], {r.x + i * cw, top, cw, 14}, 10.5, 700, i == 0 || i == 6 ? sec(0.45) : tok::text,
             Align::Center);
    std::tm probe = first;
    int dim = 31;
    for (; dim >= 28; --dim) {
        probe = first;
        probe.tm_mday = dim;
        mktime(&probe);
        if (probe.tm_mon == first.tm_mon)
            break;
    }
    int col = first.tm_wday, row = 0;
    for (int d = 1; d <= dim; ++d) {
        const RectF cell {r.x + col * cw, top + 16 + row * rh, cw, rh};
        const bool isToday = monthOffset == 0 && d == today.tm_mday;
        if (isToday) {
            const double s = std::min(cw, rh) + 1;
            p.fillEllipse({cell.x + (cw - s) / 2, cell.y + (rh - s) / 2, s, s}, tok::red);
        }
        text(p, std::to_string(d), cell, compact ? 10 : 11, 700,
             isToday ? tok::white : (col == 0 || col == 6) ? sec(0.45) : tok::text, Align::Center, true);
        if (++col == 7) {
            col = 0;
            ++row;
        }
    }
}

void paintEventCards(ui::Painter &p, const RectF &r, Island &island, double cardH, bool &any)
{
    // "Up Next" (iOS/macOS calendar widget): the events not over yet, the one in progress filled
    // to how far it has got; finished ones are counted, not listed, so the cards stay readable.
    time_t now = time(nullptr);
    std::tm tm {};
    localtime_r(&now, &tm);
    tm.tm_hour = 0;
    tm.tm_min = 0;
    tm.tm_sec = 0;
    const time_t dayStart = mktime(&tm);
    auto events = island.services().events(dayStart, dayStart + 86400);
    std::stable_sort(events.begin(), events.end(),
                     [](const CalendarEvent &a, const CalendarEvent &b) { return a.start < b.start; });
    any = !events.empty();
    const size_t fit = std::max<size_t>(1, size_t((r.height + 5) / (cardH + 5)));
    Agenda agenda = upNext(events, now, fit);
    // Room for the "earlier" line under the cards when it fits.
    const bool footer = agenda.done > 0 && !agenda.rows.empty() &&
                        r.y + agenda.rows.size() * (cardH + 5) + 14 <= r.bottom() + 2;
    p.save();
    p.clip(r);
    double y = r.y;
    for (size_t row = 0; row < agenda.rows.size(); ++row) {
        const CalendarEvent &e = events[agenda.rows[row]];
        const Color c = rgbOf(e.color);
        const RectF card {r.x, y, r.width, cardH};
        const bool current = int(row) == agenda.current;
        p.fillRoundedRect(card, 7, c.withAlpha(current ? 0.30 : 0.20));
        if (current && e.end > e.start) {
            const double f = std::clamp(double(now - e.start) / double(e.end - e.start), 0.0, 1.0);
            p.save();
            p.clipRoundedRect(card, 7);
            p.fillRect({card.x, card.y, card.width * f, cardH}, c.withAlpha(0.22));
            p.restore();
        }
        p.fillRoundedRect({card.x, card.y + 3, 3, cardH - 6}, 1.5, c);
        text(p, e.title, {card.x + 10, card.y + 3, card.width - 16, 16}, 12, 700, brighter(c, 0.72));
        text(p, agendaDetail(e, now, hhmm(e.start), hhmm(e.end)), {card.x + 10, card.y + cardH / 2 + 1, card.width - 16, 14},
             10.5, 600, current ? tok::white.withAlpha(0.92) : brighter(c, 0.55).withAlpha(0.9), Align::Left, true);
        y += cardH + 5;
    }
    if (footer) {
        const std::string more = std::to_string(agenda.done) + (agenda.done == 1 ? " earlier event" : " earlier events");
        text(p, more, {r.x + 2, y - 2, r.width - 4, 14}, 10.5, 600, sec(0.45));
    }
    p.restore();
    if (any && agenda.rows.empty()) {
        // Every event of the day is over.
        icon(p, "check-circle-linear", {r.x, r.y + 4, 16, 16}, tok::green);
        text(p, "No more events today", {r.x + 22, r.y + 3, r.width - 22, 18}, 12.5, 700, tok::text);
        const std::string done = std::to_string(agenda.done) + (agenda.done == 1 ? " event done" : " events done");
        text(p, done, {r.x + 22, r.y + 21, r.width - 22, 16}, 11, 500, sec(0.55));
    }
}

class CalendarPage : public Base
{
public:
    SizeF size(Island &) override { return {360, 200}; }
    std::string widgetIcon() const override { return "calendar-linear"; }
    bool wantsKeyboard(Island &) override { return m_add.active; }
    bool key(uint32_t key, const std::string &t, Island &island) override
    {
        if (!m_add.active)
            return false;
        if (key == kEscape) {
            m_add = {};
        } else if (key == kBackSpace) {
            popUtf8(m_add.text);
        } else if (key == kReturn || key == kKpEnter) {
            submit(island);
        } else if (!t.empty() && static_cast<unsigned char>(t[0]) >= 0x20) {
            m_add.text += t;
            m_add.error.clear();
        }
        island.refresh();
        return true;
    }

protected:
    void submit(Island &island)
    {
        std::string title;
        time_t start = 0, end = 0;
        time_t now = time(nullptr);
        if (!parseQuickAdd(m_add.text, now, title, start, end)) {
            m_add.error = "Try “Lunch 12:30-13:30”";
            return;
        }
        if (island.services().addEvent(title, start, end)) {
            island.toast("Added " + title, hhmm(start) + "–" + hhmm(end), "calendar-add-linear");
            m_add = {};
        } else {
            m_add.error = "Couldn't save the event";
        }
    }

    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        time_t now = time(nullptr);
        std::tm tm {};
        localtime_r(&now, &tm);
        static const char *wd[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
        double x = 16;
        x += text(p, wd[tm.tm_wday], {x, 14, 60, 20}, 15, 800, tok::red) + 6;
        x += text(p, std::to_string(tm.tm_mday), {x, 14, 40, 20}, 15, 800, tok::text) + 6;
        text(p, "W" + std::to_string(isoWeek(tm)), {x, 14, 50, 20}, 15, 800, tok::redMuted);
        const RectF plus {176 - 46, 15, 18, 18}, open {176 - 24, 15, 18, 18};
        circle(p, plus, "add-circle-linear", tok::control, tok::text, 12);
        circle(p, open, "maximize-square-minimalistic-linear", tok::control, tok::text, 10);
        hit(plus.adjusted(-4, -4, 4, 4), [this] { m_add = {true, {}, {}}; });
        hit(open.adjusted(-4, -4, 4, 4), [&island] {
            island.sources().run({"cutefish-calendar"});
            island.collapse();
        });

        const RectF list {16, 44, 160, s.height - 58};
        if (m_add.active) {
            p.fillRoundedRect({list.x, list.y, list.width, 30}, 8, tok::control);
            const std::string shown = m_add.text.empty() ? "Lunch 12:30-13:30" : m_add.text;
            const double w = text(p, shown, {list.x + 9, list.y + 7, list.width - 18, 16}, 12, 500,
                                  m_add.text.empty() ? sec(0.35) : tok::text);
            if (std::fmod(nowSeconds(), 1.0) < 0.6)
                p.fillRect({list.x + 9 + (m_add.text.empty() ? 0 : w) + 1, list.y + 7, 1.5, 16}, tok::selectBlue);
            text(p, m_add.error.empty() ? "Return to add · Esc to cancel" : m_add.error, {list.x, list.y + 36, list.width, 14},
                 10.5, 500, m_add.error.empty() ? sec(0.45) : tok::red);
        } else {
            bool any = false;
            paintEventCards(p, list, island, 32, any);
            if (!any) {
                text(p, "No events today", {list.x, list.y + 4, list.width, 18}, 13, 700, tok::text);
                text(p, "Press + to add one", {list.x, list.y + 22, list.width, 16}, 11, 500, sec(0.5));
            }
        }
        // Month grid with navigation.
        const RectF grid {196, 14, s.width - 212, s.height - 24};
        paintMonth(p, grid, m_month, false);
        const RectF prev {grid.x, grid.y, 16, 16}, next {grid.x + 20, grid.y, 16, 16};
        icon(p, "alt-arrow-left-linear", prev, sec(0.6));
        icon(p, "alt-arrow-right-linear", next, sec(0.6));
        hit(prev.adjusted(-4, -4, 4, 4), [this] { --m_month; });
        hit(next.adjusted(-4, -4, 4, 4), [this] { ++m_month; });
    }
    bool animating(Island &) override { return m_add.active; }

    QuickAdd m_add;
    int m_month = 0;
};

// ---------------------------------------------------------------------------
// Weather card (ref-05 right column): the sky's gradient, place, temperature,
// condition, high/low and the next hours.

void paintWeather(ui::Painter &p, const RectF &r, Island &island, bool large)
{
    const Weather w = island.services().weather();
    Color top = Color::rgb(0x2E7CF6), bottom = Color::rgb(0x76B4F9);
    if (w.present) {
        switch (weatherSky(w.code, w.day)) {
        case WeatherSky::Night:
            top = Color::rgb(0x0B1538);
            bottom = Color::rgb(0x2B3A6B);
            break;
        case WeatherSky::Rain:
            top = Color::rgb(0x4A5668);
            bottom = Color::rgb(0x7D8A9C);
            break;
        case WeatherSky::Day:
            break;
        }
    } else {
        top = Color::rgb(0x2C2C2E);
        bottom = Color::rgb(0x3A3A3C);
    }
    p.fillRoundedRect(r, large ? 18 : 14, ui::LinearGradient::vertical(r, top, bottom));
    const double pad = large ? 14 : 11;
    if (!w.present) {
        icon(p, "cloud-sun-linear", {r.x + r.width / 2 - 14, r.y + r.height / 2 - 26, 28, 28}, sec(0.7));
        text(p, "Weather unavailable", {r.x, r.y + r.height / 2 + 6, r.width, 16}, 12, 700, tok::text, Align::Center);
        text(p, "Set a place in Settings > Weather", {r.x + 6, r.y + r.height / 2 + 22, r.width - 12, 14}, 10, 500,
             sec(0.6), Align::Center);
        return;
    }
    const double small = large ? 12 : 10.5;
    double x = r.x + pad;
    x += text(p, w.place.empty() ? "Here" : w.place, {x, r.y + pad - 2, r.width * 0.6, 16}, small, 700, tok::white);
    icon(p, weatherIcon(w.code, w.day), {r.right() - pad - 16, r.y + pad - 2, 16, 16}, tok::white);
    char t[16];
    snprintf(t, sizeof t, "%.0f°", w.temperature);
    text(p, t, {r.x + pad - 2, r.y + pad + 12, 90, large ? 40 : 32}, large ? 36 : 28, 300, tok::white);
    char hl[48];
    snprintf(hl, sizeof hl, "H:%.0f° L:%.0f°", w.high, w.low);
    text(p, weatherCondition(w.code), {r.x + r.width * 0.42, r.y + pad + 16, r.width * 0.58 - pad, 14}, small - 1, 700,
         tok::white, Align::Right);
    text(p, hl, {r.x + r.width * 0.42, r.y + pad + 30, r.width * 0.58 - pad, 14}, small - 1, 600, tok::white.withAlpha(0.85),
         Align::Right, true);
    const size_t n = std::min<size_t>(4, w.hours.size());
    const double colW = (r.width - 2 * pad) / 4, hy = r.bottom() - (large ? 54 : 44);
    for (size_t i = 0; i < n; ++i) {
        const auto &h = w.hours[i];
        const double cx = r.x + pad + i * colW;
        text(p, i == 0 ? "Now" : two(h.hour), {cx, hy, colW, 12}, small - 2, 600, tok::white.withAlpha(0.8), Align::Center,
             true);
        icon(p, weatherIcon(h.code, h.day), {cx + colW / 2 - 7, hy + 14, 14, 14}, tok::white);
        snprintf(t, sizeof t, "%.0f°", h.temperature);
        text(p, t, {cx, hy + 30, colW, 12}, small - 1, 700, tok::white, Align::Center, true);
    }
    if (n == 0)
        text(p, "No hourly forecast", {r.x, hy + 14, r.width, 14}, small - 1, 500, tok::white.withAlpha(0.7), Align::Center);
}

class WeatherPage : public Base
{
public:
    SizeF size(Island &) override { return {330, 172}; }
    std::string widgetIcon() const override { return "sun-linear"; }

protected:
    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        paintWeather(p, {10, 10, s.width - 20, s.height - 20}, island, true);
    }
};

// ---------------------------------------------------------------------------
// Pomodoro (ref-24): Focus / Break, a ruler of minutes to drag, Start, sound,
// auto-break and the big countdown.

class PomodoroPage : public Base
{
public:
    SizeF size(Island &) override { return {410, 176}; }
    std::string widgetIcon() const override { return "stopwatch-linear"; }
    bool animating(Island &island) override { return island.services().pomodoro.running || m_dragging; }
    bool press(PointF pt, Island &island) override
    {
        if (m_ruler.contains(pt) && !island.services().pomodoro.running) {
            m_dragging = true;
            m_dragX = pt.x;
            m_dragStart = minutes(island);
            return true;
        }
        return Base::press(pt, island);
    }
    void move(PointF pt, Island &island) override
    {
        if (!m_dragging)
            return;
        const int m = std::clamp(int(std::lround(m_dragStart - (pt.x - m_dragX) / kPerMinute)), 1, 90);
        setMinutes(island, m);
        island.refresh();
    }
    void release(PointF, Island &) override { m_dragging = false; }
    bool scroll(double dy, Island &island) override
    {
        if (island.services().pomodoro.running)
            return false;
        setMinutes(island, std::clamp(minutes(island) + (dy > 0 ? 1 : -1), 1, 90));
        island.refresh();
        return true;
    }

protected:
    static constexpr double kPerMinute = 9; // px per minute on the ruler

    int minutes(Island &island)
    {
        auto &pm = island.services().pomodoro;
        return pm.breakMode ? pm.breakMinutes : pm.focusMinutes;
    }
    void setMinutes(Island &island, int m)
    {
        auto &pm = island.services().pomodoro;
        (pm.breakMode ? pm.breakMinutes : pm.focusMinutes) = m;
    }

    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        Services &sv = island.services();
        auto &pm = sv.pomodoro;
        const Color accent = pm.breakMode ? tok::green : tok::amber;
        // Mode pills.
        const RectF focus {16, 14, 66, 26}, brk {88, 14, 66, 26};
        capsule(p, focus, pm.breakMode ? tok::control : tok::amber.withAlpha(0.22));
        text(p, "Focus", focus, 13, 700, pm.breakMode ? sec(0.6) : tok::amber, Align::Center);
        capsule(p, brk, pm.breakMode ? tok::green.withAlpha(0.22) : tok::control);
        text(p, "Break", brk, 13, 700, pm.breakMode ? tok::green : sec(0.6), Align::Center);
        if (!pm.running) {
            hit(focus, [&pm] { pm.breakMode = false; });
            hit(brk, [&pm] { pm.breakMode = true; });
        }
        // Ruler: the value under the centre pointer.
        const double value = pm.running ? pm.remaining() / 60.0 : minutes(island);
        const double cx = s.width / 2;
        m_ruler = {16, 46, s.width - 32, 56};
        p.save();
        p.clip(m_ruler);
        const int first = int(std::floor(value - cx / kPerMinute)) - 1, last = int(std::ceil(value + cx / kPerMinute)) + 1;
        for (int m = std::max(0, first); m <= last; ++m) {
            const double x = cx + (m - value) * kPerMinute;
            const double fade = std::clamp(1 - std::abs(x - cx) / (s.width / 2), 0.08, 1.0);
            const bool major = m % 5 == 0;
            p.fillRoundedRect({x - 1, 68 + (major ? 0 : 5), 2, major ? 20.0 : 12.0}, 1, accent.withAlpha(fade));
            if (major)
                text(p, std::to_string(m), {x - 16, 48, 32, 14}, 11, 700, tok::white.withAlpha(fade * 0.8), Align::Center,
                     true);
        }
        p.restore();
        ui::Path tri;
        tri.addPolygon({{cx - 5, 98}, {cx + 5, 98}, {cx, 91}});
        p.fillPath(tri, accent);
        // Start / stop, sound, auto-break, countdown.
        const RectF start {16, 120, 120, 40};
        capsule(p, start, accent.withAlpha(0.22));
        text(p, pm.running ? "Stop" : (pm.breakMode ? "Start Break" : "Start Timer"), start, 14, 700, accent, Align::Center);
        hit(start, [&sv] { sv.pomodoro.running ? sv.stopPomodoro() : sv.startPomodoro(); });
        const RectF sound {144, 120, 40, 40}, autob {192, 120, 40, 40};
        circle(p, sound, pm.sound ? "bell-linear" : "bell-off-linear", tok::control, pm.sound ? tok::text : sec(0.5), 18);
        hit(sound, [&pm] { pm.sound = !pm.sound; });
        circle(p, autob, "restart-linear", pm.autoBreak ? accent.withAlpha(0.22) : tok::control,
               pm.autoBreak ? accent : sec(0.5), 18);
        hit(autob, [&pm] { pm.autoBreak = !pm.autoBreak; });
        const int secs = pm.running ? pm.remaining() : minutes(island) * 60;
        text(p, two(secs / 60) + ":" + two(secs % 60), {s.width - 170, 116, 154, 46}, 40, 600, accent, Align::Right, true);
    }

    RectF m_ruler;
    bool m_dragging = false;
    double m_dragX = 0;
    int m_dragStart = 25;
};

// ---------------------------------------------------------------------------
// Shelf (ref-12): files parked for later, with zip, new folder, compress,
// select all, drag out, clear; tracked folders pulse in.

class ShelfPage : public Base
{
public:
    SizeF size(Island &) override { return {600, 190}; }
    bool accepts(const std::vector<std::string> &mimes) override
    {
        return std::find(mimes.begin(), mimes.end(), "text/uri-list") != mimes.end();
    }
    void dropped(const std::vector<std::string> &paths, PointF, Island &island) override
    {
        island.services().shelfAdd(paths);
        island.toast("Added to Shelf", std::to_string(paths.size()) + (paths.size() == 1 ? " item" : " items"),
                     "inbox-archive-linear");
    }
    bool dragStart(PointF pt, Island &island, ui::DragSource &source) override
    {
        for (const auto &[r, path] : m_cards) {
            if (!r.contains(pt))
                continue;
            std::vector<std::string> paths;
            if (m_selected.count(path))
                paths.assign(m_selected.begin(), m_selected.end());
            else
                paths.push_back(path);
            std::string uris;
            for (const auto &q : paths)
                uris += base::url::fromLocalFile(q) + "\r\n";
            source.mimeTypes = {"text/uri-list"};
            source.data = [uris](const std::string &) { return uris; };
            source.actions = ui::CopyAction;
            (void)island;
            return true;
        }
        return false;
    }
    bool scroll(double dy, Island &island) override
    {
        m_scroll = std::max(0.0, m_scroll + dy);
        island.refresh();
        return true;
    }
    bool animating(Island &island) override { return !island.services().pulse.empty() || island.services().busy; }

protected:
    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        Services &sv = island.services();
        const auto items = sv.shelf();
        m_cards.clear();
        for (auto it = m_selected.begin(); it != m_selected.end();) {
            const bool present = std::any_of(items.begin(), items.end(), [&](const ShelfItem &i) { return i.path == *it; });
            it = present ? std::next(it) : m_selected.erase(it);
        }
        std::vector<std::string> targets(m_selected.begin(), m_selected.end());
        if (targets.empty())
            for (const auto &i : items)
                targets.push_back(i.path);
        // Toolbar.
        const RectF zip {16, 14, 34, 34}, folder {56, 14, 34, 34}, compress {96, 14, 34, 34}, all {136, 14, 34, 34};
        const RectF clear {s.width - 50, 14, 34, 34};
        const bool none = items.empty();
        const Color fg = none ? sec(0.3) : tok::text;
        circle(p, zip, "zip-file-linear", tok::control, fg, 17);
        circle(p, folder, "add-folder-linear", tok::control, fg, 17);
        circle(p, compress, "minimize-square-minimalistic-linear", tok::control, fg, 16);
        const bool allSel = !none && m_selected.size() == items.size();
        circle(p, all, "check-circle-linear", allSel ? tok::selectBlue : tok::control, fg, 18);
        circle(p, clear, "trash-bin-minimalistic-linear", tok::control, fg, 17);
        if (!none) {
            hit(zip, [&sv, targets] { sv.shelfZip(targets); });
            hit(folder, [&sv, targets] { sv.shelfNewFolder(targets); });
            hit(compress, [&sv, targets] { sv.shelfCompress(targets); });
            hit(all, [this, items, allSel] {
                m_selected.clear();
                if (!allSel)
                    for (const auto &i : items)
                        m_selected.insert(i.path);
            });
            hit(clear, [this, &sv] {
                if (m_selected.empty())
                    sv.shelfClear();
                else
                    sv.shelfRemove(std::vector<std::string>(m_selected.begin(), m_selected.end()));
                m_selected.clear();
            });
        }
        text(p, sv.busy ? sv.busyWhat : none ? "" : std::to_string(items.size()) + (items.size() == 1 ? " item" : " items"),
             {180, 22, s.width - 240, 18}, 12, 600, sec(0.5), Align::Right);
        if (none) {
            dashedRoundedRect(p, {16, 60, s.width - 32, s.height - 76}, 16, tok::white.withAlpha(0.25));
            icon(p, "inbox-archive-linear", {s.width / 2 - 14, 86, 28, 28}, sec(0.55));
            text(p, "Drop files here to keep them handy", {16, 122, s.width - 32, 18}, 13, 700, tok::text, Align::Center);
            text(p, "Drag them out again into any app", {16, 140, s.width - 32, 16}, 11.5, 500, sec(0.5), Align::Center);
            return;
        }
        // Cards.
        const double cw = 132, gap = 10, top = 58;
        const double maxScroll = std::max(0.0, items.size() * (cw + gap) - (s.width - 32));
        m_scroll = std::min(m_scroll, maxScroll);
        p.save();
        p.clip({8, top - 2, s.width - 16, s.height - top});
        double x = 16 - m_scroll;
        for (const auto &it : items) {
            const RectF card {x, top, cw, 120};
            x += cw + gap;
            if (card.right() < 0 || card.x > s.width)
                continue;
            const bool sel = m_selected.count(it.path) > 0;
            const bool pulsing = std::find(sv.pulse.begin(), sv.pulse.end(), it.path) != sv.pulse.end();
            if (sel)
                p.fillRoundedRect(card, 14, tok::selectBlue);
            else if (pulsing)
                p.fillRoundedRect(card, 14, tok::selectBlue.withAlpha(0.18 + 0.12 * std::sin(nowSeconds() * 6)));
            const RectF thumb {card.x + 16, card.y + 8, cw - 32, 62};
            const std::string ext = fs::path(it.path).extension().string();
            const bool pic = !it.dims.empty();
            if (pic) {
                if (const ui::RasterImage *img = picture(it.path, 256)) {
                    p.save();
                    p.clipRoundedRect(thumb, 6);
                    drawCover(p, *img, thumb);
                    p.restore();
                }
            } else {
                const std::string g = it.folder ? "folder-linear"
                                      : ext == ".pdf" || ext == ".md" || ext == ".txt" ? "file-text-linear"
                                      : ext == ".zip"                                  ? "zip-file-linear"
                                                                                       : "document-linear";
                icon(p, g, {thumb.x + thumb.width / 2 - 24, thumb.y + 7, 48, 48}, sel ? tok::white : sec(0.85));
                if (!it.folder && ext.size() > 1) {
                    std::string up = ext.substr(1);
                    std::transform(up.begin(), up.end(), up.begin(), ::toupper);
                    text(p, up, {thumb.x, thumb.y + 36, thumb.width, 12}, 8.5, 800, sel ? tok::white : sec(0.7), Align::Center);
                }
            }
            text(p, fs::path(it.path).filename().string(), {card.x + 8, card.y + 76, cw - 16, 18}, 12.5, 700, tok::text,
                 Align::Center);
            const std::string meta = it.folder ? "Folder" : humanBytes(double(it.size)) + (pic ? " · " + it.dims : "");
            text(p, meta, {card.x + 6, card.y + 95, cw - 12, 15}, 10.5, 500, sel ? tok::white.withAlpha(0.85) : sec(0.55),
                 Align::Center, true);
            m_cards.emplace_back(card, it.path);
            hit(card, [this, path = it.path] {
                if (!m_selected.erase(path))
                    m_selected.insert(path);
            });
        }
        p.restore();
    }

    std::set<std::string> m_selected;
    std::vector<std::pair<RectF, std::string>> m_cards;
    double m_scroll = 0;
};

// ---------------------------------------------------------------------------
// Clipboard (ag-refs): the shell's history as cards with filters, pins and an
// incognito switch.

bool isLink(const std::string &s)
{
    return s.rfind("http://", 0) == 0 || s.rfind("https://", 0) == 0 || s.rfind("www.", 0) == 0;
}
bool isColour(const std::string &s)
{
    if (s.size() != 7 && s.size() != 4)
        return false;
    if (s[0] != '#')
        return false;
    return std::all_of(s.begin() + 1, s.end(), [](char c) { return isxdigit(static_cast<unsigned char>(c)); });
}
uint32_t colourOf(const std::string &s)
{
    std::string h = s.substr(1);
    if (h.size() == 3)
        h = {h[0], h[0], h[1], h[1], h[2], h[2]};
    return uint32_t(std::stoul(h, nullptr, 16));
}

class ClipboardPage : public Base
{
public:
    SizeF size(Island &) override { return {664, 228}; }
    std::string widgetIcon() const override { return "clipboard-text-linear"; }
    bool scroll(double dy, Island &island) override
    {
        m_scroll = std::max(0.0, m_scroll + dy);
        island.refresh();
        return true;
    }

protected:
    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        Services &sv = island.services();
        static const char *filters[] = {"All", "Text", "Links", "Colours", "Pinned"};
        double x = 16;
        for (int i = 0; i < 5; ++i) {
            const double w = textWidth(filters[i], 12.5, 700) + 24;
            const RectF r {x, 14, w, 28};
            capsule(p, r, i == m_filter ? tok::white : tok::control);
            text(p, filters[i], r, 12.5, 700, i == m_filter ? tok::black : tok::text, Align::Center);
            hit(r, [this, i] {
                m_filter = i;
                m_scroll = 0;
            });
            x += w + 6;
        }
        const RectF incog {s.width - 50, 11, 34, 34};
        circle(p, incog, sv.incognito ? "eye-closed-linear" : "eye-linear", sv.incognito ? tok::purple.withAlpha(0.3) : tok::control,
               sv.incognito ? tok::purple : tok::text, 18);
        hit(incog, [&sv, &island] {
            sv.incognito = !sv.incognito;
            island.toast(sv.incognito ? "Incognito on" : "Incognito off",
                         sv.incognito ? "New copies aren't shown here" : "Copies show here again", "eye-linear");
        });
        // Entries.
        std::vector<std::string> history = island.sources().clipboard ? island.sources().clipboard() : std::vector<std::string> {};
        const auto pins = sv.pins();
        struct Entry {
            std::string text;
            int row;
            bool pinned;
        };
        std::vector<Entry> entries;
        if (m_filter == 4) {
            for (const auto &pin : pins) {
                const auto it = std::find(history.begin(), history.end(), pin);
                entries.push_back({pin, it == history.end() ? -1 : int(it - history.begin()), true});
            }
        } else if (!sv.incognito) {
            for (size_t i = 0; i < history.size(); ++i) {
                const auto &h = history[i];
                const bool keep = m_filter == 0 || (m_filter == 1 && !isLink(h) && !isColour(h)) ||
                                  (m_filter == 2 && isLink(h)) || (m_filter == 3 && isColour(h));
                if (keep)
                    entries.push_back({h, int(i), std::find(pins.begin(), pins.end(), h) != pins.end()});
            }
        }
        const RectF area {16, 54, s.width - 32, s.height - 68};
        if (entries.empty()) {
            dashedRoundedRect(p, area, 16, tok::white.withAlpha(0.2));
            const std::string msg = sv.incognito      ? "Incognito: the history is hidden"
                                    : m_filter == 4  ? "Nothing pinned yet"
                                    : history.empty() ? "Copy something and it shows up here"
                                                      : "Nothing of this kind copied";
            icon(p, "clipboard-text-linear", {s.width / 2 - 13, area.y + 40, 26, 26}, sec(0.5));
            text(p, msg, {area.x, area.y + 74, area.width, 18}, 13, 700, tok::text, Align::Center);
            return;
        }
        const double cw = 150, gap = 10;
        m_scroll = std::min(m_scroll, std::max(0.0, entries.size() * (cw + gap) - area.width));
        p.save();
        p.clip(area);
        double cx = area.x - m_scroll;
        for (const auto &e : entries) {
            const RectF card {cx, area.y, cw, area.height};
            cx += cw + gap;
            if (card.right() < area.x || card.x > area.right())
                continue;
            p.fillRoundedRect(card, 14, tok::control);
            const std::string kind = isLink(e.text) ? "Link" : isColour(e.text) ? "Colour" : "Text";
            text(p, kind, {card.x + 12, card.y + 10, 80, 14}, 10.5, 800,
                 kind == "Link" ? tok::selectBlue : kind == "Colour" ? tok::amber : sec(0.55));
            const RectF pin {card.right() - 30, card.y + 6, 22, 22};
            icon(p, e.pinned ? "pin-bold" : "pin-linear", pin.adjusted(3, 3, -3, -3), e.pinned ? tok::amber : sec(0.5));
            if (kind == "Colour") {
                p.fillRoundedRect({card.x + 12, card.y + 34, cw - 24, 64}, 10, rgbOf(colourOf(e.text)));
                text(p, e.text, {card.x + 12, card.y + 106, cw - 24, 18}, 13, 700, tok::text, Align::Left, true);
            } else {
                double y = card.y + 32;
                for (const auto &l : wrap(e.text, cw - 24, 12, 500, 6)) {
                    text(p, l, {card.x + 12, y, cw - 24, 16}, 12, 500, kind == "Link" ? tok::selectBlue.lighter(1.3) : tok::text);
                    y += 16;
                }
            }
            if (e.row >= 0)
                hit(card, [&island, row = e.row, t = e.text] {
                    if (island.sources().copyClipboard)
                        island.sources().copyClipboard(row);
                    island.toast("Copied", t.size() > 40 ? t.substr(0, 40) + "…" : t, "clipboard-text-linear");
                });
            hit(pin.adjusted(-4, -4, 4, 4), [&sv, t = e.text] { sv.togglePin(t); });
        }
        p.restore();
    }

    int m_filter = 0;
    double m_scroll = 0;
};

// ---------------------------------------------------------------------------
// Quick note (~/Notes/Quick Note.md), typed straight into the island.

class NotesPage : public Base
{
public:
    SizeF size(Island &) override { return {420, 200}; }
    std::string widgetIcon() const override { return "notes-linear"; }
    bool wantsKeyboard(Island &) override { return m_editing; }
    bool animating(Island &) override { return m_editing; }
    bool key(uint32_t key, const std::string &t, Island &island) override
    {
        if (!m_editing)
            return false;
        Services &sv = island.services();
        if (key == kEscape) {
            m_editing = false;
            sv.saveNote();
        } else if (key == kBackSpace) {
            popUtf8(sv.noteText);
        } else if (key == kReturn || key == kKpEnter) {
            sv.noteText += "\n";
        } else if (!t.empty() && static_cast<unsigned char>(t[0]) >= 0x20) {
            sv.noteText += t;
        } else {
            return false;
        }
        island.refresh();
        return true;
    }

protected:
    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        Services &sv = island.services();
        icon(p, "notes-linear", {16, 15, 18, 18}, tok::amber);
        text(p, "Quick Note", {40, 15, 200, 18}, 14, 700, tok::text);
        const RectF save {s.width - 82, 12, 66, 26};
        capsule(p, save, m_editing ? tok::amber.withAlpha(0.22) : tok::control);
        text(p, m_editing ? "Done" : "Edit", save, 12.5, 700, m_editing ? tok::amber : tok::text, Align::Center);
        hit(save, [this, &sv, &island] {
            if (m_editing) {
                sv.saveNote();
                island.toast("Note saved", "~/Notes/Quick Note.md", "notes-linear");
            }
            m_editing = !m_editing;
        });
        const RectF area {16, 48, s.width - 32, s.height - 62};
        p.fillRoundedRect(area, 12, m_editing ? tok::control : tok::white.withAlpha(0.05));
        if (sv.noteText.empty() && !m_editing) {
            text(p, "Click Edit and start typing", {area.x, area.y + area.height / 2 - 9, area.width, 18}, 13, 600, sec(0.5),
                 Align::Center);
        } else {
            auto lines = wrap(sv.noteText, area.width - 24, 13, 500, 100);
            const size_t visible = size_t((area.height - 16) / 18);
            const size_t start = lines.size() > visible ? lines.size() - visible : 0;
            double y = area.y + 8;
            double lastW = 0;
            for (size_t i = start; i < lines.size(); ++i) {
                lastW = text(p, lines[i], {area.x + 12, y, area.width - 24, 18}, 13, 500, tok::text);
                y += 18;
            }
            if (m_editing && std::fmod(nowSeconds(), 1.0) < 0.6) {
                const bool newline = !sv.noteText.empty() && sv.noteText.back() == '\n';
                p.fillRect({area.x + 12 + (newline ? 0 : lastW) + 1, newline ? y : y - 18 + 1, 1.5, 16}, tok::amber);
            }
        }
        if (!m_editing)
            hit(area, [this] { m_editing = true; });
    }
    bool m_editing = false;
};

// ---------------------------------------------------------------------------
// System: CPU, memory, GPU and temperature rings from /proc and /sys.

class SystemPage : public Base
{
public:
    SizeF size(Island &) override { return {420, 170}; }
    std::string widgetIcon() const override { return "cpu-linear"; }
    bool animating(Island &) override { return true; }

protected:
    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        Services &sv = island.services();
        const double t = nowSeconds();
        if (t - m_sampled > 1) {
            sv.sampleStats();
            m_sampled = t;
        }
        const auto &st = sv.stats;
        struct Ring {
            const char *name;
            double value;
            std::string label;
            Color color;
        };
        char buf[32];
        std::vector<Ring> rings;
        snprintf(buf, sizeof buf, "%.0f%%", st.cpu * 100);
        rings.push_back({"CPU", st.cpu, buf, tok::green});
        snprintf(buf, sizeof buf, "%.0f%%", st.memTotal > 0 ? st.mem / st.memTotal * 100 : 0);
        rings.push_back({"Memory", st.memTotal > 0 ? st.mem / st.memTotal : 0, buf, tok::tileBlue});
        if (st.gpu >= 0) {
            snprintf(buf, sizeof buf, "%.0f%%", st.gpu * 100);
            rings.push_back({"GPU", st.gpu, buf, tok::purple});
        } else {
            rings.push_back({"GPU", -1, "—", tok::purple});
        }
        if (st.temp >= 0) {
            snprintf(buf, sizeof buf, "%.0f°", st.temp);
            rings.push_back({"Temp", std::clamp(st.temp / 100, 0.0, 1.0), buf, tok::orange});
        } else {
            rings.push_back({"Temp", -1, "—", tok::orange});
        }
        const double cw = (s.width - 32) / rings.size();
        for (size_t i = 0; i < rings.size(); ++i) {
            const PointF c {16 + cw * (i + 0.5), 70};
            ringArc(p, c, 34, 6, std::max(0.0, rings[i].value), rings[i].color, rings[i].color.withAlpha(0.2));
            text(p, rings[i].label, {c.x - 34, c.y - 10, 68, 20}, 16, 700, tok::text, Align::Center, true);
            text(p, rings[i].name, {c.x - 50, 116, 100, 16}, 12, 700, sec(0.6), Align::Center);
        }
        text(p, st.memTotal > 0 ? humanBytes(st.mem) + " of " + humanBytes(st.memTotal) + " memory in use" : "",
             {16, 140, s.width - 32, 16}, 11, 500, sec(0.45), Align::Center, true);
    }
    double m_sampled = 0;
};

// ---------------------------------------------------------------------------
// Storage / cleaner (ref-17): used of total, a dot matrix by category, the
// caches the cleaner can clear and the apps to drop on it.

class StoragePage : public Base
{
public:
    SizeF size(Island &) override { return {446, 279}; }
    std::string widgetIcon() const override { return "ssd-round-linear"; }
    bool animating(Island &island) override { return island.services().storageMeasuring || island.services().busy; }
    bool accepts(const std::vector<std::string> &mimes) override
    {
        return std::find(mimes.begin(), mimes.end(), "text/uri-list") != mimes.end();
    }
    void dropped(const std::vector<std::string> &paths, PointF, Island &island) override
    {
        // An app dropped from the Dock or Launchpad: its .desktop file -> package -> remove (asks for a password).
        for (const auto &path : paths) {
            if (path.size() < 8 || path.substr(path.size() - 8) != ".desktop") {
                island.toast("Only apps can be dropped here", fs::path(path).filename().string(), "danger-triangle-bold");
                continue;
            }
            runAsync({"dpkg-query", "-S", path}, [&island, path](int code, std::string out) {
                const auto colon = out.find(':');
                if (code != 0 || colon == std::string::npos) {
                    island.toast("Not from a package", fs::path(path).stem().string(), "danger-triangle-bold");
                    return;
                }
                const std::string pkg = out.substr(0, colon);
                island.toast("Removing " + pkg, "Asks for your password", "trash-bin-minimalistic-linear");
                runAsync({"pkexec", "apt-get", "remove", "-y", pkg}, [&island, pkg](int c, std::string) {
                    island.toast(c == 0 ? "Removed " + pkg : "Couldn't remove " + pkg, "",
                                 c == 0 ? "check-circle-bold" : "danger-triangle-bold");
                });
            });
        }
    }

protected:
    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        Services &sv = island.services();
        sv.measureStorage();
        const auto &st = sv.storage;
        if (st.total <= 0) {
            text(p, "Measuring storage…", {0, s.height / 2 - 10, s.width, 20}, 14, 700, tok::text, Align::Center);
            return;
        }
        text(p, humanBytes(st.used), {18, 16, 220, 28}, 24, 800, tok::text, Align::Left, true);
        text(p, humanBytes(st.avail) + " available", {18, 46, 220, 16}, 12, 600, sec(0.55), Align::Left, true);
        text(p, "of " + humanBytes(st.total), {s.width - 220, 20, 160, 16}, 12, 600, sec(0.55), Align::Right, true);
        const RectF refresh {s.width - 52, 12, 34, 34};
        circle(p, refresh, "restart-linear", tok::control, sv.storageMeasuring ? sec(0.4) : tok::text, 17);
        hit(refresh, [&sv] { sv.measureStorage(true); });
        // Dot matrix: 5 rows; each dot is a share of the disk.
        const int rows = 5;
        const double dot = 5, gap = 2.6;
        const int cols = int((s.width - 36 + gap) / (dot + gap));
        const int n = rows * cols;
        const double reclaim = st.caches + st.trash + st.apt + st.thumbnails;
        const int appsN = int(std::round(st.apps / st.total * n));
        const int reclaimN = std::max(reclaim > 0 ? 1 : 0, int(std::round(reclaim / st.total * n)));
        const int usedN = int(std::round(st.used / st.total * n));
        for (int i = 0; i < n; ++i) {
            const int col = i / rows, row = i % rows;
            Color c = tok::white.withAlpha(0.14);
            if (i < appsN)
                c = tok::tileBlue;
            else if (i < appsN + reclaimN)
                c = tok::orange;
            else if (i < usedN)
                c = tok::white.withAlpha(0.72);
            p.fillRoundedRect({18 + col * (dot + gap), 74 + row * (dot + gap), dot, dot}, 1.5, c);
        }
        // Legend.
        struct Item {
            const char *glyph;
            Color color;
            std::string label;
        };
        const Item legend[] = {{"widget-4-linear", tok::tileBlue, "Apps " + humanBytes(st.apps)},
                               {"layers-linear", tok::orange, "Reclaimable " + humanBytes(reclaim)},
                               {"settings-linear", tok::white.withAlpha(0.72),
                                "Other " + humanBytes(std::max(0.0, st.used - st.apps - reclaim))}};
        double x = 18;
        for (const auto &it : legend) {
            icon(p, it.glyph, {x, 124, 16, 16}, it.color);
            x += 22 + text(p, it.label, {x + 22, 124, 160, 16}, 11.5, 600, sec(0.75), Align::Left, true) + 14;
        }
        if (sv.storageMeasuring)
            spinner(p, {s.width - 26, 132}, 7, std::fmod(nowSeconds(), 1.0), sec(0.6));
        // Reclaimable rows.
        struct Row {
            const char *name;
            double bytes;
            const char *what;
        };
        const Row list[] = {{"Caches", st.caches, "cache"}, {"Thumbnails", st.thumbnails, "thumbnails"},
                            {"Trash", st.trash, "trash"},  {"Package downloads", st.apt, "apt"}};
        double y = 152;
        for (const auto &r : list) {
            text(p, r.name, {18, y, 200, 16}, 12.5, 600, tok::text);
            text(p, humanBytes(r.bytes), {s.width - 160, y, 142, 16}, 12.5, 600, sec(0.6), Align::Right, true);
            y += 19;
        }
        text(p, "Drop an app to uninstall", {18, s.height - 38, 240, 18}, 13, 600, sec(0.55));
        const RectF clean {s.width - 92, s.height - 50, 34, 34}, trash {s.width - 52, s.height - 50, 34, 34};
        circle(p, clean, "magic-stick-3-linear", tok::tealBg, tok::teal, 17);
        circle(p, trash, "trash-bin-minimalistic-linear", tok::control, tok::text, 17);
        hit(clean, [&sv, &island, reclaim] {
            const std::string h = home();
            runAsync({"sh", "-c",
                      "rm -rf \"$1\"/.cache/thumbnails/* \"$1\"/.cache/nexiloop/art/* 2>/dev/null; "
                      "find \"$1\"/.cache -mindepth 1 -maxdepth 1 ! -name nexiloop ! -name fontconfig "
                      "-exec rm -rf {} + 2>/dev/null; true",
                      "sh", h},
                     [&sv, &island, reclaim](int, std::string) {
                         sv.measureStorage(true);
                         island.toast("Cleaned caches", "Up to " + humanBytes(reclaim) + " freed", "magic-stick-3-linear");
                     });
        });
        hit(trash, [&sv, &island] {
            runAsync({"sh", "-c", "rm -rf \"$1\"/.local/share/Trash/files/* \"$1\"/.local/share/Trash/info/* 2>/dev/null; true",
                      "sh", home()},
                     [&sv, &island](int, std::string) {
                         sv.measureStorage(true);
                         island.toast("Emptied the Trash", "", "trash-bin-minimalistic-linear");
                     });
        });
    }
};

// ---------------------------------------------------------------------------
// Mixer (ref-20): output and input devices, then each app's stream as a
// capsule slider with a unity tick.

class AudioPage : public Base
{
public:
    SizeF size(Island &island) override
    {
        Services &sv = island.services();
        int n = 0;
        for (const auto &node : sv.audio)
            n += node.media == "Stream/Output/Audio";
        return {420, 86 + 45.0 * std::max(1, n)};
    }
    bool animating(Island &island) override { return island.services().audioLoading; }
    void move(PointF pt, Island &island) override
    {
        if (m_dragging)
            setFrom(pt.x, island);
    }
    void release(PointF pt, Island &island) override
    {
        if (m_dragging)
            setFrom(pt.x, island);
        m_dragging = 0;
    }
    bool press(PointF pt, Island &island) override
    {
        for (const auto &[r, id] : m_sliders) {
            if (r.contains(pt)) {
                m_dragging = id;
                m_drag = r;
                setFrom(pt.x, island);
                return true;
            }
        }
        return Base::press(pt, island);
    }

protected:
    static constexpr double kMax = 1.5;
    void setFrom(double x, Island &island)
    {
        const double v = std::clamp((x - m_drag.x) / m_drag.width, 0.0, 1.0) * kMax;
        for (auto &node : island.services().audio)
            if (node.id == m_dragging)
                node.volume = v;
        island.services().setNodeVolume(m_dragging, v);
        island.refresh();
    }

    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        Services &sv = island.services();
        if (std::chrono::steady_clock::now() - sv.audioAt > std::chrono::seconds(2) && !m_dragging)
            sv.refreshAudio();
        m_sliders.clear();
        const AudioNode *sink = nullptr, *source = nullptr;
        for (const auto &n : sv.audio) {
            if (n.media == "Audio/Sink" && n.isDefault)
                sink = &n;
            if (n.media == "Audio/Source" && n.isDefault)
                source = &n;
        }
        const RectF out {16, 14, 36, 36}, in {58, 14, 36, 36}, reset {s.width - 52, 14, 36, 36};
        circle(p, out, sink && sink->bluetooth ? "headphones-round-sound-linear" : "volume-loud-linear",
               m_input ? tok::control : tok::amber.withAlpha(0.25), m_input ? tok::text : tok::amber, 18);
        circle(p, in, "microphone-2-linear", m_input ? tok::amber.withAlpha(0.25) : tok::control,
               m_input ? tok::amber : tok::text, 18);
        hit(out, [this] { m_input = false; });
        hit(in, [this] { m_input = true; });
        const AudioNode *dev = m_input ? source : sink;
        text(p, dev ? dev->name : (m_input ? "No microphone" : "No output"), {104, 23, s.width - 170, 18}, 13, 700,
             sec(0.7));
        circle(p, reset, "restart-linear", tok::control, tok::text, 17);
        hit(reset, [&sv] {
            for (const auto &n : sv.audio)
                if (n.media == "Stream/Output/Audio" || n.media == "Stream/Input/Audio")
                    sv.setNodeVolume(n.id, 1.0);
            sv.refreshAudio();
        });
        double y = 64;
        int count = 0;
        const std::string want = m_input ? "Stream/Input/Audio" : "Stream/Output/Audio";
        for (const auto &n : sv.audio) {
            if (n.media != want)
                continue;
            ++count;
            const RectF row {16, y, s.width - 32, 40};
            p.fillRoundedRect(row, 20, tok::pillTrack);
            const double f = std::clamp(n.volume / kMax, 0.0, 1.0);
            p.fillRoundedRect({row.x, row.y, std::max(40.0, row.width * f), row.height}, 20,
                              tok::white.withAlpha(n.running ? 0.28 : 0.14));
            const double unity = row.x + row.width / kMax;
            p.fillRect({unity - 0.75, row.y + 10, 1.5, 20}, tok::white.withAlpha(0.35));
            icon(p, n.muted ? "volume-cross-linear" : "music-note-2-linear", {row.x + 12, row.y + 10, 20, 20},
                 n.running ? tok::text : sec(0.45));
            text(p, n.name, {row.x + 42, row.y + 10, row.width - 120, 20}, 14, 700, n.running ? tok::text : sec(0.45));
            char pct[16];
            snprintf(pct, sizeof pct, "%.0f%%", n.volume * 100);
            text(p, pct, {row.right() - 70, row.y + 11, 56, 18}, 13, 700, n.running ? tok::text : sec(0.45), Align::Right,
                 true);
            m_sliders.emplace_back(row, n.id);
            y += 45;
        }
        if (count == 0)
            text(p, sv.audioLoading && sv.audio.empty() ? "Looking for sound…"
                                                        : (m_input ? "No app is using the microphone" : "No app is playing sound"),
                 {16, y + 10, s.width - 32, 20}, 13, 600, sec(0.5), Align::Center);
    }

    std::vector<std::pair<RectF, uint32_t>> m_sliders;
    uint32_t m_dragging = 0;
    RectF m_drag;
    bool m_input = false;
};

// ---------------------------------------------------------------------------
// AI usage (ref-23): a ring per assistant signed in on this machine, with the
// share of its window left; honest states when not signed in.

Color providerColor(const std::string &id)
{
    if (id == "claude")
        return Color::rgb(0xD97757);
    if (id == "codex")
        return Color::rgb(0x10A37F);
    if (id == "cursor")
        return Color::rgb(0xE8E8E8);
    if (id == "gemini")
        return Color::rgb(0x4E8CFF);
    if (id == "grok")
        return Color::rgb(0xB0B0B0);
    return tok::indigo;
}

class AiPage : public Base
{
public:
    SizeF size(Island &) override { return {396, 191}; }
    std::string widgetIcon() const override { return "chart-2-linear"; }
    bool animating(Island &island) override { return island.services().aiRunning; }

protected:
    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        Services &sv = island.services();
        sv.refreshAi();
        const auto providers = sv.ai();
        icon(p, "clock-circle-linear", {16, 15, 18, 18}, tok::text);
        text(p, m_list ? "Usage · details" : "Usage", {40, 15, 200, 18}, 14, 700, tok::text);
        const RectF list {s.width - 88, 10, 30, 30}, refresh {s.width - 50, 10, 30, 30};
        circle(p, list, "list-linear", m_list ? tok::white.withAlpha(0.2) : tok::control, tok::text, 15);
        hit(list, [this] { m_list = !m_list; });
        p.fillEllipse(refresh, tok::control);
        if (sv.aiRunning)
            spinner(p, {refresh.x + 15, refresh.y + 15}, 7, std::fmod(nowSeconds(), 1.0), tok::ring);
        else
            ringArc(p, {refresh.x + 15, refresh.y + 15}, 8, 2.5, 0.75, tok::ring, tok::ring.withAlpha(0.25));
        hit(refresh, [&sv] { sv.refreshAi(true); });
        if (providers.empty()) {
            text(p, "No AI assistants found on this computer", {16, 90, s.width - 32, 18}, 13, 700, tok::text, Align::Center);
            return;
        }
        if (m_list) {
            double y = 50;
            for (const auto &pr : providers) {
                const Color c = providerColor(pr.id);
                p.fillEllipse({16, y + 3, 10, 10}, c);
                text(p, pr.name, {34, y, 110, 16}, 12.5, 700, tok::text);
                std::string detail = aiStateText(pr);
                if (pr.state == "signed-in" && pr.primaryUsed >= 0) {
                    char b[64];
                    snprintf(b, sizeof b, "%.0f%% of %s used", pr.primaryUsed, pr.primaryLabel.c_str());
                    detail = b;
                    if (pr.primaryReset > 0) {
                        const long mins = long((pr.primaryReset - time(nullptr)) / 60);
                        if (mins > 0)
                            detail += " · resets in " + (mins >= 60 ? std::to_string(mins / 60) + " h" : std::to_string(mins) + " min");
                    }
                }
                text(p, detail, {148, y, s.width - 164, 16}, 11.5, 500, sec(0.6), Align::Right, true);
                y += 26;
            }
            return;
        }
        const size_t n = std::min<size_t>(5, providers.size());
        const double cw = (s.width - 24) / n;
        for (size_t i = 0; i < n; ++i) {
            const auto &pr = providers[i];
            const PointF c {12 + cw * (i + 0.5), 92};
            const Color col = providerColor(pr.id);
            const bool live = pr.state == "signed-in" && pr.primaryUsed >= 0;
            const double left = live ? std::clamp(1 - pr.primaryUsed / 100, 0.0, 1.0) : 0;
            ringArc(p, c, 28, 5, left, col, (live ? col : tok::white).withAlpha(live ? 0.22 : 0.12));
            std::string mono = pr.name.empty() ? "?" : pr.name.substr(0, 1);
            text(p, mono, {c.x - 20, c.y - 11, 40, 22}, 18, 800, live || pr.state == "signed-in" ? col : sec(0.45), Align::Center);
            text(p, pr.name, {c.x - cw / 2, 130, cw, 16}, 12, 700, tok::text, Align::Center);
            std::string sub;
            Color subColor = sec(0.55);
            if (live) {
                char b[32];
                snprintf(b, sizeof b, "%.0f%% left", left * 100);
                sub = b;
                if (left < 0.1)
                    subColor = tok::red;
            } else {
                sub = aiStateText(pr);
            }
            fitText(p, sub, {c.x - cw / 2 + 2, 148, cw - 4, 14}, 10.5, 8.5, 600, subColor, Align::Center, true);
        }
    }
    bool m_list = false;
};

// ---------------------------------------------------------------------------
// Text Capture: select an area of the screen, OCR it, copy the text.

class CapturePage : public Base
{
public:
    SizeF size(Island &) override { return {420, 176}; }
    std::string widgetIcon() const override { return "text-selection-linear"; }
    bool animating(Island &island) override { return m_waiting || island.services().busy; }

protected:
    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        Services &sv = island.services();
        icon(p, "text-selection-linear", {16, 15, 18, 18}, tok::tileBlue);
        text(p, "Text Capture", {40, 15, 200, 18}, 14, 700, tok::text);
        if (!sv.componentInstalled("ocr")) {
            text(p, "Text Capture needs the OCR engine (about 10 MB).", {16, 62, s.width - 32, 18}, 13, 600, tok::text,
                 Align::Center);
            const RectF install {s.width / 2 - 60, 100, 120, 34};
            paintButton(p, install, sv.busy ? "Installing…" : "Install", tok::selectBlue, sv.busy);
            if (!sv.busy)
                hit(install, [&sv] { sv.installComponent("ocr"); });
            return;
        }
        if (m_waiting) {
            pollScreenshot(island);
            spinner(p, {s.width / 2, 80}, 10, std::fmod(nowSeconds(), 1.0), sec(0.7));
            text(p, "Select an area of the screen…", {16, 104, s.width - 32, 18}, 13, 600, sec(0.7), Align::Center);
            return;
        }
        const RectF go {16, 48, 132, 34};
        capsule(p, go, tok::tileBlue.withAlpha(0.25));
        text(p, "Capture text", go, 13, 700, tok::tileBlue, Align::Center);
        hit(go, [this, &island] { start(island); });
        const RectF area {16, 92, s.width - 32, s.height - 106};
        p.fillRoundedRect(area, 12, tok::white.withAlpha(0.05));
        if (sv.lastCapture.empty()) {
            text(p, "The text you capture shows here and is copied", {area.x, area.y + area.height / 2 - 9, area.width, 18},
                 12, 500, sec(0.5), Align::Center);
        } else {
            double y = area.y + 8;
            for (const auto &l : wrap(sv.lastCapture, area.width - 24, 12, 500, 3)) {
                text(p, l, {area.x + 12, y, area.width - 24, 16}, 12, 500, tok::text);
                y += 16;
            }
            hit(area, [&sv, &island] {
                runAsync({"wl-copy"}, {}, sv.lastCapture);
                island.toast("Copied", "Captured text", "clipboard-text-linear");
            });
        }
    }

    void start(Island &island)
    {
        m_since = time(nullptr);
        m_waiting = true;
        m_started = nowSeconds();
        island.sources().run({"busctl", "--user", "call", "org.cutefish.Screenshot", "/Screenshot",
                              "org.cutefish.Screenshot", "takePartialScreenshot", "b", "false"});
    }

    void pollScreenshot(Island &island)
    {
        if (nowSeconds() - m_started > 90) {
            m_waiting = false;
            return;
        }
        if (nowSeconds() - m_lastPoll < 0.5)
            return;
        m_lastPoll = nowSeconds();
        const std::string dir = home() + "/Pictures/Screenshots";
        std::error_code ec;
        std::string newest;
        fs::file_time_type best {};
        for (const auto &e : fs::directory_iterator(dir, ec)) {
            if (e.path().extension() != ".png")
                continue;
            struct stat st {};
            if (stat(e.path().c_str(), &st) != 0 || st.st_mtime < m_since)
                continue;
            if (newest.empty() || e.last_write_time(ec) > best) {
                best = e.last_write_time(ec);
                newest = e.path().string();
            }
        }
        if (newest.empty())
            return;
        m_waiting = false;
        Services &sv = island.services();
        sv.busy = true;
        sv.busyWhat = "Reading text…";
        runAsync({"tesseract", newest, "-", "--psm", "6"}, [&sv, &island](int code, std::string out) {
            sv.busy = false;
            while (!out.empty() && (out.back() == '\n' || out.back() == ' ' || out.back() == '\f'))
                out.pop_back();
            if (code != 0 || out.empty()) {
                island.toast("No text found", "Try a larger area", "danger-triangle-bold");
                return;
            }
            sv.lastCapture = out;
            runAsync({"wl-copy"}, {}, out);
            island.toast("Text copied", std::to_string(out.size()) + " characters", "check-circle-bold");
        });
    }

    bool m_waiting = false;
    time_t m_since = 0;
    double m_started = 0, m_lastPoll = 0;
};

// ---------------------------------------------------------------------------
// Remover: drop a photo, get the subject cut out (on-device model).

class RemoverPage : public Base
{
public:
    SizeF size(Island &) override { return {420, 190}; }
    std::string widgetIcon() const override { return "magic-stick-3-linear"; }
    bool animating(Island &island) override { return island.services().busy; }
    bool accepts(const std::vector<std::string> &mimes) override
    {
        return std::find(mimes.begin(), mimes.end(), "text/uri-list") != mimes.end();
    }
    void dropped(const std::vector<std::string> &paths, PointF, Island &island) override
    {
        Services &sv = island.services();
        if (paths.empty() || sv.busy)
            return;
        if (!sv.componentInstalled("segment")) {
            island.toast("Install the Remover first", "", "danger-triangle-bold");
            return;
        }
        const fs::path in = paths.front();
        const fs::path out = in.parent_path() / (in.stem().string() + " (cut out).png");
        sv.busy = true;
        sv.busyWhat = "Cutting out…";
        runAsync({"nexiloop-segment", "--input", in.string(), "--output", out.string()},
                 [&sv, &island, out](int code, std::string) {
                     sv.busy = false;
                     if (code != 0) {
                         island.toast("Couldn't cut out the subject", "", "danger-triangle-bold");
                         return;
                     }
                     sv.lastCutout = out.string();
                     sv.shelfAdd({out.string()});
                     island.toast("Cut out", out.filename().string() + " · on the Shelf", "check-circle-bold");
                 });
    }

protected:
    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        Services &sv = island.services();
        icon(p, "magic-stick-3-linear", {16, 15, 18, 18}, tok::purple);
        text(p, "Remover", {40, 15, 200, 18}, 14, 700, tok::text);
        const RectF zone {16, 46, s.width - 32, s.height - 60};
        if (!sv.componentInstalled("segment")) {
            text(p, "Remover needs its on-device model (about 5 MB).", {16, 70, s.width - 32, 18}, 13, 600, tok::text,
                 Align::Center);
            const RectF install {s.width / 2 - 60, 106, 120, 34};
            paintButton(p, install, sv.busy ? "Installing…" : "Install", tok::purple, sv.busy);
            if (!sv.busy)
                hit(install, [&sv] { sv.installComponent("segment"); });
            return;
        }
        dashedRoundedRect(p, zone, 14, tok::white.withAlpha(0.25));
        if (sv.busy) {
            spinner(p, {s.width / 2, zone.y + zone.height / 2 - 6}, 10, std::fmod(nowSeconds(), 1.0), sec(0.7));
            text(p, sv.busyWhat, {zone.x, zone.y + zone.height / 2 + 12, zone.width, 18}, 12.5, 600, sec(0.7), Align::Center);
        } else if (!sv.lastCutout.empty()) {
            if (const ui::RasterImage *img = picture(sv.lastCutout, 256)) {
                const RectF th {zone.x + 14, zone.y + 12, zone.height - 24, zone.height - 24};
                p.fillRoundedRect(th, 8, tok::white.withAlpha(0.08));
                drawCover(p, *img, th);
            }
            text(p, fs::path(sv.lastCutout).filename().string(), {zone.x + zone.height, zone.y + 30, zone.width - zone.height - 12, 18},
                 13, 700, tok::text);
            text(p, "Drop another photo to cut it out", {zone.x + zone.height, zone.y + 52, zone.width - zone.height - 12, 16},
                 11.5, 500, sec(0.55));
        } else {
            icon(p, "gallery-linear", {s.width / 2 - 13, zone.y + 24, 26, 26}, sec(0.55));
            text(p, "Drop a photo to cut out its subject", {zone.x, zone.y + 60, zone.width, 18}, 13, 700, tok::text,
                 Align::Center);
            text(p, "Runs on this computer", {zone.x, zone.y + 80, zone.width, 16}, 11, 500, sec(0.5), Align::Center);
        }
    }
};

// ---------------------------------------------------------------------------
// Lyrics card (the dashboard column): the line being sung, the next dimmed.

void paintLyricsCard(ui::Painter &p, const RectF &r, Island &island)
{
    MprisPlayer *pl = island.player();
    auto &lines = island.services().lyrics();
    if (!pl || lines.empty()) {
        icon(p, "microphone-2-linear", {r.x + r.width / 2 - 11, r.y + r.height / 2 - 22, 22, 22}, sec(0.5));
        text(p, pl ? "No lyrics for this song" : "Nothing playing", {r.x, r.y + r.height / 2 + 6, r.width, 18}, 12.5, 700,
             sec(0.6), Align::Center);
        return;
    }
    const int64_t pos = pl->positionUs() / 1000;
    const int cur = currentLyricLine(lines, pos);
    double y = r.y + 8;
    for (int i = std::max(0, cur); i < int(lines.size()) && i <= cur + 2; ++i) {
        for (const auto &w : wrap(lines[size_t(i)].text, r.width - 16, i == cur ? 15 : 13, 700, 2)) {
            if (y > r.bottom() - 16)
                return;
            text(p, w, {r.x + 8, y, r.width - 16, 20}, i == cur ? 15 : 13, 700, i == cur ? tok::white : sec(0.35));
            y += i == cur ? 20 : 17;
        }
        y += 4;
    }
}

class LyricsPage : public Base
{
public:
    SizeF size(Island &) override { return {420, 150}; }
    std::string widgetIcon() const override { return "microphone-2-linear"; }
    bool animating(Island &island) override { return isPlaying(island); }

protected:
    void draw(ui::Painter &p, SizeF s, Island &island) override { paintLyricsCard(p, {12, 10, s.width - 24, s.height - 20}, island); }
};

// ---------------------------------------------------------------------------
// Clock face and tools.

class FacePage : public Base
{
public:
    SizeF size(Island &) override { return {360, 170}; }
    std::string widgetIcon() const override { return "clock-circle-linear"; }
    bool animating(Island &) override { return true; }

protected:
    void draw(ui::Painter &p, SizeF s, Island &) override
    {
        time_t now = time(nullptr);
        std::tm tm {};
        localtime_r(&now, &tm);
        char date[64];
        strftime(date, sizeof date, "%A %e %B", &tm);
        text(p, two(tm.tm_hour) + ":" + two(tm.tm_min), {0, 30, s.width, 70}, 64, 700, tok::text, Align::Center, true);
        text(p, date, {0, 110, s.width, 22}, 15, 600, sec(0.6), Align::Center);
    }
};

class ToolsPage : public Base
{
public:
    SizeF size(Island &) override { return {540, 220}; }
    std::string widgetIcon() const override { return "widget-add-linear"; }

protected:
    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        struct Tool {
            const char *name, *glyph;
            std::vector<std::string> command;
            const char *view;
        };
        const std::vector<Tool> tools = {
                {"Screenshot", "camera-linear", {"busctl", "--user", "call", "org.cutefish.Screenshot", "/Screenshot",
                                                 "org.cutefish.Screenshot", "takePartialScreenshot", "b", "true"}, nullptr},
                {"Record", "videocamera-record-linear", {"busctl", "--user", "call", "org.cutefish.Screenshot", "/Screenshot",
                                                         "org.cutefish.Screenshot", "startCaptureMode"}, nullptr},
                {"Text Capture", "text-selection-linear", {}, "capture"},
                {"Remover", "magic-stick-3-linear", {}, "remover"},
                {"Terminal", "programming-linear", {"nexiloop-open-terminal"}, nullptr},
                {"Settings", "settings-linear", {"cutefish-settings"}, nullptr},
                {"Lock", "lock-keyhole-linear", {"loginctl", "lock-session"}, nullptr},
                {"Focus", "stopwatch-linear", {}, "pomodoro"},
        };
        const double cw = (s.width - 32) / 4;
        for (size_t i = 0; i < tools.size(); ++i) {
            const double x = 16 + cw * (i % 4), y = 18 + 100 * (i / 4);
            const RectF c {x + cw / 2 - 26, y, 52, 52};
            circle(p, c, tools[i].glyph, tok::control, tok::text, 22);
            text(p, tools[i].name, {x, y + 58, cw, 16}, 12, 600, sec(0.75), Align::Center);
            hit({x, y, cw, 80}, [&island, t = tools[i]] {
                if (t.view) {
                    island.expand(t.view);
                } else {
                    island.collapse();
                    island.sources().run(t.command);
                }
            });
        }
    }
};

// ---------------------------------------------------------------------------
// Widgets catalogue (the third tab): every widget, opened with a click.

class WidgetsPage : public Base
{
public:
    static constexpr int kPerRow = 8;
    SizeF size(Island &) override
    {
        const int rows = int((catalog().size() + kPerRow - 1) / kPerRow);
        return {680, 22.0 + 92 * rows};
    }
    // A right click on a tile steps its colour through the palette, then back to its own.
    bool rightPress(PointF pt, Island &island) override
    {
        static const uint32_t palette[] = {0xF93E42, 0xFB8A02, 0xFFD60A, 0x30D158, 0x66E1C4, 0x0A84FF, 0x797BF9, 0xBF5AF2, 0xF5F5F7};
        for (const auto &[r, id] : m_tiles) {
            if (!r.contains(pt))
                continue;
            const std::string now = nexiloop::Config::instance().value("Island/Tint." + id, "");
            size_t next = 0;
            char buf[16];
            for (size_t i = 0; i < std::size(palette); ++i) {
                snprintf(buf, sizeof buf, "#%06X", palette[i]);
                if (now == buf)
                    next = i + 1;
            }
            if (next < std::size(palette))
                snprintf(buf, sizeof buf, "#%06X", palette[next]);
            setConfig("Island/Tint." + id, next < std::size(palette) ? buf : "");
            island.refresh();
            return true;
        }
        return false;
    }

protected:
    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        const auto &cat = catalog();
        const double cw = (s.width - 24) / kPerRow;
        m_tiles.clear();
        for (size_t i = 0; i < cat.size(); ++i) {
            const double x = 12 + cw * (i % kPerRow), y = 16 + 92 * double(i / kPerRow);
            const RectF tile {x + cw / 2 - 26, y, 52, 52};
            const Color tint = rgbOf(widgetTint(cat[i].id, cat[i].tint));
            p.fillRoundedRect(tile, 14, tint.withAlpha(0.22));
            icon(p, cat[i].icon, tile.adjusted(14, 14, -14, -14), tint);
            fitText(p, cat[i].name, {x + 2, y + 58, cw - 4, 16}, 11.5, 9.5, 600, sec(0.8), Align::Center);
            hit({x, y, cw, 80}, [&island, page = cat[i].page] { island.expand(page); });
            m_tiles.emplace_back(RectF {x, y, cw, 80}, cat[i].id);
        }
    }
    std::vector<std::pair<RectF, std::string>> m_tiles;
};

// ---------------------------------------------------------------------------
// Home (ref-05): three widget columns; right click (or "edit") opens the
// tray of ref-06 to swap them.

std::vector<std::string> dashboardIds()
{
    auto ids = split(nexiloop::Config::instance().value("Island/Dashboard", "media,calendar,weather"), ',');
    std::vector<std::string> valid;
    for (const auto &id : ids)
        for (const auto &c : catalog())
            if (c.id == id && valid.size() < 3)
                valid.push_back(id);
    if (valid.empty())
        valid = {"media", "calendar", "weather"};
    return valid;
}

class HomePage : public Base
{
public:
    SizeF size(Island &island) override { return {760, island.editing() ? 304.0 : 146.0}; }
    bool animating(Island &island) override { return isPlaying(island); }
    std::vector<RectF> liveRects(Island &island) override
    {
        if (island.editing() || m_columns.size() != m_ids.size())
            return {};
        std::vector<RectF> out;
        for (size_t i = 0; i < m_ids.size(); ++i) {
            const RectF &r = m_columns[i];
            if (m_ids[i] == "media") {
                out.push_back({r.right() - 30, r.y + 10, 28, 19}); // equaliser
                out.push_back({r.x, r.y + 57, r.width, 18});      // times and scrubber
            } else if (m_ids[i] == "lyrics" || m_ids[i] == "pomodoro" || m_ids[i] == "system" || widgetCardAnimates(m_ids[i])) {
                out.push_back(r);
            }
        }
        if (out.empty())
            out.push_back({0, 0, 1, 1}); // nothing on the page moves
        return out;
    }
    bool rightPress(PointF, Island &island) override
    {
        startEdit(island);
        return true;
    }
    bool press(PointF pt, Island &island) override
    {
        if (Base::press(pt, island))
            return true;
        if (island.editing())
            return false;
        for (size_t i = 0; i < m_columns.size(); ++i)
            if (m_columns[i].contains(pt))
                return pressCard(m_ids[i], pt, m_columns[i], island);
        return false;
    }

protected:
    void startEdit(Island &island)
    {
        m_draft = dashboardIds();
        island.setEditing(true);
    }

    void draw(ui::Painter &p, SizeF s, Island &island) override
    {
        const bool editing = island.editing();
        // Editing can start on a page made fresh (expand("edit") or a right click after the page was
        // dropped): the draft then starts from the saved dashboard, not empty (which drew blank
        // columns, and Done saved nothing).
        if (!editing || m_draft.empty())
            m_draft = dashboardIds();
        m_ids = m_draft;
        m_columns.clear();
        const double pad = 12, gap = 10;
        const size_t n = std::max<size_t>(1, m_ids.size());
        const double cw = (s.width - 2 * pad - gap * (n - 1)) / n;
        for (size_t i = 0; i < m_ids.size(); ++i) {
            const RectF col {pad + i * (cw + gap), 10, cw, 126};
            m_columns.push_back(col);
            if (i > 0 && !editing)
                p.drawVerticalLine(col.x - gap / 2, col.y + 12, col.height - 24, tok::white.withAlpha(0.08));
            {
                static const char *names[] = {"card0", "card1", "card2"};
                TimingScope t(names[std::min<size_t>(i, 2)]);
                paintCard(m_ids[i], p, col, island);
            }
            if (editing) {
                dashedRoundedRect(p, col.adjusted(-3, -3, 3, 3), 16, tok::white.withAlpha(0.45));
                const RectF minus {col.x - 9, col.y - 7, 20, 20};
                p.fillEllipse(minus, tok::white);
                icon(p, "minus-circle-bold", minus, tok::red);
                hit(minus.adjusted(-4, -4, 4, 4), [this, i] {
                    if (m_draft.size() > 1)
                        m_draft.erase(m_draft.begin() + long(i));
                });
            }
        }
        if (!editing)
            return;
        // Tray: tiles of the catalogue; a blue check on the ones placed.
        const auto &cat = catalog();
        const size_t perRow = (cat.size() + 1) / 2;
        const double trayY = 150, tw = (s.width - 2 * pad - 90) / perRow;
        for (size_t i = 0; i < cat.size(); ++i) {
            const auto &c = cat[i];
            const double x = pad + tw * (i % perRow), ty = trayY + 68 * double(i / perRow);
            const RectF tile {x + tw / 2 - 18, ty, 36, 36};
            const Color tint = rgbOf(widgetTint(c.id, c.tint));
            p.fillRoundedRect(tile, 10, tint.withAlpha(0.22));
            icon(p, c.icon, tile.adjusted(9, 9, -9, -9), tint);
            const bool placed = std::find(m_draft.begin(), m_draft.end(), c.id) != m_draft.end();
            if (placed) {
                const RectF badge {tile.right() - 10, tile.y - 5, 15, 15};
                p.fillEllipse(badge, tok::selectBlue);
                icon(p, "check-circle-bold", badge.adjusted(1, 1, -1, -1), tok::white);
            }
            fitText(p, c.name, {x + 1, ty + 42, tw - 2, 14}, 9.5, 7.5, 600, sec(0.7), Align::Center);
            hit({x, ty - 6, tw, 64}, [this, id = c.id, placed] {
                if (placed) {
                    if (m_draft.size() > 1)
                        m_draft.erase(std::find(m_draft.begin(), m_draft.end(), id));
                } else if (m_draft.size() < 3) {
                    m_draft.push_back(id);
                } else {
                    m_draft.back() = id;
                }
            });
        }
        const RectF cancel {s.width - 84, trayY + 6, 30, 30}, ok {s.width - 46, trayY + 6, 30, 30};
        circle(p, cancel, "close-circle-linear", tok::control, tok::text, 18);
        circle(p, ok, "check-circle-bold", tok::selectBlue, tok::white, 18);
        hit(cancel, [&island] { island.setEditing(false); });
        hit(ok, [this, &island] {
            setConfig("Island/Dashboard", join(m_draft, ','));
            island.setEditing(false);
        });
    }

    std::vector<std::string> m_ids, m_draft;
    std::vector<RectF> m_columns;
};

} // namespace

// ---------------------------------------------------------------------------

const std::vector<CatalogEntry> &catalog()
{
    static const std::vector<CatalogEntry> entries = {
            {"media", "Now Playing", "music-note-2-linear", "media", 0xFF6B5E},
            {"calendar", "Calendar", "calendar-linear", "calendar", 0xF93E42},
            {"weather", "Weather", "cloud-sun-linear", "weather", 0x0091FF},
            {"pomodoro", "Focus", "stopwatch-linear", "pomodoro", 0xFF9F0A},
            {"shelf", "Shelf", "inbox-archive-linear", "shelf", 0x0A84FF},
            {"clipboard", "Clipboard", "clipboard-text-linear", "clipboard", 0xBF5AF2},
            {"notes", "Notes", "notes-linear", "notes", 0xFFD60A},
            {"lyrics", "Lyrics", "microphone-2-linear", "lyrics", 0xFF6B5E},
            {"system", "System", "cpu-linear", "system", 0x30D158},
            {"storage", "Storage", "ssd-round-linear", "storage", 0x66E1C4},
            {"audio", "Mixer", "volume-loud-linear", "audio", 0xFB8A02},
            {"ai", "AI Usage", "chart-2-linear", "ai", 0x797BF9},
            {"intelligence", "nL Intelligence", "magic-stick-3-linear", "intelligence", 0x797BF9},
            {"capture", "Text Capture", "text-selection-linear", "capture", 0x0091FF},
            {"battery", "Battery", "battery-full-linear", "battery", 0x30D158},
            {"network", "Network", "wi-fi-router-minimalistic-linear", "network", 0x0091FF},
            {"timer", "Timer", "alarm-linear", "timer", 0xFF9F0A},
            {"worldclock", "World Clock", "global-linear", "worldclock", 0x66E1C4},
            {"reminders", "Reminders", "checklist-minimalistic-linear", "reminders", 0xFB8A02},
            {"downloads", "Downloads", "download-minimalistic-linear", "downloads", 0x0A84FF},
            {"controls", "Controls", "tuning-2-linear", "controls", 0x797BF9},
            {"markets", "Markets", "graph-up-linear", "markets", 0x30D158},
            {"calculator", "Calculator", "calculator-linear", "calculator", 0xFB8A02},
            {"hifi", "Hi-Fi", "global-linear", "hifi", 0x797BF9},
    };
    return entries;
}

void paintEqualiser(ui::Painter &p, const RectF &r, bool playing, Color color)
{
    const int bars = 5;
    const double bw = r.width / (bars * 1.8);
    const double t = nowSeconds();
    static const double phase[] = {0.0, 1.7, 0.6, 2.4, 1.1};
    static const double speed[] = {7.1, 9.3, 6.2, 8.4, 10.1};
    for (int i = 0; i < bars; ++i) {
        const double level = playing && !reduceMotion() ? 0.3 + 0.7 * std::abs(std::sin(t * speed[i] * 0.5 + phase[i]))
                                                        : 0.22 + (i % 2) * 0.1;
        const double h = std::max(bw, r.height * level);
        const Color c = i % 2 ? color : tok::white.withAlpha(0.85);
        p.fillRoundedRect({r.x + i * bw * 1.8, r.y + (r.height - h) / 2, bw, h}, bw / 2, playing ? c : c.withAlpha(0.5));
    }
}

Color musicAccent(Island &island)
{
    const std::string art = island.services().artPath();
    if (art.empty())
        return tok::coral;
    const Palette pal = palette(art);
    if (!pal.valid)
        return tok::coral;
    const auto pack = [](Color c) { return (uint32_t(c.r) << 16) | (uint32_t(c.g) << 8) | uint32_t(c.b); };
    return rgbOf(accentFromPalette(pack(pal.a), pack(pal.b), pack(pal.c), 0xFF6B5E));
}

void paintArt(ui::Painter &p, const RectF &r, double radius, Island &island)
{
    const std::string art = island.services().artPath();
    if (const ui::RasterImage *img = art.empty() ? nullptr : picture(art, 256)) {
        p.save();
        p.clipRoundedRect(r, radius);
        drawCover(p, *img, r);
        p.restore();
        return;
    }
    p.fillRoundedRect(r, radius, ui::LinearGradient::vertical(r, Color::rgb(0x3A3A3C), Color::rgb(0x1C1C1E)));
    const double s = r.width * 0.45;
    icon(p, "music-note-2-bold", {r.x + (r.width - s) / 2, r.y + (r.height - s) / 2, s, s}, sec(0.55));
}

void paintTransport(ui::Painter &p, double y, const RectF &body, Island &island, std::vector<RectF> &hits)
{
    MprisPlayer *pl = island.player();
    const bool playing = pl && pl->playbackStatus() == MprisPlayer::PlaybackStatus::Playing;
    const double cx = body.x + body.width / 2;
    const RectF queue {body.x + 18, y - 10, 20, 20}, out {body.right() - 38, y - 10, 20, 20};
    const RectF prev {cx - 66, y - 12, 30, 24}, play {cx - 14, y - 14, 28, 28}, next {cx + 36, y - 12, 30, 24};
    icon(p, "playlist-minimalistic-linear", queue, tok::text);
    icon(p, "rewind-back-bold", prev, pl && pl->canGoPrevious() ? tok::text : sec(0.35));
    icon(p, playing ? "pause-bold" : "play-bold", play, tok::text);
    icon(p, "rewind-forward-bold", next, pl && pl->canGoNext() ? tok::text : sec(0.35));
    icon(p, "laptop-minimalistic-linear", out, tok::text);
    hits = {queue.adjusted(-8, -8, 8, 8), prev.adjusted(-6, -8, 6, 8), play.adjusted(-8, -6, 8, 6),
            next.adjusted(-6, -8, 6, 8), out.adjusted(-8, -8, 8, 8)};
}

namespace {

void paintMediaCard(ui::Painter &p, const RectF &r, Island &island, std::vector<RectF> *hits)
{
    MprisPlayer *pl = island.player();
    if (!pl) {
        icon(p, "music-note-2-linear", {r.x + r.width / 2 - 12, r.y + 34, 24, 24}, sec(0.5));
        text(p, "Nothing playing", {r.x, r.y + 66, r.width, 18}, 13, 700, tok::text, Align::Center);
        return;
    }
    paintArt(p, {r.x + 6, r.y + 6, 40, 40}, 9, island);
    text(p, pl->title().empty() ? pl->identity() : pl->title(), {r.x + 56, r.y + 9, r.width - 90, 18}, 13.5, 700, tok::text);
    text(p, pl->artist(), {r.x + 56, r.y + 27, r.width - 90, 16}, 11.5, 400, sec());
    paintEqualiser(p, {r.right() - 26, r.y + 14, 20, 11},
                   pl->playbackStatus() == MprisPlayer::PlaybackStatus::Playing, musicAccent(island));
    const double len = double(pl->lengthUs()) / 1e6, pos = std::max(0.0, double(pl->positionUs()) / 1e6);
    const double y = r.y + 66;
    text(p, mmss(int64_t(pos)), {r.x + 4, y - 7, 34, 14}, 10, 500, sec(0.65), Align::Left, true);
    text(p, len > 0 ? "−" + mmss(int64_t(std::max(0.0, len - pos))) : "", {r.right() - 40, y - 7, 36, 14}, 10, 500,
         sec(0.65), Align::Right, true);
    const RectF track {r.x + 40, y - 3, r.width - 84, 6};
    p.fillRoundedRect(track, 3, tok::scrubTrack);
    if (len > 0)
        p.fillRoundedRect({track.x, track.y, std::max(6.0, track.width * std::min(1.0, pos / len)), 6}, 3, tok::scrubFill);
    std::vector<RectF> h;
    paintTransport(p, r.y + 100, r, island, h);
    if (hits)
        *hits = h;
}

void paintCalendarCard(ui::Painter &p, const RectF &r, Island &island)
{
    time_t now = time(nullptr);
    std::tm tm {};
    localtime_r(&now, &tm);
    static const char *wd[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
    const std::string w = "W" + std::to_string(isoWeek(tm));
    double x = r.right() - 6 - textWidth(w, 11.5, 800);
    text(p, w, {x, r.y + 4, 60, 16}, 11.5, 800, tok::redMuted);
    x -= textWidth(std::to_string(tm.tm_mday), 11.5, 800) + 5;
    text(p, std::to_string(tm.tm_mday), {x, r.y + 4, 40, 16}, 11.5, 800, tok::text);
    x -= textWidth(wd[tm.tm_wday], 11.5, 800) + 5;
    text(p, wd[tm.tm_wday], {x, r.y + 4, 50, 16}, 11.5, 800, tok::red);
    bool any = false;
    paintEventCards(p, {r.x + 4, r.y + 26, r.width - 8, r.height - 30}, island, 30, any);
    if (!any) {
        icon(p, "calendar-linear", {r.x + r.width / 2 - 11, r.y + 44, 22, 22}, sec(0.5));
        text(p, "No more events today", {r.x, r.y + 72, r.width, 16}, 12.5, 700, tok::text, Align::Center);
    }
}

void paintSmall(ui::Painter &p, const RectF &r, const std::string &glyph, Color tint, const std::string &big,
                const std::string &small)
{
    icon(p, glyph, {r.x + 8, r.y + 8, 18, 18}, tint);
    text(p, big, {r.x + 8, r.y + 40, r.width - 16, 34}, 26, 700, tok::text, Align::Left, true);
    text(p, small, {r.x + 8, r.y + 80, r.width - 16, 16}, 11.5, 500, sec(0.6));
}

} // namespace

void paintCard(const std::string &id, ui::Painter &p, const RectF &r, Island &island)
{
    Services &sv = island.services();
    if (paintWidgetCard(id, p, r, island))
        return;
    if (id == "media") {
        paintMediaCard(p, r, island, nullptr);
    } else if (id == "calendar") {
        paintCalendarCard(p, r, island);
    } else if (id == "weather") {
        paintWeather(p, r, island, false);
    } else if (id == "lyrics") {
        paintLyricsCard(p, r, island);
    } else if (id == "pomodoro") {
        const auto &pm = sv.pomodoro;
        const int secs = pm.running ? pm.remaining() : pm.length();
        paintSmall(p, r, "stopwatch-linear", pm.breakMode ? tok::green : tok::amber, two(secs / 60) + ":" + two(secs % 60),
                   pm.running ? (pm.breakMode ? "On a break" : "Focusing") : "Click to start a focus session");
    } else if (id == "shelf") {
        const auto items = sv.shelf();
        paintSmall(p, r, "inbox-archive-linear", tok::selectBlue, std::to_string(items.size()),
                   items.empty() ? "Drop files on the Shelf" : items.size() == 1 ? "item on the Shelf" : "items on the Shelf");
    } else if (id == "clipboard") {
        icon(p, "clipboard-text-linear", {r.x + 8, r.y + 8, 18, 18}, tok::purple);
        const auto hist = island.sources().clipboard ? island.sources().clipboard() : std::vector<std::string> {};
        double y = r.y + 34;
        if (hist.empty() || sv.incognito)
            text(p, sv.incognito ? "Incognito" : "Nothing copied yet", {r.x + 8, y, r.width - 16, 16}, 12.5, 600, sec(0.6));
        for (size_t i = 0; i < hist.size() && i < 3 && !sv.incognito; ++i) {
            p.fillRoundedRect({r.x + 4, y - 3, r.width - 8, 26}, 8, tok::white.withAlpha(0.06));
            std::string one = hist[i];
            std::replace(one.begin(), one.end(), '\n', ' ');
            text(p, one, {r.x + 12, y + 2, r.width - 24, 16}, 12, 500, tok::text);
            y += 30;
        }
    } else if (id == "notes") {
        icon(p, "notes-linear", {r.x + 8, r.y + 8, 18, 18}, Color::rgb(0xFFD60A));
        text(p, "Quick Note", {r.x + 32, r.y + 9, r.width - 40, 16}, 12.5, 700, tok::text);
        double y = r.y + 34;
        if (sv.noteText.empty())
            text(p, "Click to write", {r.x + 8, y, r.width - 16, 16}, 12, 500, sec(0.5));
        for (const auto &l : wrap(sv.noteText, r.width - 16, 12, 500, 5)) {
            text(p, l, {r.x + 8, y, r.width - 16, 16}, 12, 500, sec(0.8));
            y += 16;
        }
    } else if (id == "system") {
        sv.sampleStats();
        char a[16], b[16];
        snprintf(a, sizeof a, "%.0f%%", sv.stats.cpu * 100);
        snprintf(b, sizeof b, "%.0f%%", sv.stats.memTotal > 0 ? sv.stats.mem / sv.stats.memTotal * 100 : 0);
        const PointF c1 {r.x + r.width * 0.28, r.y + 56}, c2 {r.x + r.width * 0.72, r.y + 56};
        ringArc(p, c1, 30, 5, sv.stats.cpu, tok::green, tok::green.withAlpha(0.2));
        ringArc(p, c2, 30, 5, sv.stats.memTotal > 0 ? sv.stats.mem / sv.stats.memTotal : 0, tok::tileBlue,
                tok::tileBlue.withAlpha(0.2));
        text(p, a, {c1.x - 30, c1.y - 9, 60, 18}, 14, 700, tok::text, Align::Center, true);
        text(p, b, {c2.x - 30, c2.y - 9, 60, 18}, 14, 700, tok::text, Align::Center, true);
        text(p, "CPU", {c1.x - 40, r.y + 94, 80, 14}, 11, 700, sec(0.6), Align::Center);
        text(p, "Memory", {c2.x - 40, r.y + 94, 80, 14}, 11, 700, sec(0.6), Align::Center);
    } else if (id == "storage") {
        sv.measureStorage();
        const auto &st = sv.storage;
        paintSmall(p, r, "ssd-round-linear", tok::teal, st.total > 0 ? humanBytes(st.avail) : "…", "available");
        if (st.total > 0) {
            const RectF bar {r.x + 8, r.y + 104, r.width - 16, 6};
            p.fillRoundedRect(bar, 3, tok::white.withAlpha(0.14));
            p.fillRoundedRect({bar.x, bar.y, bar.width * st.used / st.total, 6}, 3, tok::teal);
        }
    } else if (id == "audio") {
        const double v = island.sources().volume ? island.sources().volume() : -1;
        char b[16];
        snprintf(b, sizeof b, "%.0f%%", std::max(0.0, v) * 100);
        paintSmall(p, r, "volume-loud-linear", tok::orange, v < 0 ? "—" : b, v < 0 ? "No output" : "Output volume");
    } else if (id == "ai") {
        sv.refreshAi();
        const auto prs = sv.ai();
        icon(p, "chart-2-linear", {r.x + 8, r.y + 8, 18, 18}, tok::indigo);
        const size_t n = std::min<size_t>(3, prs.size());
        for (size_t i = 0; i < n; ++i) {
            const PointF c {r.x + r.width * (i + 0.5) / n, r.y + 66};
            const bool live = prs[i].state == "signed-in" && prs[i].primaryUsed >= 0;
            const Color col = providerColor(prs[i].id);
            ringArc(p, c, 20, 4, live ? std::clamp(1 - prs[i].primaryUsed / 100, 0.0, 1.0) : 0, col,
                    (live ? col : tok::white).withAlpha(live ? 0.22 : 0.12));
            text(p, prs[i].name.substr(0, 1), {c.x - 12, c.y - 8, 24, 16}, 13, 800, live ? col : sec(0.45), Align::Center);
            text(p, live ? std::to_string(int(100 - prs[i].primaryUsed)) + "%" : "—", {c.x - 30, c.y + 26, 60, 14}, 10.5, 600,
                 sec(0.6), Align::Center, true);
        }
        if (n == 0)
            text(p, "No assistants", {r.x, r.y + 60, r.width, 16}, 12.5, 600, sec(0.6), Align::Center);
    } else {
        for (const auto &c : catalog()) {
            if (c.id != id)
                continue;
            icon(p, c.icon, {r.x + r.width / 2 - 16, r.y + 34, 32, 32}, rgbOf(c.tint));
            text(p, c.name, {r.x, r.y + 76, r.width, 16}, 13, 700, tok::text, Align::Center);
        }
    }
}

bool pressCard(const std::string &id, PointF pt, const RectF &r, Island &island)
{
    if (id == "media" && island.player()) {
        std::vector<RectF> hits;
        // The transport sits at a fixed place in the card; compute it without painting.
        MprisPlayer *pl = island.player();
        const double cx = r.x + r.width / 2, y = r.y + 100;
        hits = {{r.x + 10, y - 18, 36, 36}, {cx - 72, y - 20, 42, 40}, {cx - 22, y - 20, 44, 40},
                {cx + 30, y - 20, 42, 40}, {r.right() - 46, y - 18, 36, 36}};
        if (hits[1].contains(pt))
            pl->previous();
        else if (hits[2].contains(pt))
            pl->playPause();
        else if (hits[3].contains(pt))
            pl->next();
        else if (hits[4].contains(pt))
            island.expand("audio");
        else
            island.expand("media");
        island.refresh();
        return true;
    }
    for (const auto &c : catalog()) {
        if (c.id == id) {
            island.expand(c.page);
            return true;
        }
    }
    return false;
}

void setIslandConfig(const std::string &key, const std::string &value)
{
    setConfig(key, value);
}

uint32_t widgetTint(const std::string &id, uint32_t fallback)
{
    auto &config = nexiloop::Config::instance();
    const std::string own = config.value("Island/Tint." + id, "");
    if (own.size() == 7 && own[0] == '#') {
        char *end = nullptr;
        const unsigned long v = strtoul(own.c_str() + 1, &end, 16);
        if (end && !*end)
            return uint32_t(v);
    }
    const std::string mode = config.value("Island/WidgetColors", "colour");
    if (mode == "mono")
        return 0xF5F5F7;
    if (mode == "accent") {
        const Color a = theme().accent;
        return uint32_t(a.r) << 16 | uint32_t(a.g) << 8 | a.b;
    }
    return fallback;
}

std::unique_ptr<Page> makePage(const std::string &name)
{
    if (name == "home")
        return std::make_unique<HomePage>();
    if (name == "media")
        return std::make_unique<MediaPage>();
    if (name == "calendar")
        return std::make_unique<CalendarPage>();
    if (name == "weather")
        return std::make_unique<WeatherPage>();
    if (name == "pomodoro")
        return std::make_unique<PomodoroPage>();
    if (name == "shelf")
        return std::make_unique<ShelfPage>();
    if (name == "clipboard")
        return std::make_unique<ClipboardPage>();
    if (name == "notes")
        return std::make_unique<NotesPage>();
    if (name == "system")
        return std::make_unique<SystemPage>();
    if (name == "storage")
        return std::make_unique<StoragePage>();
    if (name == "audio")
        return std::make_unique<AudioPage>();
    if (name == "ai")
        return std::make_unique<AiPage>();
    if (name == "capture")
        return std::make_unique<CapturePage>();
    if (name == "remover")
        return std::make_unique<RemoverPage>();
    if (name == "lyrics")
        return std::make_unique<LyricsPage>();
    if (name == "face")
        return std::make_unique<FacePage>();
    if (name == "tools")
        return std::make_unique<ToolsPage>();
    if (name == "widgets")
        return std::make_unique<WidgetsPage>();
    if (name == "intelligence")
        return makeIntelligencePage();
    return makeWidgetPage(name);
}

} // namespace cutefish::shell::island
