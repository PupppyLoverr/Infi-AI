// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// What every notch page shares (island_pages.cpp, island_widgets.cpp): small text and colour
// helpers, and Base, the page that records its hit areas as it paints.

#ifndef CUTEFISH_SHELL_ISLAND_ISLAND_PAGE_BASE_H_
#define CUTEFISH_SHELL_ISLAND_ISLAND_PAGE_BASE_H_

#include <chrono>
#include <ctime>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "shell/island/island.h"
#include "shell/island/island_kit.h"
#include "shell/island/island_pages.h"
#include "shell/menubar/mpris.h"

namespace cutefish::shell::island {

using ui::Color;
using ui::PointF;
using ui::RectF;
using ui::SizeF;

// Writes Section/Key=value into the nexiloop shell config (the shell reloads it on change).
void setConfig(const std::string &key, const std::string &value);

constexpr uint32_t kReturn = 0xff0d, kKpEnter = 0xff8d, kBackSpace = 0xff08, kEscape = 0xff1b;

inline double nowSeconds()
{
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

inline Color sec(double a = 0.62)
{
    return tok::ink.withAlpha(a);
}

inline Color rgbOf(uint32_t c)
{
    return Color::rgb(c & 0xFFFFFF);
}

// The colour mixed towards white (text on a tinted card, ref-02).
inline Color brighter(Color c, double t)
{
    return Color {uint8_t(c.r + (255 - c.r) * t), uint8_t(c.g + (255 - c.g) * t), uint8_t(c.b + (255 - c.b) * t), c.a};
}

inline std::string two(int v)
{
    return (v < 10 ? "0" : "") + std::to_string(v);
}

inline std::string hhmm(time_t t)
{
    std::tm tm {};
    localtime_r(&t, &tm);
    return two(tm.tm_hour) + ":" + two(tm.tm_min);
}

inline std::vector<std::string> split(const std::string &s, char sep)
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

inline std::string join(const std::vector<std::string> &v, char sep)
{
    std::string out;
    for (const auto &s : v)
        out += (out.empty() ? "" : std::string(1, sep)) + s;
    return out;
}

// Drops the last UTF-8 character.
inline void popUtf8(std::string &s)
{
    while (!s.empty()) {
        const unsigned char c = s.back();
        s.pop_back();
        if ((c & 0xC0) != 0x80)
            break;
    }
}

inline void circle(ui::Painter &p, const RectF &r, const std::string &glyph, Color bg, Color fg, double iconSize = 0)
{
    p.fillEllipse(r, bg);
    const double s = iconSize > 0 ? iconSize : r.width * 0.5;
    icon(p, glyph, {r.x + (r.width - s) / 2, r.y + (r.height - s) / 2, s, s}, fg);
}

inline void capsule(ui::Painter &p, const RectF &r, Color bg)
{
    p.fillRoundedRect(r, r.height / 2, bg);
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
    SizeF m_size;
};

inline MprisPlayer *playerOf(Island &island)
{
    return island.player();
}

inline bool isPlaying(Island &island)
{
    MprisPlayer *pl = playerOf(island);
    return pl && pl->playbackStatus() == MprisPlayer::PlaybackStatus::Playing;
}

} // namespace cutefish::shell::island

#endif
