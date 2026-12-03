// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/island/island_kit.h"

#include <sys/stat.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <list>
#include <map>
#include <sstream>
#include <unordered_map>
#include <array>
#include <functional>

#include "shell/nexiloop/nexiloop_config.h"
#include "ui/image.h"
#include "ui/label.h"

namespace cutefish::shell::island {

// ---- Text ------------------------------------------------------------------

namespace {
// Label's paint, callable from immediate-mode drawing.
class TextLabel : public ui::Label
{
public:
    using ui::Label::Label;
    using ui::Label::paint;
};
struct TextKey {
    std::string text;
    int size100;
    int weight;
    bool tabular;
    int align;
    uint32_t color;
    int width100, height100;
    bool operator==(const TextKey &) const = default;
};
struct TextKeyHash {
    size_t operator()(const TextKey &k) const
    {
        size_t h = std::hash<std::string>()(k.text);
        for (int v : {k.size100, k.weight, int(k.tabular), k.align, int(k.color), k.width100, k.height100})
            h = h * 1000003u ^ size_t(v);
        return h;
    }
};
struct TextCache {
    std::unordered_map<TextKey, std::unique_ptr<TextLabel>, TextKeyHash> labels;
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
TextLabel *label(const std::string &s, double size, int weight, bool tabular, Align align, ui::Color color,
                 double width, double height)
{
    TextCache &cache = textCache();
    TextKey key {s, int(size * 100), weight, tabular, int(align), color.argb(), int(width * 100), int(height * 100)};
    auto it = cache.labels.find(key);
    if (it != cache.labels.end())
        return it->second.get();
    if (cache.labels.size() > 600)
        cache.labels.clear();
    auto l = std::make_unique<TextLabel>(s);
    l->setFontFamily(fontFamily());
    l->setFontSize(size);
    l->setWeight(weight);
    if (tabular)
        l->setFontFeatures({{"tnum", 1}});
    l->setColor(color);
    l->setElide(ui::Label::Elide::Right);
    l->setVerticallyCentered(true);
    l->setSubpixelAntialiasing(false);
    l->setTextAlignment(align == Align::Left     ? ui::Label::TextAlignment::Left
                        : align == Align::Center ? ui::Label::TextAlignment::Center
                                                 : ui::Label::TextAlignment::Right);
    l->setGeometry({0, 0, width, height});
    return cache.labels.emplace(std::move(key), std::move(l)).first->second.get();
}
} // namespace

double textWidth(const std::string &s, double size, int weight, bool tabular)
{
    if (s.empty())
        return 0;
    TextLabel *l = label(s, size, weight, tabular, Align::Left, tok::white, 4000, size * 2);
    return l->sizeHint().width;
}

double text(ui::Painter &p, const std::string &s, const ui::RectF &box, double size, int weight, ui::Color color,
            Align align, bool tabular)
{
    if (s.empty() || box.width <= 0 || box.height <= 0 || color.a == 0)
        return 0;
    TextLabel *l = label(s, size, weight, tabular, align, color, box.width, box.height);
    p.save();
    p.translate({box.x, box.y});
    l->paint(p);
    p.restore();
    return std::min(box.width, l->sizeHint().width);
}

// ---- Icons -----------------------------------------------------------------

std::string iconPath(const std::string &name)
{
    static const std::string dir = [] {
        const char *env = getenv("NEXILOOP_ISLAND_ICONS");
        return std::string(env && *env ? env : "/usr/share/nexiloop/island/icons/solar");
    }();
    return dir + "/" + name + ".svg";
}

void icon(ui::Painter &p, const std::string &name, const ui::RectF &rect, ui::Color color)
{
    p.drawSvg(iconPath(name), rect, color);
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

namespace {
struct PictureEntry {
    std::string key;
    ui::RasterImage image;
    long long mtime = 0;
};
struct PictureCache {
    std::list<PictureEntry> entries; // newest first
    size_t bytes = 0;
};
PictureCache &pictures()
{
    static PictureCache cache;
    return cache;
}
long long mtimeOf(const std::string &path)
{
    struct stat st {};
    return stat(path.c_str(), &st) == 0 ? (long long)st.st_mtime : -1;
}
// Box-filter downscale of unpremultiplied ARGB.
std::vector<uint32_t> downscale(const ui::Image &img, int w, int h)
{
    std::vector<uint32_t> out(size_t(w) * size_t(h));
    const int sw = img.width(), sh = img.height();
    const uint32_t *src = img.bits();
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
const ui::RasterImage *cached(const std::string &key, const std::string &path,
                              const std::function<ui::RasterImage(const ui::Image &)> &make)
{
    PictureCache &cache = pictures();
    const long long mtime = mtimeOf(path);
    if (mtime < 0)
        return nullptr;
    for (auto it = cache.entries.begin(); it != cache.entries.end(); ++it) {
        if (it->key == key && it->mtime == mtime) {
            cache.entries.splice(cache.entries.begin(), cache.entries, it);
            return cache.entries.front().image.isNull() ? nullptr : &cache.entries.front().image;
        }
    }
    const ui::Image img = ui::Image::fromFile(path);
    PictureEntry e {key, img.isNull() ? ui::RasterImage() : make(img), mtime};
    cache.bytes += e.image.isNull() ? 0 : e.image.sizeInBytes();
    cache.entries.push_front(std::move(e));
    // Room for the lock's full-screen cover and depth layer (4 MB each) beside the notch's pictures.
    constexpr size_t kCap = 32 * 1024 * 1024;
    while (cache.bytes > kCap && cache.entries.size() > 1) {
        cache.bytes -= cache.entries.back().image.isNull() ? 0 : cache.entries.back().image.sizeInBytes();
        cache.entries.pop_back();
    }
    return cache.entries.front().image.isNull() ? nullptr : &cache.entries.front().image;
}
} // namespace

const ui::RasterImage *picture(const std::string &path, int maxSide)
{
    if (path.empty())
        return nullptr;
    return cached(path + "#" + std::to_string(maxSide), path, [maxSide](const ui::Image &img) {
        const double s = std::min(1.0, double(maxSide) / std::max(img.width(), img.height()));
        const int w = std::max(1, int(img.width() * s)), h = std::max(1, int(img.height() * s));
        return ui::RasterImage(w, h, downscale(img, w, h), false);
    });
}

const ui::RasterImage *blurredPicture(const std::string &path, int side)
{
    if (path.empty())
        return nullptr;
    return cached(path + "#blur" + std::to_string(side), path, [side](const ui::Image &img) {
        const int w = side, h = std::max(1, side * img.height() / std::max(1, img.width()));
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
        return ui::RasterImage(w, h, std::move(px), false);
    });
}

Palette palette(const std::string &path)
{
    static std::map<std::string, std::pair<long long, Palette>> known;
    const long long m = mtimeOf(path);
    if (m < 0)
        return {};
    if (auto it = known.find(path); it != known.end() && it->second.first == m)
        return it->second.second;
    const ui::Image img = ui::Image::fromFile(path);
    Palette pal;
    if (!img.isNull()) {
        const std::vector<uint32_t> px = downscale(img, 24, 24);
        double c[3][3] = {{40, 40, 60}, {140, 80, 90}, {220, 180, 160}};
        int lab[576] = {};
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
                lab[i] = best;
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
        pal = {col(order[0]), col(order[1]), col(order[2]), true};
    }
    known[path] = {m, pal};
    return pal;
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
    std::vector<std::string> out;
    std::istringstream paragraphs(textIn);
    std::string para;
    while (std::getline(paragraphs, para) && out.size() < maxLines) {
        std::istringstream words(para);
        std::string word, line;
        bool any = false;
        while (words >> word) {
            any = true;
            const std::string next = line.empty() ? word : line + " " + word;
            if (!line.empty() && textWidth(next, size, weight) > width) {
                out.push_back(line);
                if (out.size() >= maxLines)
                    return out;
                line = word;
            } else {
                line = next;
            }
        }
        if (!line.empty() || !any)
            out.push_back(line);
    }
    return out;
}

} // namespace cutefish::shell::island
