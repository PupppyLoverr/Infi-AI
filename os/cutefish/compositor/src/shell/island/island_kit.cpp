// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <unistd.h>
#include "shell/island/island_kit.h"

#include <chrono>
#include <sys/stat.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <list>
#include <tuple>
#include <map>
#include <sstream>
#include <unordered_map>
#include <array>
#include <functional>

#include "shell/nexiloop/nexiloop_config.h"
#include "base/thread_pool.h"
#include "ui/bitmap.h"
#include "ui/image.h"
#include "ui/image_info.h"
#include "ui/label.h"

namespace cutefish::shell::island {

// ---- Text ------------------------------------------------------------------

bool visible(const ui::Painter &p, const ui::RectF &r)
{
    const ui::RectF c = p.clipBounds();
    return r.x < c.x + c.width && r.x + r.width > c.x && r.y < c.y + c.height && r.y + r.height > c.y;
}

namespace {
// Label's paint, callable from immediate-mode drawing.
class TextLabel : public ui::Label
{
public:
    using ui::Label::Label;
    using ui::Label::paintText;
};
// Keyed without the colour (painted with it), so a fade or a tint change reuses the layout.
struct TextKey {
    std::string text;
    int size100;
    int weight;
    bool tabular;
    int align;
    int width100, height100;
    bool operator==(const TextKey &) const = default;
};
struct TextKeyHash {
    size_t operator()(const TextKey &k) const
    {
        size_t h = std::hash<std::string>()(k.text);
        for (int v : {k.size100, k.weight, int(k.tabular), k.align, k.width100, k.height100})
            h = h * 1000003u ^ size_t(v);
        return h;
    }
};
// G2/G3: at most kLabels laid-out paragraphs, least recently drawn out first; widths are kept
// as numbers only (a measured prefix keeps no paragraph).
constexpr size_t kLabels = 256, kWidths = 4096;
struct TextCache {
    using Order = std::list<TextKey>;
    struct Slot {
        std::unique_ptr<TextLabel> label;
        Order::iterator at;
    };
    std::unordered_map<TextKey, Slot, TextKeyHash> labels;
    Order order; // most recent first
    std::unordered_map<TextKey, double, TextKeyHash> widths;
};
TextCache &textCache()
{
    static TextCache cache;
    return cache;
}
std::string fontFamily()
{
    return nexiloop::Config::instance().value("Appearance/Font", "Inter");
}
std::unique_ptr<TextLabel> makeLabel(const std::string &s, double size, int weight, bool tabular, Align align,
                                     double width, double height)
{
    auto l = std::make_unique<TextLabel>(s);
    l->setFontFamily(fontFamily());
    l->setFontSize(size);
    l->setWeight(weight);
    if (tabular)
        l->setFontFeatures({{"tnum", 1}});
    l->setColor(tok::white);
    l->setElide(ui::Label::Elide::Right);
    l->setVerticallyCentered(true);
    l->setSubpixelAntialiasing(false);
    l->setTextAlignment(align == Align::Left     ? ui::Label::TextAlignment::Left
                        : align == Align::Center ? ui::Label::TextAlignment::Center
                                                 : ui::Label::TextAlignment::Right);
    l->setGeometry({0, 0, width, height});
    return l;
}
TextLabel *label(const std::string &s, double size, int weight, bool tabular, Align align, double width, double height)
{
    TextCache &cache = textCache();
    TextKey key {s, int(size * 100), weight, tabular, int(align), int(width * 100), int(height * 100)};
    auto it = cache.labels.find(key);
    if (it != cache.labels.end()) {
        cache.order.splice(cache.order.begin(), cache.order, it->second.at);
        return it->second.label.get();
    }
    while (cache.labels.size() >= kLabels && !cache.order.empty()) {
        cache.labels.erase(cache.order.back());
        cache.order.pop_back();
    }
    cache.order.push_front(key);
    auto &slot = cache.labels[std::move(key)];
    slot.label = makeLabel(s, size, weight, tabular, align, width, height);
    slot.at = cache.order.begin();
    return slot.label.get();
}
} // namespace

void releaseText()
{
    TextCache &cache = textCache();
    cache.labels.clear();
    cache.order.clear();
    cache.widths.clear();
    cache.widths.rehash(0);
    cache.labels.rehash(0);
}

double textWidth(const std::string &s, double size, int weight, bool tabular)
{
    if (s.empty())
        return 0;
    TextCache &cache = textCache();
    TextKey key {s, int(size * 100), weight, tabular, 0, 0, 0};
    if (auto it = cache.widths.find(key); it != cache.widths.end())
        return it->second;
    if (cache.widths.size() >= kWidths)
        cache.widths.clear();
    const double w = makeLabel(s, size, weight, tabular, Align::Left, 4000, size * 2)->sizeHint().width;
    cache.widths.emplace(std::move(key), w);
    return w;
}

double text(ui::Painter &p, const std::string &s, const ui::RectF &box, double size, int weight, ui::Color color,
            Align align, bool tabular)
{
    if (s.empty() || box.width <= 0 || box.height <= 0 || color.a == 0)
        return 0;
    // G3: a partial repaint (the live parts of a page) runs the whole page; text outside the
    // repainted part is neither laid out nor drawn.
    if (!visible(p, box))
        return std::min(box.width, textWidth(s, size, weight, tabular));
    TextLabel *l = label(s, size, weight, tabular, align, box.width, box.height);
    p.save();
    p.translate({box.x, box.y});
    l->paintText(p, {}, color);
    p.restore();
    return std::min(box.width, l->sizeHint().width);
}

double fittedSize(const std::string &s, double width, double size, double minSize, int weight, bool tabular)
{
    double at = size;
    while (at > minSize && textWidth(s, at, weight, tabular) > width)
        at = std::max(minSize, at - 0.5);
    return at;
}

double fitText(ui::Painter &p, const std::string &s, const ui::RectF &box, double size, double minSize, int weight,
               ui::Color color, Align align, bool tabular)
{
    return text(p, s, box, fittedSize(s, box.width, size, minSize, weight, tabular), weight, color, align, tabular);
}

// ---- Icons -----------------------------------------------------------------

std::string iconPath(const std::string &name)
{
    // Dove's K22 icon pack first (the notch's own look, written under the Solar names by
    // os/nexiloop/dove-icons/apply.py), then the Solar file for the few glyphs K22 has no
    // match for (weather, battery, Bluetooth...). Answers are memoised: one stat per name.
    static const std::string k22 = [] {
        const char *env = getenv("NEXILOOP_ISLAND_K22_ICONS");
        return std::string(env && *env ? env : "/usr/share/nexiloop/island/icons/k22");
    }();
    static const std::string dir = [] {
        const char *env = getenv("NEXILOOP_ISLAND_ICONS");
        return std::string(env && *env ? env : "/usr/share/nexiloop/island/icons/solar");
    }();
    static std::unordered_map<std::string, std::string> resolved;
    if (auto it = resolved.find(name); it != resolved.end())
        return it->second;
    std::string path = k22 + "/" + name + ".svg";
    if (access(path.c_str(), R_OK) != 0)
        path = dir + "/" + name + ".svg";
    return resolved.emplace(name, path).first->second;
}

static bool parseColor(const std::string &v, ui::Color &out)
{
    static const std::pair<const char *, uint32_t> names[] = {
            {"blue", 0x0A84FF},   {"indigo", 0x797BF9}, {"purple", 0xBF5AF2}, {"pink", 0xFF5C8A},  {"red", 0xF93E42},
            {"orange", 0xFB8A02}, {"yellow", 0xFFD60A}, {"green", 0x30D158},  {"teal", 0x66E1C4},  {"white", 0xF5F5F7},
            {"black", 0x000000},  {"graphite", 0x1C1C1E}, {"midnight", 0x0A1024}, {"plum", 0x1C0F24}, {"forest", 0x0B1C13},
            {"espresso", 0x1E1510}, {"ocean", 0x061C26}};
    for (const auto &[name, rgb] : names) {
        if (v == name) {
            out = ui::Color::rgb(rgb);
            return true;
        }
    }
    if (v.size() == 7 && v[0] == '#') {
        char *end = nullptr;
        const unsigned long rgb = strtoul(v.c_str() + 1, &end, 16);
        if (end && !*end) {
            out = ui::Color::rgb(uint32_t(rgb));
            return true;
        }
    }
    return false;
}

static Theme readTheme();

// Read at most four times a second: every icon asks, and the config stats its file per read.
Theme theme()
{
    static Theme cached;
    static std::chrono::steady_clock::time_point at;
    static bool loaded = false;
    const auto now = std::chrono::steady_clock::now();
    if (!loaded || now - at > std::chrono::milliseconds(250)) {
        cached = readTheme();
        at = now;
        loaded = true;
    }
    return cached;
}

static Theme readTheme()
{
    auto &config = nexiloop::Config::instance();
    Theme t;
    t.accented = parseColor(config.value("Island/Accent", ""), t.accent);
    parseColor(config.value("Island/Tint", "black"), t.tint);
    t.glow = config.flag("Island/Glow", false);
    const std::string corners = config.value("Island/Corners", "squircle");
    t.corners = corners == "soft" || corners == "sharp" ? corners : "squircle";
    const std::string icons = config.value("Island/Icons", "auto");
    t.icons = icons == "linear" || icons == "bold" ? icons : "auto";
    const std::string size = config.value("Island/IdleSize", "regular");
    t.idleSize = size == "small" || size == "large" ? size : "regular";
    return t;
}

// The icon in the theme's weight when the set has it; otherwise as asked for.
static const std::string &styled(const std::string &name)
{
    static std::string style;
    static std::unordered_map<std::string, std::string> cache;
    const std::string want = theme().icons;
    if (want != style) {
        style = want;
        cache.clear();
    }
    if (want == "auto")
        return name;
    auto it = cache.find(name);
    if (it != cache.end())
        return it->second;
    std::string out = name;
    const auto dash = name.rfind('-');
    if (dash != std::string::npos && (name.compare(dash, std::string::npos, "-linear") == 0 ||
                                      name.compare(dash, std::string::npos, "-bold") == 0)) {
        const std::string other = name.substr(0, dash) + "-" + want;
        struct stat st {};
        if (stat(iconPath(other).c_str(), &st) == 0)
            out = other;
    }
    return cache.emplace(name, out).first->second;
}

void icon(ui::Painter &p, const std::string &name, const ui::RectF &rect, ui::Color color)
{
    if (!visible(p, rect))
        return;
    p.drawSvg(iconPath(styled(name)), rect, color);
}

// ---- Shapes ----------------------------------------------------------------

ui::Path squircle(const ui::RectF &r, double radius)
{
    // Continuous corners: each curve starts 1.28 r from the corner and its
    // handles sit close to the corner, so curvature ramps up instead of
    // jumping as a circular arc does.
    ui::Path path;
    const double rad = std::min(radius, std::min(r.width, r.height) / 2);
    const double e = std::min(rad * 1.28, std::min(r.width, r.height) / 2);
    const double k = e * 0.36; // handle distance from the corner
    const double x0 = r.x, y0 = r.y, x1 = r.x + r.width, y1 = r.y + r.height;
    path.moveTo(x0 + e, y0);
    path.lineTo(x1 - e, y0);
    path.cubicTo(x1 - k, y0, x1, y0 + k, x1, y0 + e);
    path.lineTo(x1, y1 - e);
    path.cubicTo(x1, y1 - k, x1 - k, y1, x1 - e, y1);
    path.lineTo(x0 + e, y1);
    path.cubicTo(x0 + k, y1, x0, y1 - k, x0, y1 - e);
    path.lineTo(x0, y0 + e);
    path.cubicTo(x0, y0 + k, x0 + k, y0, x0 + e, y0);
    path.close();
    return path;
}

ui::Path earedBody(const ui::RectF &r, double radius, double ears)
{
    ui::Path path;
    const double x0 = r.x, y0 = r.y, x1 = r.x + r.width, y1 = r.y + r.height;
    const double rad = std::min(radius, std::min(r.width / 2, r.height));
    path.moveTo(x0 - ears, y0);
    path.lineTo(x1 + ears, y0);
    // Right ear: concave quarter circle down into the body's side.
    path.cubicTo(x1 + ears * 0.45, y0, x1, y0 + ears * 0.55, x1, y0 + ears);
    path.lineTo(x1, y1 - rad);
    path.cubicTo(x1, y1 - rad * 0.45, x1 - rad * 0.45, y1, x1 - rad, y1);
    path.lineTo(x0 + rad, y1);
    path.cubicTo(x0 + rad * 0.45, y1, x0, y1 - rad * 0.45, x0, y1 - rad);
    path.lineTo(x0, y0 + ears);
    path.cubicTo(x0, y0 + ears * 0.55, x0 - ears * 0.45, y0, x0 - ears, y0);
    path.close();
    return path;
}

void ringArc(ui::Painter &p, ui::PointF c, double radius, double width, double fraction, ui::Color fill,
             ui::Color track)
{
    const ui::RectF box {c.x - radius, c.y - radius, radius * 2, radius * 2};
    ui::Path t;
    t.arcTo(box, 90, -360);
    p.strokePath(t, track, width, ui::LineCap::Butt);
    fraction = std::clamp(fraction, 0.0, 1.0);
    if (fraction <= 0)
        return;
    ui::Path a;
    const ui::PointF start {c.x, c.y - radius};
    a.moveTo(start);
    a.arcTo(box, 90, -360 * fraction);
    p.strokePath(a, fill, width, ui::LineCap::Round);
}

void dashedRoundedRect(ui::Painter &p, const ui::RectF &r, double radius, ui::Color color, double dash)
{
    // Straight edges dashed; the corners drawn whole.
    const double rad = std::min(radius, std::min(r.width, r.height) / 2);
    const auto seg = [&](ui::PointF a, ui::PointF b) {
        const double len = std::hypot(b.x - a.x, b.y - a.y);
        for (double d = 0; d < len; d += dash * 2) {
            const double e = std::min(len, d + dash);
            p.drawLine({a.x + (b.x - a.x) * d / len, a.y + (b.y - a.y) * d / len},
                       {a.x + (b.x - a.x) * e / len, a.y + (b.y - a.y) * e / len}, color, p.scale() * 1.2);
        }
    };
    seg({r.x + rad, r.y}, {r.x + r.width - rad, r.y});
    seg({r.x + rad, r.y + r.height}, {r.x + r.width - rad, r.y + r.height});
    seg({r.x, r.y + rad}, {r.x, r.y + r.height - rad});
    seg({r.x + r.width, r.y + rad}, {r.x + r.width, r.y + r.height - rad});
    const double w = 1.2;
    const auto corner = [&](double cx, double cy, double start) {
        ui::Path a;
        const ui::RectF box {cx - rad, cy - rad, rad * 2, rad * 2};
        a.moveTo({cx + rad * std::cos(start * M_PI / 180), cy - rad * std::sin(start * M_PI / 180)});
        a.arcTo(box, start, 90);
        p.strokePath(a, color, w, ui::LineCap::Butt);
    };
    corner(r.x + r.width - rad, r.y + rad, 0);
    corner(r.x + rad, r.y + rad, 90);
    corner(r.x + rad, r.y + r.height - rad, 180);
    corner(r.x + r.width - rad, r.y + r.height - rad, 270);
}

void spinner(ui::Painter &p, ui::PointF c, double radius, double phase, ui::Color color)
{
    for (int i = 0; i < 8; ++i) {
        const double a = (i / 8.0 + phase) * 2 * M_PI;
        const double alpha = 0.25 + 0.75 * (i / 7.0);
        const double d = radius * 0.24;
        p.fillEllipse({c.x + std::cos(a) * radius - d / 2, c.y + std::sin(a) * radius - d / 2, d, d},
                      color.withAlpha(alpha * color.a / 255.0));
    }
}

// ---- Pictures --------------------------------------------------------------
//
// Two bounded pools (G2): the notch's (8 MB, freed when the island collapses) and the lock's
// (24 MB, its full-screen cover and depth layer, freed at unlock). Files decode, scale, blur and
// get their palette on the thread pool; a miss draws nothing (callers have a placeholder) and
// picturesLoaded() fires on the loop when the picture lands.

namespace {
struct PictureEntry {
    std::string key;
    ui::RasterImage image; // null for an unreadable file (remembered, so it is not retried)
    long long mtime = 0;
};
struct PendingDecode {
    long long mtime = 0;
    base::Job job;
};
struct PictureCache {
    std::list<PictureEntry> entries; // newest first
    std::map<std::string, PendingDecode> pending;
    size_t bytes = 0;
    size_t cap = 0;
};
PictureCache &pictures(PicturePool pool)
{
    static PictureCache notch {{}, {}, 0, 8u * 1024 * 1024};
    static PictureCache lock {{}, {}, 0, 24u * 1024 * 1024};
    return pool == PicturePool::Lock ? lock : notch;
}
long long mtimeOf(const std::string &path)
{
    struct stat st {};
    return stat(path.c_str(), &st) == 0 ? (long long)st.st_mtime : -1;
}
// Box-filter downscale of unpremultiplied ARGB.
// What a worker hands back: plain pixels (the RasterImage is made on the loop).
struct Pixels {
    int width = 0, height = 0;
    std::vector<uint32_t> px;
    bool premultiplied = true;
};
// The file decoded on the thread pool, scaled down while decoding to fit the box (JPEG scales in
// the decoder, so a 4000 px photo never lands whole); premultiplied 0xAARRGGBB.
Pixels decodeFit(const std::string &path, int box)
{
    // G2: ask for exactly the size the decoder makes by itself (JPEG: an eighth, a quarter, a
    // half or the whole, the smallest still covering the box), so nothing is drawn scaled: a
    // scaled draw builds mipmaps that Skia keeps in its process-wide cache (30 MB measured with
    // heaptrack after a few covers and shelf photos). The box filter below does the rest.
    base::Size want {box, box};
    if (FILE *f = fopen(path.c_str(), "rb")) {
        unsigned char head[8] = {};
        const size_t n = fread(head, 1, sizeof head, f);
        fclose(f);
        const std::string mime = n >= 3 && head[0] == 0xFF && head[1] == 0xD8 ? "image/jpeg"
                : n >= 8 && head[0] == 0x89 && head[1] == 'P' && head[2] == 'N' && head[3] == 'G' ? "image/png"
                                                                                                 : "";
        const ui::ImageInfo info = mime.empty() ? ui::ImageInfo {} : ui::readImageInfo(path, mime);
        if (info.width > 0 && info.height > 0) {
            int k = 1;
            if (mime == "image/jpeg")
                while (k < 8 && std::max(info.width, info.height) / (k * 2) >= box)
                    k *= 2;
            want = {(info.width + k - 1) / k, (info.height + k - 1) / k};
        }
    }
    const ui::Bitmap b = ui::Bitmap::decodeFile(path, want, ui::Bitmap::Scaling::Fit, true);
    if (b.isNull() || b.format() != ui::Bitmap::Format::Argb32Premultiplied)
        return {};
    Pixels out {b.width(), b.height(), std::vector<uint32_t>(size_t(b.width()) * size_t(b.height())), true};
    for (int y = 0; y < b.height(); ++y)
        std::memcpy(out.px.data() + size_t(y) * size_t(b.width()), b.constScanLine(y), size_t(b.width()) * 4);
    return out;
}
// Box-filter downscale of ARGB words.
std::vector<uint32_t> downscale(const Pixels &img, int w, int h)
{
    std::vector<uint32_t> out(size_t(w) * size_t(h));
    const int sw = img.width, sh = img.height;
    const uint32_t *src = img.px.data();
    for (int y = 0; y < h; ++y) {
        const int y0 = y * sh / h, y1 = std::max(y0 + 1, (y + 1) * sh / h);
        for (int x = 0; x < w; ++x) {
            const int x0 = x * sw / w, x1 = std::max(x0 + 1, (x + 1) * sw / w);
            uint64_t a = 0, r = 0, g = 0, b = 0, n = 0;
            const int stepY = std::max(1, (y1 - y0) / 4), stepX = std::max(1, (x1 - x0) / 4);
            for (int yy = y0; yy < y1; yy += stepY)
                for (int xx = x0; xx < x1; xx += stepX) {
                    const uint32_t v = src[size_t(yy) * size_t(sw) + size_t(xx)];
                    a += v >> 24;
                    r += (v >> 16) & 255;
                    g += (v >> 8) & 255;
                    b += v & 255;
                    ++n;
                }
            out[size_t(y) * size_t(w) + size_t(x)] =
                    uint32_t(a / n) << 24 | uint32_t(r / n) << 16 | uint32_t(g / n) << 8 | uint32_t(b / n);
        }
    }
    return out;
}
base::Signal<> &loadedSignal()
{
    static base::Signal<> signal;
    return signal;
}
void evict(PictureCache &cache)
{
    while (cache.bytes > cache.cap && cache.entries.size() > 1) {
        cache.bytes -= cache.entries.back().image.isNull() ? 0 : cache.entries.back().image.sizeInBytes();
        cache.entries.pop_back();
    }
}
const ui::RasterImage *cached(PicturePool pool, const std::string &key, const std::string &path, int box,
                              std::function<Pixels(Pixels)> make)
{
    PictureCache &cache = pictures(pool);
    const long long mtime = mtimeOf(path);
    if (mtime < 0)
        return nullptr;
    for (auto it = cache.entries.begin(); it != cache.entries.end(); ++it) {
        if (it->key == key && it->mtime == mtime) {
            cache.entries.splice(cache.entries.begin(), cache.entries, it);
            return cache.entries.front().image.isNull() ? nullptr : &cache.entries.front().image;
        }
    }
    if (auto it = cache.pending.find(key); it != cache.pending.end() && it->second.mtime == mtime)
        return nullptr; // decoding
    PendingDecode &pending = cache.pending[key];
    pending.mtime = mtime;
    pending.job = base::runInThread(
            [path, box, make = std::move(make)] {
                Pixels img = decodeFit(path, box);
                return img.px.empty() ? Pixels {} : make(std::move(img));
            },
            [pool, key, mtime](Pixels out) {
                PictureCache &c = pictures(pool);
                c.pending.erase(key);
                for (auto it = c.entries.begin(); it != c.entries.end(); ++it)
                    if (it->key == key) {
                        c.bytes -= it->image.isNull() ? 0 : it->image.sizeInBytes();
                        c.entries.erase(it);
                        break;
                    }
                PictureEntry e {key,
                                out.px.empty() ? ui::RasterImage()
                                               : ui::RasterImage(out.width, out.height, std::move(out.px),
                                                                 out.premultiplied),
                                mtime};
                c.bytes += e.image.isNull() ? 0 : e.image.sizeInBytes();
                c.entries.push_front(std::move(e));
                evict(c);
                loadedSignal().emit();
            });
    return nullptr;
}
} // namespace

base::Signal<> &picturesLoaded()
{
    return loadedSignal();
}

void releasePictures(PicturePool pool)
{
    PictureCache &cache = pictures(pool);
    cache.entries.clear();
    cache.pending.clear(); // cancels: results still decoding are dropped
    cache.bytes = 0;
}

size_t pictureBytes(PicturePool pool)
{
    return pictures(pool).bytes;
}

const ui::RasterImage *picture(const std::string &path, int maxSide, PicturePool pool)
{
    if (path.empty())
        return nullptr;
    return cached(pool, path + "#" + std::to_string(maxSide), path, maxSide, [maxSide](Pixels img) {
        if (std::max(img.width, img.height) <= maxSide)
            return img;
        const double s = double(maxSide) / std::max(img.width, img.height);
        const int w = std::max(1, int(img.width * s)), h = std::max(1, int(img.height * s));
        return Pixels {w, h, downscale(img, w, h), true};
    });
}

const ui::RasterImage *blurredPicture(const std::string &path, int side, PicturePool pool)
{
    if (path.empty())
        return nullptr;
    return cached(pool, path + "#blur" + std::to_string(side), path, side * 2, [side](Pixels img) {
        const int w = side, h = std::max(1, side * img.height / std::max(1, img.width));
        std::vector<uint32_t> px = downscale(img, w, h);
        // Three box passes approximate a gaussian; then a 1.3x saturation lift and darkening.
        std::vector<uint32_t> tmp(px.size());
        const int r = std::max(2, side / 12);
        for (int pass = 0; pass < 3; ++pass) {
            for (int dir = 0; dir < 2; ++dir) {
                for (int y = 0; y < h; ++y)
                    for (int x = 0; x < w; ++x) {
                        int sr = 0, sg = 0, sb = 0, n = 0;
                        for (int k = -r; k <= r; ++k) {
                            const int xx = dir ? x : std::clamp(x + k, 0, w - 1);
                            const int yy = dir ? std::clamp(y + k, 0, h - 1) : y;
                            const uint32_t v = px[size_t(yy) * size_t(w) + size_t(xx)];
                            sr += (v >> 16) & 255;
                            sg += (v >> 8) & 255;
                            sb += v & 255;
                            ++n;
                        }
                        tmp[size_t(y) * size_t(w) + size_t(x)] =
                                0xFF000000u | uint32_t(sr / n) << 16 | uint32_t(sg / n) << 8 | uint32_t(sb / n);
                    }
                px.swap(tmp);
            }
        }
        for (uint32_t &v : px) {
            double cr = (v >> 16) & 255, cg = (v >> 8) & 255, cb = v & 255;
            const double l = 0.3 * cr + 0.59 * cg + 0.11 * cb;
            cr = std::clamp((l + (cr - l) * 1.3) * 0.78, 0.0, 255.0);
            cg = std::clamp((l + (cg - l) * 1.3) * 0.78, 0.0, 255.0);
            cb = std::clamp((l + (cb - l) * 1.3) * 0.78, 0.0, 255.0);
            v = 0xFF000000u | uint32_t(cr) << 16 | uint32_t(cg) << 8 | uint32_t(cb);
        }
        return Pixels {w, h, std::move(px), true};
    });
}

namespace {
// The three dominant colours (k-means on the 24x24 picture), dark first.
Palette paletteOf(const std::vector<uint32_t> &px)
{
    double c[3][3] = {{40, 40, 60}, {140, 80, 90}, {220, 180, 160}};
    for (int iter = 0; iter < 10; ++iter) {
        double sum[3][3] = {}, n[3] = {};
        for (size_t i = 0; i < px.size(); ++i) {
            const double r = (px[i] >> 16) & 255, g = (px[i] >> 8) & 255, b = px[i] & 255;
            int best = 0;
            double bd = 1e18;
            for (int k = 0; k < 3; ++k) {
                const double d = (r - c[k][0]) * (r - c[k][0]) + (g - c[k][1]) * (g - c[k][1]) +
                                 (b - c[k][2]) * (b - c[k][2]);
                if (d < bd) {
                    bd = d;
                    best = k;
                }
            }
            sum[best][0] += r;
            sum[best][1] += g;
            sum[best][2] += b;
            n[best] += 1;
        }
        for (int k = 0; k < 3; ++k)
            if (n[k] > 0)
                for (int j = 0; j < 3; ++j)
                    c[k][j] = sum[k][j] / n[k];
    }
    std::array<int, 3> order {0, 1, 2};
    std::sort(order.begin(), order.end(), [&](int a, int b) {
        return c[a][0] + c[a][1] + c[a][2] < c[b][0] + c[b][1] + c[b][2];
    });
    const auto col = [&](int k) {
        return ui::Color {uint8_t(c[k][0]), uint8_t(c[k][1]), uint8_t(c[k][2]), 255};
    };
    return {col(order[0]), col(order[1]), col(order[2]), true};
}
} // namespace

Palette palette(const std::string &path)
{
    // Small (a few bytes a cover), so kept apart from the pools; computed on the thread pool.
    struct Known {
        long long mtime = 0;
        Palette palette;
        bool ready = false;
        base::Job job;
    };
    static std::map<std::string, Known> known;
    const long long m = mtimeOf(path);
    if (m < 0)
        return {};
    if (auto it = known.find(path); it != known.end() && it->second.mtime == m)
        return it->second.ready ? it->second.palette : Palette {};
    if (known.size() > 64)
        known.clear();
    Known &k = known[path];
    k.mtime = m;
    k.ready = false;
    k.job = base::runInThread(
            [path] {
                const Pixels img = decodeFit(path, 96);
                return img.px.empty() ? Palette {} : paletteOf(downscale(img, 24, 24));
            },
            [path, m](Palette pal) {
                auto it = known.find(path);
                if (it == known.end() || it->second.mtime != m)
                    return;
                it->second.palette = pal;
                it->second.ready = true;
                loadedSignal().emit();
            });
    return {};
}
void drawCover(ui::Painter &p, const ui::RasterImage &image, const ui::RectF &rect, double zoom, ui::PointF pan)
{
    const double iw = image.width(), ih = image.height();
    const double s = std::max(rect.width / iw, rect.height / ih) * zoom;
    const double w = iw * s, h = ih * s;
    p.save();
    p.clip(rect);
    p.drawImage(image.skImage(), {rect.x + (rect.width - w) / 2 + pan.x, rect.y + (rect.height - h) / 2 + pan.y, w, h});
    p.restore();
}

// ---- Timing ----------------------------------------------------------------

namespace {
std::string &timingNotes()
{
    static std::string notes;
    return notes;
}
} // namespace

bool timingEnabled()
{
    static const bool on = getenv("NEXILOOP_ISLAND_TIMING") != nullptr || [] {
        struct stat st {};
        const char *h = getenv("HOME");
        return stat((std::string(h ? h : "/") + "/.cache/nexiloop/island-timing").c_str(), &st) == 0;
    }();
    return on;
}

TimingScope::TimingScope(const char *name)
    : m_name(name)
    , m_at(timingEnabled() ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point {})
{
}

TimingScope::~TimingScope()
{
    if (!timingEnabled())
        return;
    char b[64];
    snprintf(b, sizeof b, " %s=%.2f", m_name,
             std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - m_at).count());
    if (timingNotes().size() < 600)
        timingNotes() += b;
}

std::string takeTimingNotes()
{
    std::string out;
    out.swap(timingNotes());
    return out;
}

// ---- Motion ----------------------------------------------------------------

double spring(double t, double response, double damping)
{
    if (t <= 0)
        return 0;
    const double w0 = 2 * M_PI / std::max(0.01, response);
    if (damping >= 1)
        return 1 - std::exp(-w0 * t) * (1 + w0 * t);
    const double wd = w0 * std::sqrt(1 - damping * damping);
    return 1 - std::exp(-damping * w0 * t) * (std::cos(wd * t) + damping * w0 / wd * std::sin(wd * t));
}

bool reduceMotion()
{
    return nexiloop::Config::instance().flag("Accessibility/ReduceMotion", false);
}

// ---- Text layout -----------------------------------------------------------

std::vector<std::string> wrap(const std::string &textIn, double width, double size, int weight, size_t maxLines)
{
    // Memoised (lyrics and notes wrap the same lines every frame).
    static std::map<std::tuple<std::string, int, int, int, size_t>, std::vector<std::string>> memo;
    const auto key = std::make_tuple(textIn, int(width * 10), int(size * 100), weight, maxLines);
    if (auto it = memo.find(key); it != memo.end())
        return it->second;
    if (memo.size() > 512)
        memo.clear();
    std::vector<std::string> out;
    std::istringstream paragraphs(textIn);
    std::string para;
    const double space = textWidth("a a", size, weight) - textWidth("aa", size, weight);
    while (std::getline(paragraphs, para) && out.size() < maxLines) {
        std::istringstream words(para);
        std::string word, line;
        double lineWidth = 0;
        bool any = false;
        bool full = false;
        while (words >> word) {
            any = true;
            const double ww = textWidth(word, size, weight);
            const double next = line.empty() ? ww : lineWidth + space + ww;
            if (!line.empty() && next > width) {
                out.push_back(line);
                if (out.size() >= maxLines) {
                    full = true;
                    break;
                }
                line = word;
                lineWidth = ww;
            } else {
                line = line.empty() ? word : line + " " + word;
                lineWidth = next;
            }
        }
        if (full)
            break;
        if (!line.empty() || !any)
            out.push_back(line);
    }
    memo.emplace(key, out);
    return out;
}

} // namespace cutefish::shell::island
