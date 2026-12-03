// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "auth/lock_media_scene.h"

#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <sstream>

#include "shell/island/island_kit.h"
#include "shell/island/island_pages.h"
#include "ui/painter.h"
#include "ui/path.h"

namespace cutefish::auth {

namespace isl = shell::island;
using isl::Align;
using ui::Color;
using ui::RectF;

namespace {

constexpr Color kWhite = Color::rgb(0xFFFFFF);
constexpr Color kBlack = Color::rgb(0x000000);

double secondsSince(std::chrono::steady_clock::time_point t)
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
}

double easeOut(double t)
{
    t = std::clamp(t, 0.0, 1.0);
    return 1 - (1 - t) * (1 - t) * (1 - t);
}

bool fileExists(const std::string &path)
{
    struct stat st {};
    return !path.empty() && stat(path.c_str(), &st) == 0;
}

Color mix(Color a, Color b, double t)
{
    auto m = [t](uint8_t x, uint8_t y) { return uint8_t(std::lround(x + (y - x) * t)); };
    return {m(a.r, b.r), m(a.g, b.g), m(a.b, b.b), m(a.a, b.a)};
}

// A glass disc or capsule over the art: a light veil and a hairline rim.
void glass(ui::Painter &p, const RectF &r, double alpha = 0.16)
{
    p.fillRoundedRect(r, r.height / 2, kWhite.withAlpha(alpha));
    p.strokeRoundedRect(r, r.height / 2, kWhite.withAlpha(0.14));
}

// One edge of the vignette: from the colour at the edge to clear inward.
void edge(ui::Painter &p, const RectF &r, ui::PointF from, ui::PointF to, Color c)
{
    ui::Path path;
    path.moveTo(r.x, r.y);
    path.lineTo(r.right(), r.y);
    path.lineTo(r.right(), r.bottom());
    path.lineTo(r.x, r.bottom());
    path.close();
    p.fillPath(path, ui::LinearGradient {from, to, {{0, c}, {1, c.withAlpha(0)}}});
}

} // namespace

std::string lockTime(int64_t us, bool negative)
{
    const int64_t s = std::max<int64_t>(0, us / 1000000);
    char b[32];
    snprintf(b, sizeof b, "%s%lld:%02lld", negative ? "-" : "", static_cast<long long>(s / 60),
             static_cast<long long>(s % 60));
    return b;
}

std::string favouritesPath()
{
    const char *home = getenv("HOME");
    return std::string(home ? home : "") + "/.local/share/nexiloop/favourites.txt";
}

LockMediaScene::LockMediaScene()
{
    setName("lock-media-scene");
    // The cover, its blur and palette decode off the loop (the lock's own picture pool).
    m_picturesLoaded = isl::picturesLoaded().connect([this] { requestPaint(); });
    m_frame.setInterval(std::chrono::milliseconds(66));
    m_frame.onTimeout = [this] { frame(); };
}

double LockMediaScene::k() const
{
    return std::clamp(geometry().width / 1024.0, 0.8, 2.4);
}

void LockMediaScene::setLayout(const std::string &layout)
{
    if (layout == m_layout)
        return;
    m_layout = layout;
    m_menuOpen = false;
    m_lyricLine = -1;
    m_queueScroll = 0;
    updateDepth();
    requestPaint();
}

void LockMediaScene::setMedia(LockMedia media)
{
    if (media.url != m_media.url || media.title != m_media.title)
        m_lyricLine = -1;
    m_media = std::move(media);
    updateDepth();
    setActive(m_active);
    requestPaint();
}

void LockMediaScene::setPrivacy(bool lyrics, bool queue, bool controls)
{
    m_showLyrics = lyrics;
    m_showQueue = queue;
    m_showControls = controls;
    requestPaint();
}

void LockMediaScene::releasePictures()
{
    m_picturesReleased = true;
    const size_t bytes = isl::pictureBytes(isl::PicturePool::Lock);
    isl::releasePictures(isl::PicturePool::Lock);
    std::fprintf(stderr, "lock: pictures released after unlock (%zu bytes)\n", bytes);
}

void LockMediaScene::setActive(bool active)
{
    m_active = active;
    if (active)
        m_picturesReleased = false;
    // The lock repaints once a second with each read of the player; faster frames only for the
    // word highlight in Live Lyrics (4 a second) and the Ken Burns drift when it is on (10 a
    // second), as a full-screen repaint is costly on software rendering.
    const bool drift = m_kenBurns && !isl::reduceMotion() && showsArt();
    const bool words = m_layout == "lyrics" && m_showLyrics && showsArt() && m_media.playing && !m_media.lyrics.empty();
    const auto rate = std::chrono::milliseconds(drift ? 100 : 250);
    if (active && (drift || words)) {
        if (!m_frame.isActive() || m_frame.interval() != rate) {
            m_frame.stop();
            m_frame.setInterval(rate);
            m_frame.start();
        }
    } else {
        m_frame.stop();
    }
}

void LockMediaScene::setPodRevealed(bool revealed)
{
    if (revealed == m_podRevealed)
        return;
    m_podRevealed = revealed;
    requestPaint();
}

LockMediaScene::~LockMediaScene()
{
    *m_alive = false;
    // G2: the full-screen cover and depth layer go with the lock.
    isl::releasePictures(isl::PicturePool::Lock);
}

double LockMediaScene::artZoom() const
{
    // L04: a slow Ken Burns drift (still with Reduce Motion or Lock/MotionArt off).
    if (!m_kenBurns || isl::reduceMotion())
        return 1.0;
    return 1.04 + 0.035 * std::sin(secondsSince(m_start) * 2 * M_PI / 40);
}

ui::PointF LockMediaScene::artPan() const
{
    if (!m_kenBurns || isl::reduceMotion())
        return {};
    return {14 * k() * std::sin(secondsSince(m_start) * 2 * M_PI / 55), 0};
}

bool LockMediaScene::showsArt() const
{
    return m_media.present;
}

void LockMediaScene::frame()
{
    requestPaint();
}

int64_t LockMediaScene::shownPositionUs() const
{
    int64_t pos = m_media.positionUs;
    if (m_media.playing)
        pos += int64_t(secondsSince(m_media.at) * 1e6);
    if (m_media.lengthUs > 0)
        pos = std::min(pos, m_media.lengthUs);
    return std::max<int64_t>(0, pos);
}

RectF LockMediaScene::clusterColumn() const
{
    const double w = geometry().width, h = geometry().height, u = k();
    const double height = 160 * u;
    if (m_layout == "full-art") {
        const double width = std::min(w - 48, std::max(354 * u, w * 0.32));
        double top = h * 0.60;
        if (m_podRevealed && m_podTop > 0)
            top = std::min(top, m_podTop - 28 * u - height);
        return {(w - width) / 2, top, width, height};
    }
    double top = h * 0.61;
    if (m_podRevealed && m_podTop > 0)
        top = std::min(top, m_podTop - 28 * u - height);
    return {w * 0.075, top, w * 0.332, height};
}

RectF LockMediaScene::artRect() const
{
    const double w = geometry().width, h = geometry().height;
    return m_layout == "full-art" ? RectF {0, 0, w, h} : RectF {0, 0, w * 0.62, h};
}

void LockMediaScene::hit(const RectF &r, std::function<void()> action)
{
    m_hits.push_back({r, std::move(action)});
}

void LockMediaScene::control(const std::string &command, double value)
{
    // The lock never answers for the media: it hands the command to the shell, which owns the player.
    if (lockMediaControl())
        lockMediaControl()(command, value);
    // Show the change at once; the next read from the player confirms it.
    if (command == "play") {
        m_media.positionUs = shownPositionUs();
        m_media.at = std::chrono::steady_clock::now();
        m_media.playing = !m_media.playing;
    } else if (command == "shuffle") {
        m_media.shuffle = !m_media.shuffle;
    } else if (command == "loop") {
        m_media.loop = m_media.loop == "None" ? "Playlist" : m_media.loop == "Playlist" ? "Track" : "None";
    } else if (command == "volume") {
        m_media.volume = value;
    } else if (command == "seek") {
        m_media.positionUs = int64_t(value);
        m_media.at = std::chrono::steady_clock::now();
    } else if (command == "output") {
        m_outputToast = "output";
        m_outputAt = std::chrono::steady_clock::now();
    }
    requestPaint();
}

bool LockMediaScene::favourite() const
{
    std::ifstream in(favouritesPath());
    const std::string key = m_media.artist + "\t" + m_media.title;
    std::string line;
    while (std::getline(in, line))
        if (line == key)
            return true;
    return false;
}

void LockMediaScene::toggleFavourite()
{
    const std::string key = m_media.artist + "\t" + m_media.title;
    std::vector<std::string> lines;
    bool had = false;
    {
        std::ifstream in(favouritesPath());
        std::string line;
        while (std::getline(in, line)) {
            if (line == key)
                had = true;
            else if (!line.empty())
                lines.push_back(line);
        }
    }
    if (!had)
        lines.push_back(key);
    std::string out;
    for (const std::string &l : lines)
        out += l + "\n";
    const std::string path = favouritesPath();
    const std::string dir = path.substr(0, path.rfind('/'));
    for (size_t i = 1; i <= dir.size(); ++i)
        if (i == dir.size() || dir[i] == '/')
            mkdir(dir.substr(0, i).c_str(), 0755);
    isl::writeFileAtomic(path, out);
    requestPaint();
}

void LockMediaScene::updateDepth()
{
    // L03: the subject of the cover drawn over the clock, when the on-demand "segment" model is
    // installed and the cover has a clear subject. Computed once per cover, off the main loop.
    if (m_layout != "full-art" || m_media.art.empty() || m_media.art == m_depthFor || m_depthRunning)
        return;
    m_depthFor = m_media.art;
    m_depthCutout.clear();
    if (!fileExists("/usr/bin/nexiloop-segment") || !fileExists("/usr/share/nexiloop/models/u2netp.onnx"))
        return;
    const char *home = getenv("HOME");
    const std::string dir = std::string(home ? home : "/tmp") + "/.cache/nexiloop/depth";
    mkdir((std::string(home ? home : "/tmp") + "/.cache").c_str(), 0755);
    mkdir((std::string(home ? home : "/tmp") + "/.cache/nexiloop").c_str(), 0755);
    mkdir(dir.c_str(), 0755);
    const std::string out = dir + "/" + std::to_string(std::hash<std::string>()(m_media.art)) + ".png";
    const std::string stats = out + ".stats";
    const auto use = [this, out](const std::string &report) {
        double subject = 0, peak = 0;
        // The report can carry the runtime's own log lines before ours: find our line.
        const size_t at = report.rfind("subject=");
        if (at != std::string::npos)
            sscanf(report.c_str() + at, "subject=%lf peak=%lf", &subject, &peak);
        // A plain gradient has no salient subject: a low peak, or "everything" or "nothing".
        if (peak > 0.6 && subject > 0.04 && subject < 0.75)
            m_depthCutout = out;
        requestPaint();
    };
    if (fileExists(out) && fileExists(stats)) {
        use(isl::readFile(stats, 256));
        return;
    }
    m_depthRunning = true;
    auto alive = m_alive;
    const std::string art = m_media.art;
    isl::runAsync({"/usr/bin/nexiloop-segment", "--input", art, "--output", out, "--full", "--stats"},
                  [this, alive, use, stats, art](int code, std::string report) {
                      // The cache is kept even when the lock screen closed meanwhile (the cutout takes
                      // minutes on a slow CPU): the next lock uses it straight away.
                      if (code == 0)
                          isl::writeFileAtomic(stats, report);
                      if (!*alive)
                          return;
                      m_depthRunning = false;
                      if (code == 0 && art == m_media.art)
                          use(report);
                  });
}

// ---- Painting ----------------------------------------------------------------

void LockMediaScene::paint(ui::Painter &p)
{
    m_hits.clear();
    const RectF all {0, 0, geometry().width, geometry().height};
    if (showsArt()) {
        paintBackdrop(p, all);
        if (m_layout == "lyrics")
            paintLyrics(p, {all.width * 0.515, 0, all.width * 0.405, all.height});
        else if (m_layout == "playing-next")
            paintQueue(p, {all.width * 0.55, 0, all.width * 0.36, all.height});
        if (!depthActive())
            paintOverlay(p);
    }
    paintPomodoro(p, all);
}

void LockMediaScene::paintOverlay(ui::Painter &p)
{
    const RectF all {0, 0, geometry().width, geometry().height};
    if (m_showControls)
        paintCluster(p, clusterColumn());
    paintCorners(p, all);
    if (m_menuOpen)
        paintMenu(p);
}

void LockMediaScene::paintBackdrop(ui::Painter &p, const RectF &all)
{
    const double t = secondsSince(m_start);
    const bool still = !m_kenBurns || isl::reduceMotion();
    const double zoom = artZoom();
    const ui::PointF pan = artPan();
    p.fillRect(all, kBlack);
    // Hidden after unlock with its pictures released: nothing is decoded again until the next lock.
    if (m_picturesReleased)
        return;
    const ui::RasterImage *blurred = m_media.art.empty() ? nullptr : isl::blurredPicture(m_media.art, 96, isl::PicturePool::Lock);
    const ui::RasterImage *art = m_media.art.empty() ? nullptr : isl::picture(m_media.art, 1600, isl::PicturePool::Lock);
    const isl::Palette pal = m_media.art.empty() ? isl::Palette {} : isl::palette(m_media.art);
    // The blurred 1.3x fill under everything (and the whole backdrop with no art).
    if (blurred)
        isl::drawCover(p, *blurred, all, 1.3);
    else
        p.fillPath([&] {
            ui::Path r;
            r.moveTo(0, 0);
            r.lineTo(all.width, 0);
            r.lineTo(all.width, all.height);
            r.lineTo(0, all.height);
            r.close();
            return r;
        }(), ui::LinearGradient::vertical(all, Color::rgb(0x2A2D3A), Color::rgb(0x0B0C10)));
    if (m_layout == "full-art") {
        if (art)
            isl::drawCover(p, *art, all, zoom, pan);
    } else {
        // L09: the ambient wash, the cover's three dominant colours drifting on the right over a
        // base of the cover's darkened main colour; the art melts into it with no seam.
        const RectF left = artRect();
        const Color washEdge = pal.valid ? mix(pal.a, kBlack, 0.35) : Color::rgb(0x15161C);
        const RectF right {left.right() - 1, 0, all.width - left.right() + 1, all.height};
        // Opaque: the 96 px blurred cover under it upscales into visible blocks on a wide screen.
        p.fillRect(right, washEdge);
        if (pal.valid) {
            const Color cs[3] = {pal.a, pal.b, pal.c};
            for (int i = 0; i < 3; ++i) {
                const double phase = still ? 0 : std::sin(t * 2 * M_PI / (30 + 7 * i) + i);
                const double cy = all.height * (0.2 + 0.3 * i) + 40 * k() * phase;
                // Each half fills only its own side of the band's centre: a gradient pads its first
                // stop beyond the start, so one rect for both halves left a hard edge at the band's top.
                const double half = all.height * 0.35;
                const RectF top {right.x, cy - half, right.width, half};
                const RectF bottom {right.x, cy, right.width, half};
                edge(p, top, {top.x, cy}, {top.x, top.y}, cs[i].withAlpha(0.30));
                edge(p, bottom, {bottom.x, cy}, {bottom.x, bottom.bottom()}, cs[i].withAlpha(0.30));
            }
        }
        if (art)
            isl::drawCover(p, *art, left, zoom, pan);
        // The art melts into the base, and the bands' left edge melts into the art's fade.
        edge(p, {left.width * 0.62, 0, left.width * 0.38 + 1, all.height}, {left.right(), 0},
             {left.width * 0.62, 0}, washEdge);
        edge(p, {right.x, 0, all.width * 0.16, all.height}, {right.x, 0}, {right.x + all.width * 0.16, 0},
             washEdge);
    }
    // Vignette and the bottom gradient the controls sit on.
    const Color v = kBlack.withAlpha(0.32);
    edge(p, {0, 0, all.width, all.height * 0.22}, {0, 0}, {0, all.height * 0.22}, kBlack.withAlpha(0.38));
    edge(p, {0, 0, all.width * 0.14, all.height}, {0, 0}, {all.width * 0.14, 0}, v);
    edge(p, {all.width * 0.86, 0, all.width * 0.14, all.height}, {all.width, 0}, {all.width * 0.86, 0}, v);
    edge(p, {0, all.height * 0.45, all.width, all.height * 0.55}, {0, all.height}, {0, all.height * 0.45},
         kBlack.withAlpha(0.72));
}

void LockMediaScene::paintCluster(ui::Painter &p, const RectF &c)
{
    const double u = k();
    const Color dim = kWhite.withAlpha(0.6);
    // Title, artist, favourite and more.
    const bool fav = favourite();
    const RectF star {c.right() - 52 * u, c.y + 4 * u, 18 * u, 18 * u};
    const RectF more {c.right() - 20 * u, c.y + 4 * u, 18 * u, 18 * u};
    isl::text(p, m_media.title.empty() ? std::string("Unknown title") : m_media.title,
              {c.x, c.y, c.width - 64 * u, 17 * u}, 13 * u, 700, kWhite);
    isl::text(p, m_media.artist.empty() ? m_media.player : m_media.artist, {c.x, c.y + 18 * u, c.width - 64 * u, 17 * u},
              13 * u, 400, dim);
    isl::icon(p, fav ? "star-bold" : "star-linear", star, fav ? kWhite : dim);
    isl::icon(p, "menu-dots-bold", more, dim);
    hit(star.adjusted(-6 * u, -6 * u, 6 * u, 6 * u), [this] { toggleFavourite(); });
    hit(more.adjusted(-6 * u, -6 * u, 6 * u, 6 * u), [this, more] {
        m_menuOpen = !m_menuOpen;
        m_menuAnchor = more;
        requestPaint();
    });

    // Scrubber with elapsed and remaining time.
    const int64_t len = m_media.lengthUs;
    const int64_t pos = m_drag == Drag::Scrub ? int64_t(m_dragValue * double(len)) : shownPositionUs();
    const double frac = len > 0 ? std::clamp(double(pos) / double(len), 0.0, 1.0) : 0;
    m_scrubRect = {c.x, c.y + 50 * u, c.width, 4 * u};
    p.fillRoundedRect(m_scrubRect, 2 * u, kWhite.withAlpha(0.28));
    p.fillRoundedRect({c.x, m_scrubRect.y, c.width * frac, m_scrubRect.height}, 2 * u, kWhite);
    isl::text(p, lockTime(pos), {c.x, c.y + 59 * u, 80 * u, 12 * u}, 9 * u, 500, dim, Align::Left, true);
    isl::text(p, len > 0 ? lockTime(len - pos, true) : std::string("--:--"), {c.right() - 80 * u, c.y + 59 * u, 80 * u, 12 * u},
              9 * u, 500, dim, Align::Right, true);

    // Shuffle, previous, play/pause, next, repeat.
    const double cy = c.y + 104 * u;
    const double mid = c.x + c.width / 2;
    const RectF prev {mid - 82 * u, cy - 13 * u, 32 * u, 26 * u};
    const RectF play {mid - 15 * u, cy - 17 * u, 30 * u, 34 * u};
    const RectF next {mid + 50 * u, cy - 13 * u, 32 * u, 26 * u};
    const RectF shuf {c.x, cy - 8 * u, 16 * u, 16 * u};
    const RectF rep {c.right() - 16 * u, cy - 8 * u, 16 * u, 16 * u};
    isl::icon(p, "rewind-back-bold", prev, kWhite);
    isl::icon(p, m_media.playing ? "pause-bold" : "play-bold", play, kWhite);
    isl::icon(p, "rewind-forward-bold", next, kWhite);
    const bool loopOn = !m_media.loop.empty() && m_media.loop != "None";
    if (m_media.shuffle)
        p.fillRoundedRect(shuf.adjusted(-6 * u, -6 * u, 6 * u, 6 * u), 6 * u, kWhite.withAlpha(0.22));
    if (loopOn)
        p.fillRoundedRect(rep.adjusted(-6 * u, -6 * u, 6 * u, 6 * u), 6 * u, kWhite.withAlpha(0.22));
    isl::icon(p, "shuffle-linear", shuf, m_media.shuffle ? kWhite : dim);
    isl::icon(p, "repeat-linear", rep, loopOn ? kWhite : dim);
    if (m_media.loop == "Track")
        isl::text(p, "1", {rep.right() - 3 * u, rep.y - 6 * u, 10 * u, 10 * u}, 7.5 * u, 800, kWhite);
    hit(prev.adjusted(-8 * u, -8 * u, 8 * u, 8 * u), [this] { control("prev"); });
    hit(play.adjusted(-10 * u, -8 * u, 10 * u, 8 * u), [this] { control("play"); });
    hit(next.adjusted(-8 * u, -8 * u, 8 * u, 8 * u), [this] { control("next"); });
    hit(shuf.adjusted(-8 * u, -8 * u, 8 * u, 8 * u), [this] { control("shuffle"); });
    hit(rep.adjusted(-8 * u, -8 * u, 8 * u, 8 * u), [this] { control("loop"); });

    // Volume.
    const double vy = c.y + 146 * u;
    const double vol = m_drag == Drag::Volume ? m_dragValue : m_media.volume;
    isl::icon(p, "volume-loud-linear", {c.x, vy - 5 * u, 10 * u, 10 * u}, dim);
    isl::icon(p, "volume-loud-bold", {c.right() - 12 * u, vy - 6 * u, 12 * u, 12 * u}, dim);
    m_volumeRect = {c.x + 20 * u, vy - 1.5 * u, c.width - 42 * u, 3 * u};
    p.fillRoundedRect(m_volumeRect, 1.5 * u, kWhite.withAlpha(0.28));
    if (vol >= 0)
        p.fillRoundedRect({m_volumeRect.x, m_volumeRect.y, m_volumeRect.width * std::clamp(vol, 0.0, 1.0), m_volumeRect.height},
                          1.5 * u, kWhite.withAlpha(0.85));
}

void LockMediaScene::paintLyrics(ui::Painter &p, const RectF &col)
{
    const double u = k();
    if (!m_showLyrics) {
        isl::text(p, "Lyrics are hidden while locked", {col.x, col.y + col.height * 0.16, col.width, 30 * u}, 16 * u, 700,
                  kWhite.withAlpha(0.55));
        return;
    }
    const auto &lines = m_media.lyrics;
    if (lines.empty()) {
        isl::text(p, "No lyrics for this track", {col.x, col.y + col.height * 0.16, col.width, 30 * u}, 20 * u, 700,
                  kWhite.withAlpha(0.6));
        isl::text(p, "Lyrics come from a .lrc file beside the track, or LRCLIB when online.",
                  {col.x, col.y + col.height * 0.16 + 34 * u, col.width, 18 * u}, 10.5 * u, 500, kWhite.withAlpha(0.45));
        return;
    }
    const int64_t posMs = shownPositionUs() / 1000;
    int cur = isl::currentLyricLine(lines, posMs);
    if (cur != m_lyricLine) {
        // A 400 ms glide of the column up by the line that just finished.
        const double moved = m_lyricLine >= 0 && cur == m_lyricLine + 1 ? 36 * u : 0;
        m_lyricFrom = moved;
        m_lyricAt = std::chrono::steady_clock::now();
        m_lyricLine = cur;
    }
    const double glide = isl::reduceMotion() ? 0 : m_lyricFrom * (1 - easeOut(secondsSince(m_lyricAt) / 0.4));
    p.save();
    p.clip(col);
    double y = col.y + col.height * 0.13 + glide;
    const int first = std::max(0, cur - 1);
    // The line just sung, above and faint.
    for (int i = first; i < int(lines.size()) && y < col.bottom(); ++i) {
        const bool active = i == cur;
        const double size = (active ? 22 : 20) * u;
        const auto rows = isl::wrap(lines[size_t(i)].text.empty() ? "♪" : lines[size_t(i)].text, col.width, size, 700, 3);
        const double lineH = size * 1.28;
        if (i < cur) {
            // Above the active line: one row, mostly scrolled out.
            const double h = lineH * double(rows.size());
            isl::text(p, rows.back(), {col.x, y - h * 0.55, col.width, lineH}, size, 700, kWhite.withAlpha(0.18));
            continue;
        }
        if (active) {
            const double prog = isl::lyricLineProgress(lines, i, posMs, m_media.lengthUs / 1000);
            const size_t sung = isl::lyricSungBytes(lines[size_t(i)], prog);
            size_t offset = 0;
            for (const std::string &row : rows) {
                isl::text(p, row, {col.x, y, col.width, lineH}, size, 700, kWhite.withAlpha(0.42));
                if (sung > offset) {
                    const std::string part = row.substr(0, std::min(row.size(), sung - offset));
                    isl::text(p, part, {col.x, y, col.width, lineH}, size, 700, kWhite);
                }
                offset += row.size() + 1;
                y += lineH;
            }
            y += 22 * u;
        } else {
            static const double fade[] = {0.4, 0.32, 0.25, 0.19, 0.14, 0.1, 0.07};
            const double a = fade[std::min<size_t>(size_t(i - cur - 1), 6)];
            for (const std::string &row : rows) {
                isl::text(p, row, {col.x, y, col.width, lineH}, size, 700, kWhite.withAlpha(a));
                y += lineH;
            }
            y += 18 * u;
        }
    }
    p.restore();
    if (m_media.lyricsSource == "lrclib")
        isl::text(p, "Lyrics: LRCLIB", {col.x, col.bottom() - 34 * u, col.width, 14 * u}, 9 * u, 500, kWhite.withAlpha(0.35));
}

void LockMediaScene::paintQueue(ui::Painter &p, const RectF &col)
{
    const double u = k();
    const double top = col.y + col.height * 0.115;
    isl::text(p, "Playing Next", {col.x, top, col.width * 0.6, 22 * u}, 16 * u, 700, kWhite);
    isl::text(p, m_media.queueHeading.empty() || m_media.queueHeading == "Up Next" ? std::string("Continue Playing")
                                                                                   : m_media.queueHeading,
              {col.x, top + 21 * u, col.width * 0.6, 14 * u}, 10.5 * u, 500, kWhite.withAlpha(0.6));
    // Shuffle and repeat capsules.
    const RectF shuf {col.right() - 92 * u, top + 2 * u, 42 * u, 24 * u};
    const RectF rep {col.right() - 44 * u, top + 2 * u, 42 * u, 24 * u};
    const bool loopOn = !m_media.loop.empty() && m_media.loop != "None";
    glass(p, shuf, m_media.shuffle ? 0.36 : 0.14);
    glass(p, rep, loopOn ? 0.36 : 0.14);
    isl::icon(p, "shuffle-linear", {shuf.x + 14 * u, shuf.y + 5 * u, 14 * u, 14 * u}, kWhite);
    isl::icon(p, "repeat-linear", {rep.x + 14 * u, rep.y + 5 * u, 14 * u, 14 * u}, kWhite);
    hit(shuf, [this] { control("shuffle"); });
    hit(rep, [this] { control("loop"); });
    if (!m_showQueue) {
        isl::text(p, "The queue is hidden while locked", {col.x, top + 64 * u, col.width, 18 * u}, 12 * u, 600,
                  kWhite.withAlpha(0.55));
        return;
    }
    // The tracks after the current one.
    std::vector<const LockMedia::Row *> rows;
    bool after = std::none_of(m_media.queue.begin(), m_media.queue.end(), [](const auto &r) { return r.current; });
    for (const auto &r : m_media.queue) {
        if (after)
            rows.push_back(&r);
        if (r.current)
            after = true;
    }
    const RectF list {col.x, top + 48 * u, col.width, col.bottom() - top - 48 * u - 90 * u};
    if (rows.empty()) {
        isl::text(p, m_media.queue.empty() ? "This player doesn't share its queue" : "Nothing after this track",
                  {list.x, list.y + 16 * u, list.width, 18 * u}, 12 * u, 600, kWhite.withAlpha(0.55));
        return;
    }
    const double rowH = 52.5 * u;
    const double maxScroll = std::max(0.0, rows.size() * rowH - list.height);
    m_queueScroll = std::clamp(m_queueScroll, 0.0, maxScroll);
    p.save();
    p.clip(list);
    double y = list.y - m_queueScroll;
    for (const LockMedia::Row *r : rows) {
        if (y + rowH >= list.y && y <= list.bottom()) {
            const RectF art {list.x, y + 6 * u, 40 * u, 40 * u};
            const ui::RasterImage *img = r->art.empty() || m_picturesReleased ? nullptr : isl::picture(r->art, 128, isl::PicturePool::Lock);
            if (img) {
                p.save();
                p.clip(art);
                isl::drawCover(p, *img, art);
                p.restore();
            } else {
                p.fillRoundedRect(art, 4 * u, kWhite.withAlpha(0.12));
                isl::icon(p, "music-note-2-linear", art.adjusted(11 * u, 11 * u, -11 * u, -11 * u), kWhite.withAlpha(0.6));
            }
            // A track known only by its file name has no artist line: the title sits centred.
            const double titleY = r->artist.empty() ? y + 20 * u : y + 12 * u;
            isl::text(p, r->title, {art.right() + 12 * u, titleY, list.width - 60 * u, 16 * u}, 12 * u, 600, kWhite);
            if (!r->artist.empty())
                isl::text(p, r->artist, {art.right() + 12 * u, y + 29 * u, list.width - 60 * u, 14 * u}, 10.5 * u, 500,
                          kWhite.withAlpha(0.6));
            p.drawHorizontalLine(art.right() + 12 * u, y + rowH - 0.5, list.width - 52 * u, kWhite.withAlpha(0.12));
        }
        y += rowH;
    }
    p.restore();
}

void LockMediaScene::paintCorners(ui::Painter &p, const RectF &all)
{
    const double u = k();
    // L08: the output button, bottom left.
    const RectF out {all.width * 0.075 - 15 * u, all.height * 0.95 - 15 * u, 30 * u, 30 * u};
    glass(p, out, 0.2);
    isl::icon(p, "laptop-minimalistic-linear", out.adjusted(8 * u, 8 * u, -8 * u, -8 * u), kWhite);
    hit(out, [this] { control("output"); });
    if (!m_outputToast.empty() && secondsSince(m_outputAt) < 2.5 && !m_media.output.empty())
        isl::text(p, m_media.output, {out.right() + 10 * u, out.y + 8 * u, 300 * u, 14 * u}, 11 * u, 600,
                  kWhite.withAlpha(0.85));
    // The layout pill, bottom right: Lyrics and Playing Next; the active one again goes back to Full Art.
    const RectF pill {all.width * 0.955 - 62 * u, out.y, 62 * u, 30 * u};
    glass(p, pill, 0.2);
    const RectF lyr {pill.x + 3 * u, pill.y + 3 * u, 24 * u, 24 * u};
    const RectF que {pill.right() - 27 * u, pill.y + 3 * u, 24 * u, 24 * u};
    const bool onLyrics = m_layout == "lyrics", onQueue = m_layout == "playing-next";
    if (onLyrics)
        p.fillEllipse(lyr, kWhite);
    if (onQueue)
        p.fillEllipse(que, kWhite);
    isl::icon(p, "chat-round-line-linear", lyr.adjusted(5 * u, 5 * u, -5 * u, -5 * u), onLyrics ? kBlack : kWhite);
    isl::icon(p, "list-linear", que.adjusted(5 * u, 5 * u, -5 * u, -5 * u), onQueue ? kBlack : kWhite);
    hit(lyr, [this, onLyrics] {
        if (onLayoutPicked)
            onLayoutPicked(onLyrics ? "full-art" : "lyrics");
    });
    hit(que, [this, onQueue] {
        if (onLayoutPicked)
            onLayoutPicked(onQueue ? "full-art" : "playing-next");
    });
}

void LockMediaScene::paintMenu(ui::Painter &p)
{
    const double u = k();
    static const std::pair<const char *, const char *> items[] = {
            {"full-art", "Full Art"}, {"lyrics", "Live Lyrics"}, {"playing-next", "Playing Next"}};
    const RectF menu {m_menuAnchor.right() - 170 * u, m_menuAnchor.y - 112 * u, 170 * u, 102 * u};
    p.drawShadow(menu, 12 * u, 18 * u, kBlack.withAlpha(0.4));
    p.fillRoundedRect(menu, 12 * u, Color {38, 38, 42, 236});
    double y = menu.y + 6 * u;
    for (const auto &[id, name] : items) {
        const RectF row {menu.x + 6 * u, y, menu.width - 12 * u, 30 * u};
        if (m_layout == id)
            p.fillRoundedRect(row, 7 * u, kWhite.withAlpha(0.12));
        isl::text(p, name, row.adjusted(10 * u, 7 * u, -10 * u, 0), 12 * u, 600, kWhite);
        hit(row, [this, layout = std::string(id)] {
            m_menuOpen = false;
            if (onLayoutPicked)
                onLayoutPicked(layout);
            requestPaint();
        });
        y += 30 * u;
    }
}

void LockMediaScene::paintPomodoro(ui::Painter &p, const RectF &all)
{
    if (!m_media.pomodoroRunning)
        return;
    const double u = k();
    // L14: under the clock in Full Art and the classic layouts, top left beside the columns.
    const bool side = showsArt() && m_layout != "full-art";
    const double w = 158 * u, h = 34 * u;
    const RectF cap = side ? RectF {all.width * 0.075, all.height * 0.06, w, h}
                           : RectF {(all.width - w) / 2, m_pomodoroY > 0 ? m_pomodoroY : all.height * 0.22, w, h};
    p.fillRoundedRect(cap, h / 2, kBlack.withAlpha(0.35));
    p.strokeRoundedRect(cap, h / 2, kWhite.withAlpha(0.16));
    const Color accent = m_media.pomodoroBreak ? isl::tok::green : isl::tok::coral;
    const double frac = m_media.pomodoroLength > 0
            ? 1 - double(m_media.pomodoroRemaining) / double(m_media.pomodoroLength)
            : 0;
    isl::ringArc(p, {cap.x + 18 * u, cap.y + h / 2}, 9 * u, 2.6 * u, frac, accent, kWhite.withAlpha(0.18));
    char b[16];
    snprintf(b, sizeof b, "%d:%02d", m_media.pomodoroRemaining / 60, m_media.pomodoroRemaining % 60);
    isl::text(p, m_media.pomodoroBreak ? "Break" : "Focus", {cap.x + 34 * u, cap.y + 9 * u, 60 * u, 16 * u}, 12 * u, 600,
              kWhite.withAlpha(0.75));
    isl::text(p, b, {cap.x + 34 * u, cap.y + 8 * u, cap.width - 48 * u, 18 * u}, 14 * u, 700, kWhite, Align::Right, true);
}

// ---- Input -------------------------------------------------------------------

void LockMediaScene::pointerPress(const ui::PointerEvent &event)
{
    const ui::PointF at = event.position;
    if (showsArt() && m_showControls) {
        if (m_scrubRect.adjusted(0, -10 * k(), 0, 10 * k()).contains(at) && m_media.canSeek && m_media.lengthUs > 0) {
            m_drag = Drag::Scrub;
            m_dragValue = std::clamp((at.x - m_scrubRect.x) / m_scrubRect.width, 0.0, 1.0);
            requestPaint();
            return;
        }
        if (m_volumeRect.adjusted(0, -10 * k(), 0, 10 * k()).contains(at) && m_media.volume >= 0) {
            m_drag = Drag::Volume;
            m_dragValue = std::clamp((at.x - m_volumeRect.x) / m_volumeRect.width, 0.0, 1.0);
            control("volume", m_dragValue);
            return;
        }
    }
    for (auto it = m_hits.rbegin(); it != m_hits.rend(); ++it) {
        if (it->first.contains(at)) {
            const auto action = it->second;
            action();
            return;
        }
    }
    if (m_menuOpen) {
        m_menuOpen = false;
        requestPaint();
        return;
    }
    if (onBackgroundPressed)
        onBackgroundPressed();
}

void LockMediaScene::pointerMove(const ui::PointerEvent &event)
{
    if (m_drag == Drag::Scrub) {
        m_dragValue = std::clamp((event.position.x - m_scrubRect.x) / m_scrubRect.width, 0.0, 1.0);
        requestPaint();
    } else if (m_drag == Drag::Volume) {
        m_dragValue = std::clamp((event.position.x - m_volumeRect.x) / m_volumeRect.width, 0.0, 1.0);
        control("volume", m_dragValue);
    }
}

void LockMediaScene::pointerRelease(const ui::PointerEvent &)
{
    if (m_drag == Drag::Scrub)
        control("seek", m_dragValue * double(m_media.lengthUs));
    m_drag = Drag::None;
    requestPaint();
}

bool LockMediaScene::scroll(const ui::ScrollEvent &event)
{
    if (!showsArt() || m_layout != "playing-next")
        return false;
    m_queueScroll += event.deltaY;
    requestPaint();
    return true;
}

// ---- Depth -------------------------------------------------------------------

LockDepthLayer::LockDepthLayer(LockMediaScene *scene)
    : m_scene(scene)
{
    m_picturesLoaded = isl::picturesLoaded().connect([this] { requestPaint(); });
}

void LockDepthLayer::paint(ui::Painter &p)
{
    if (!m_scene || !m_scene->depthActive())
        return;
    // The cutout is the cover's size, so it lands on the subject when drawn as the cover is.
    if (const ui::RasterImage *cut = isl::picture(m_scene->depthCutout(), 1600, isl::PicturePool::Lock))
        isl::drawCover(p, *cut, m_scene->artRect(), m_scene->artZoom(), m_scene->artPan());
    // The controls stay above the subject.
    m_scene->paintOverlay(p);
}

} // namespace cutefish::auth
