#include "ui_draw.h"

#include <sys/stat.h>

#include <algorithm>
#include <list>
#include <map>
#include <memory>
#include <random>
#include <unordered_map>

#include "pages.h"
#include "session.h"
#include "settings.h"
#include "ui/label.h"
#include "ui/theme.h"

namespace hifi::draw {

namespace ui = cutefish::ui;

namespace {
class TextLabel : public ui::Label
{
public:
    using ui::Label::Label;
    using ui::Label::paintText;
};

struct Key
{
    std::string text;
    int size100, weight, align, width100, height100;
    bool operator==(const Key&) const = default;
};
struct KeyHash
{
    size_t operator()(const Key& k) const
    {
        size_t h = std::hash<std::string>()(k.text);
        for (int v : {k.size100, k.weight, k.align, k.width100, k.height100})
            h = h * 1000003u ^ size_t(v);
        return h;
    }
};
constexpr size_t kLabels = 384;
struct Cache
{
    struct Slot
    {
        std::unique_ptr<TextLabel> label;
        std::list<Key>::iterator at;
    };
    std::unordered_map<Key, Slot, KeyHash> labels;
    std::list<Key> order;
    std::unordered_map<Key, double, KeyHash> widths;
};
Cache& cache()
{
    static Cache c;
    return c;
}

Palette& shared()
{
    static Palette p = palette();
    return p;
}

std::unique_ptr<TextLabel> make(const std::string& s, double size, int weight, Align align, double w, double h)
{
    auto l = std::make_unique<TextLabel>(s);
    l->setFontFamily(shared().family);
    l->setFontSize(size);
    l->setWeight(weight);
    l->setElide(ui::Label::Elide::Right);
    l->setVerticallyCentered(true);
    l->setSubpixelAntialiasing(false);
    l->setTextAlignment(align == Align::Left     ? ui::Label::TextAlignment::Left
                        : align == Align::Center ? ui::Label::TextAlignment::Center
                                                 : ui::Label::TextAlignment::Right);
    l->setGeometry({0, 0, w, h});
    return l;
}

TextLabel* label(const std::string& s, double size, int weight, Align align, double w, double h)
{
    Cache& c = cache();
    Key key {s, int(size * 100), weight, int(align), int(w * 100), int(h * 100)};
    if (auto it = c.labels.find(key); it != c.labels.end()) {
        c.order.splice(c.order.begin(), c.order, it->second.at);
        return it->second.label.get();
    }
    while (c.labels.size() >= kLabels && !c.order.empty()) {
        c.labels.erase(c.order.back());
        c.order.pop_back();
    }
    c.order.push_front(key);
    auto& slot = c.labels[std::move(key)];
    slot.label = make(s, size, weight, align, w, h);
    slot.at = c.order.begin();
    return slot.label.get();
}

Color hex(const std::string& h)
{
    if (h.size() != 7 || h[0] != '#')
        return Color::rgb(0x7c5cff);
    return Color::rgb(uint32_t(std::stoul(h.substr(1), nullptr, 16)));
}
} // namespace

Color tint(const std::string& name) { return hex(tintColor(name)); }

Color mix(Color a, Color b, double t)
{
    const auto m = [t](uint8_t x, uint8_t y) { return uint8_t(std::clamp(x + (y - x) * t, 0.0, 255.0)); };
    return {m(a.r, b.r), m(a.g, b.g), m(a.b, b.b), m(a.a, b.a)};
}

Palette palette()
{
    Settings& s = Settings::shared();
    Palette p;
    const std::string theme = s.value("theme");
    p.dark = theme == "dark" || (theme != "light" && ui::Theme::current().darkMode);
    p.accent = tint(s.value("accent"));
    p.accentText = Color::rgb(0xffffff);
    p.danger = Color::rgb(0xe5484d);
    if (p.dark) {
        p.window = Color::rgb(0x141418);
        p.sidebar = Color::rgb(0x1b1b21);
        p.card = Color::rgb(0x24242b);
        p.text = Color::rgb(0xececf1);
        p.sub = Color::rgb(0x9a9aa6);
        p.line = Color::fromArgb(0x22ffffff);
        p.hover = Color::fromArgb(0x14ffffff);
        p.selected = Color::fromArgb(0x24ffffff);
        p.shadow = Color::fromArgb(0x90000000);
    } else {
        // The sidebar takes a breath of the accent, as a space tint would.
        p.window = Color::rgb(0xeeeef3);
        p.sidebar = mix(Color::rgb(0xe9e9ef), p.accent, 0.06);
        p.card = Color::rgb(0xffffff);
        p.text = Color::rgb(0x1c1c22);
        p.sub = Color::rgb(0x6b6b78);
        p.line = Color::fromArgb(0x1a000000);
        p.hover = Color::fromArgb(0x0f000000);
        p.selected = Color::rgb(0xffffff);
        p.shadow = Color::fromArgb(0x40000000);
    }
    const std::string density = s.value("density");
    p.row = density == "compact" ? 28 : density == "roomy" ? 38 : 32;
    p.font = std::clamp(s.number("font_size"), 10, 20);
    const std::string font = s.value("font");
    p.family = font == "serif" ? "Source Serif 4" : font == "mono" ? "JetBrains Mono" : font == "rounded" ? "Nunito" : "Inter";
    p.dither = s.flag("dither");
    p.grain = std::clamp(s.number("grain"), 0, 100);
    return p;
}

void setPalette(const Palette& p)
{
    if (p.family != shared().family)
        releaseText();
    shared() = p;
}

const Palette& current() { return shared(); }

double textWidth(const std::string& s, double size, int weight)
{
    if (s.empty())
        return 0;
    Cache& c = cache();
    Key key {s, int(size * 100), weight, 0, 0, 0};
    if (auto it = c.widths.find(key); it != c.widths.end())
        return it->second;
    if (c.widths.size() > 4096)
        c.widths.clear();
    const double w = make(s, size, weight, Align::Left, 4000, size * 2)->sizeHint().width;
    c.widths.emplace(std::move(key), w);
    return w;
}

double text(Painter& p, const std::string& s, const RectF& box, double size, int weight, Color color, Align align)
{
    if (s.empty() || box.width <= 1 || box.height <= 1 || color.a == 0)
        return 0;
    TextLabel* l = label(s, size, weight, align, box.width, box.height);
    p.save();
    p.translate({box.x, box.y});
    l->paintText(p, {}, color);
    p.restore();
    return std::min(box.width, textWidth(s, size, weight));
}

static std::string iconPath(const std::string& name)
{
    return "/usr/share/nexiloop/island/icons/solar/" + name + ".svg";
}

bool hasIcon(const std::string& name)
{
    static std::map<std::string, bool> known;
    auto it = known.find(name);
    if (it != known.end())
        return it->second;
    struct stat st {};
    const bool ok = ::stat(iconPath(name).c_str(), &st) == 0;
    known[name] = ok;
    return ok;
}

void icon(Painter& p, const std::string& name, const RectF& box, Color color)
{
    if (hasIcon(name)) {
        p.drawSvg(iconPath(name), box, color);
        return;
    }
    const double d = std::min(box.width, box.height) * 0.3;
    p.fillEllipse({box.x + (box.width - d) / 2, box.y + (box.height - d) / 2, d, d}, color);
}

void siteBadge(Painter& p, const std::string& url, const RectF& box, double radius)
{
    std::string site = siteOf(url);
    if (url.rfind("hifi://", 0) == 0)
        site = "hifi";
    static const uint32_t tints[] = {0x7c5cff, 0x3b82f6, 0x14b8a6, 0x22c55e, 0xf59e0b, 0xf43f5e, 0xec4899, 0x06b6d4};
    uint32_t h = 0;
    for (char c : site)
        h = h * 31 + uint8_t(c);
    const Color bg = site == "hifi" ? current().accent : Color::rgb(tints[h % 8]);
    p.fillRoundedRect(box, radius, bg);
    std::string letter = site.empty() ? "·" : std::string(1, char(std::toupper(uint8_t(site[0]))));
    if (site == "hifi")
        letter = "H";
    text(p, letter, box, box.height * 0.55, 700, Color::rgb(0xffffff), Align::Center);
}

void texture(Painter& p, const RectF& box)
{
    const Palette& pal = current();
    if (!pal.dither && pal.grain <= 0)
        return;
    // One tile, repeated: a 4×4 Bayer dither and a fixed noise, both faint.
    static ui::Image tile;
    static int made = -1;
    const int key = (pal.dither ? 1000 : 0) + pal.grain + (pal.dark ? 2000 : 0);
    if (made != key) {
        made = key;
        tile = ui::Image(64, 64);
        static const int bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
        std::mt19937 rng(7);
        std::uniform_int_distribution<int> noise(0, 255);
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 64; ++x) {
                double a = 0;
                Color c = pal.dark ? Color::rgb(0xffffff) : Color::rgb(0x000000);
                if (pal.dither)
                    a += bayer[y % 4][x % 4] / 16.0 * 0.05;
                if (pal.grain > 0) {
                    const int n = noise(rng);
                    a += (n / 255.0) * 0.10 * pal.grain / 100.0;
                }
                c.a = uint8_t(std::clamp(a, 0.0, 1.0) * 255);
                tile.setPixel(x, y, c);
            }
    }
    p.save();
    p.clip(box);
    for (double y = box.y; y < box.y + box.height; y += 64)
        for (double x = box.x; x < box.x + box.width; x += 64)
            p.drawImage(tile, {x, y, 64, 64});
    p.restore();
}

void releaseText()
{
    Cache& c = cache();
    c.labels.clear();
    c.order.clear();
    c.widths.clear();
}

} // namespace hifi::draw
