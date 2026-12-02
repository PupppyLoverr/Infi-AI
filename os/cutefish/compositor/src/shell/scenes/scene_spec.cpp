// nexiloop: decoration scenes, the declarative part (see scene_spec.h).

#include "shell/scenes/scene_spec.h"

#include <sys/stat.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>

#include "base/json.h"

namespace cutefish::shell::scenes {

using base::json::Value;

namespace {
bool fail(std::string *error, const std::string &message)
{
    if (error)
        *error = message;
    return false;
}

// `name` inside `folder`, or empty when it is absolute, climbs out, or is not an SVG file.
std::string fileInside(const std::string &folder, const std::string &name)
{
    if (name.empty() || name.front() == '/' || name.find('\\') != std::string::npos)
        return {};
    std::stringstream parts(name);
    std::string part;
    while (std::getline(parts, part, '/'))
        if (part == ".." || part.empty())
            return {};
    if (name.size() < 4 || name.compare(name.size() - 4, 4, ".svg") != 0)
        return {};
    return folder + "/" + name;
}

std::optional<Anchor> parseAnchor(const std::string &text)
{
    static const std::pair<const char *, Anchor> names[] = {
            {"top-left", Anchor::TopLeft},       {"top", Anchor::Top},       {"top-right", Anchor::TopRight},
            {"left", Anchor::Left},              {"center", Anchor::Center}, {"right", Anchor::Right},
            {"bottom-left", Anchor::BottomLeft}, {"bottom", Anchor::Bottom}, {"bottom-right", Anchor::BottomRight},
    };
    for (const auto &[name, anchor] : names)
        if (text == name)
            return anchor;
    return std::nullopt;
}

std::optional<ParticleKind> parseKind(const std::string &text)
{
    if (text == "snow")
        return ParticleKind::Snow;
    if (text == "leaves")
        return ParticleKind::Leaves;
    if (text == "sparkles")
        return ParticleKind::Sparkles;
    if (text == "rain")
        return ParticleKind::Rain;
    if (text == "bubbles")
        return ParticleKind::Bubbles;
    return std::nullopt;
}

bool isDirectory(const std::string &path)
{
    struct stat st {};
    return ::stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}
} // namespace

std::optional<ui::Color> parseColor(const std::string &text)
{
    if (text.size() != 7 && text.size() != 9)
        return std::nullopt;
    if (text[0] != '#')
        return std::nullopt;
    for (size_t i = 1; i < text.size(); ++i)
        if (!std::isxdigit(static_cast<unsigned char>(text[i])))
            return std::nullopt;
    const uint32_t value = uint32_t(std::strtoul(text.c_str() + 1, nullptr, 16));
    if (text.size() == 7)
        return ui::Color::rgb(value);
    // #RRGGBBAA
    return ui::Color {uint8_t(value >> 24), uint8_t(value >> 16), uint8_t(value >> 8), uint8_t(value)};
}

std::optional<Scene> parseScene(const std::string &json, const std::string &folder, std::string *error)
{
    const std::optional<Value> parsed = Value::parse(json);
    if (!parsed || !parsed->isObject()) {
        fail(error, "scene.json is not a JSON object");
        return std::nullopt;
    }
    const Value &root = *parsed;
    Scene scene;
    scene.folder = folder;
    scene.name = root["name"].toString();
    scene.fps = int(std::clamp<int64_t>(root["fps"].toInt(20), 1, kMaxFps));
    if (root.contains("tint")) {
        scene.tint = parseColor(root["tint"].toString());
        if (!scene.tint) {
            fail(error, "tint is not a #RRGGBB colour");
            return std::nullopt;
        }
        scene.tintOpacity = std::clamp(root["tintOpacity"].toDouble(0.15), 0.0, 0.6);
    }
    for (const Value &item : root["layers"].toArray()) {
        if (int(scene.layers.size()) >= kMaxLayers) {
            fail(error, "more than " + std::to_string(kMaxLayers) + " layers");
            return std::nullopt;
        }
        Layer layer;
        layer.svg = fileInside(folder, item["svg"].toString());
        if (layer.svg.empty()) {
            fail(error, "layer svg \"" + item["svg"].toString() + "\" is not an .svg file inside the scene");
            return std::nullopt;
        }
        if (item.contains("anchor")) {
            const auto anchor = parseAnchor(item["anchor"].toString());
            if (!anchor) {
                fail(error, "unknown anchor \"" + item["anchor"].toString() + "\"");
                return std::nullopt;
            }
            layer.anchor = *anchor;
        }
        layer.x = item["x"].toDouble(0);
        layer.y = item["y"].toDouble(0);
        layer.width = std::clamp(item["width"].toDouble(200), 1.0, 4000.0);
        layer.height = std::clamp(item["height"].toDouble(0), 0.0, 4000.0);
        layer.opacity = std::clamp(item["opacity"].toDouble(1), 0.0, 1.0);
        layer.sway = std::clamp(item["sway"].toDouble(0), 0.0, 20.0);
        scene.layers.push_back(layer);
    }
    int total = 0;
    for (const Value &item : root["particles"].toArray()) {
        Particles group;
        const auto kind = parseKind(item["kind"].toString());
        if (!kind) {
            fail(error, "unknown particle kind \"" + item["kind"].toString() + "\"");
            return std::nullopt;
        }
        group.kind = *kind;
        group.count = int(std::clamp<int64_t>(item["count"].toInt(60), 0, kMaxParticles));
        total += group.count;
        if (total > kMaxParticles) {
            fail(error, "more than " + std::to_string(kMaxParticles) + " particles");
            return std::nullopt;
        }
        for (const Value &color : item["colors"].toArray()) {
            const auto parsedColor = parseColor(color.toString());
            if (!parsedColor) {
                fail(error, "particle colour \"" + color.toString() + "\" is not #RRGGBB");
                return std::nullopt;
            }
            group.colors.push_back(*parsedColor);
        }
        if (group.colors.empty())
            group.colors.push_back(ui::Color::rgb(0xFFFFFF));
        group.minSize = std::clamp(item["minSize"].toDouble(2), 0.5, 64.0);
        group.maxSize = std::clamp(item["maxSize"].toDouble(std::max(group.minSize, 5.0)), group.minSize, 96.0);
        group.speed = std::clamp(item["speed"].toDouble(1), 0.05, 5.0);
        group.wind = std::clamp(item["wind"].toDouble(0), -400.0, 400.0);
        if (item.contains("svg")) {
            group.svg = fileInside(folder, item["svg"].toString());
            if (group.svg.empty()) {
                fail(error, "particle svg is not an .svg file inside the scene");
                return std::nullopt;
            }
        }
        scene.particles.push_back(group);
    }
    return scene;
}

std::string sceneFile(const std::string &name)
{
    if (name.empty() || name == "none")
        return {};
    if (name.front() == '/')
        return isDirectory(name) ? name + "/scene.json" : std::string();
    if (name.find('/') != std::string::npos || name == "..")
        return {};
    std::vector<std::string> roots;
    if (const char *data = getenv("XDG_DATA_HOME"); data && *data)
        roots.push_back(std::string(data) + "/nexiloop/scenes");
    else if (const char *home = getenv("HOME"))
        roots.push_back(std::string(home) + "/.local/share/nexiloop/scenes");
    roots.push_back("/usr/share/nexiloop/scenes");
    for (const std::string &root : roots) {
        const std::string file = root + "/" + name + "/scene.json";
        if (std::ifstream(file).good())
            return file;
    }
    return {};
}

std::optional<Scene> loadScene(const std::string &name, std::string *error)
{
    const std::string file = sceneFile(name);
    if (file.empty()) {
        fail(error, "no scene called \"" + name + "\"");
        return std::nullopt;
    }
    std::ifstream in(file);
    std::stringstream text;
    text << in.rdbuf();
    return parseScene(text.str(), file.substr(0, file.rfind('/')), error);
}

// --- particles ---

void ParticleField::reset(const Scene &scene, double width, double height, uint32_t seed)
{
    m_scene = scene;
    m_width = width;
    m_height = height;
    m_random.seed(seed);
    m_particles.clear();
    for (size_t g = 0; g < scene.particles.size(); ++g) {
        for (int i = 0; i < scene.particles[g].count; ++i) {
            Particle p;
            p.group = int(g);
            spawn(p, true);
            m_particles.push_back(p);
        }
    }
}

void ParticleField::spawn(Particle &p, bool anywhere)
{
    const Particles &group = m_scene.particles[size_t(p.group)];
    std::uniform_real_distribution<double> unit(0, 1);
    p.size = group.minSize + (group.maxSize - group.minSize) * unit(m_random);
    p.color = int(m_random() % group.colors.size());
    p.phase = unit(m_random) * 6.2831853;
    p.x = unit(m_random) * m_width;
    const double depth = 0.5 + 0.5 * (p.size - group.minSize) / std::max(0.001, group.maxSize - group.minSize);
    switch (group.kind) {
    case ParticleKind::Snow:
        p.vy = (30 + 40 * depth) * group.speed;
        p.vx = group.wind;
        p.y = anywhere ? unit(m_random) * m_height : -p.size;
        break;
    case ParticleKind::Leaves:
        p.vy = (40 + 30 * depth) * group.speed;
        p.vx = group.wind;
        p.rotation = unit(m_random) * 360;
        p.spin = (unit(m_random) * 2 - 1) * 90;
        p.y = anywhere ? unit(m_random) * m_height : -p.size * 2;
        break;
    case ParticleKind::Rain:
        p.vy = (500 + 300 * depth) * group.speed;
        p.vx = group.wind;
        p.y = anywhere ? unit(m_random) * m_height : -p.size * 8;
        break;
    case ParticleKind::Bubbles:
        p.vy = -(25 + 35 * depth) * group.speed;
        p.vx = group.wind;
        p.y = anywhere ? unit(m_random) * m_height : m_height + p.size;
        break;
    case ParticleKind::Sparkles:
        p.vx = p.vy = 0;
        p.y = unit(m_random) * m_height;
        p.spin = (0.6 + unit(m_random)) * group.speed;  // twinkles per second
        break;
    }
}

void ParticleField::step(double seconds)
{
    if (seconds <= 0)
        return;
    seconds = std::min(seconds, 0.5);  // after a stall, no jump across the screen
    for (Particle &p : m_particles) {
        const Particles &group = m_scene.particles[size_t(p.group)];
        p.phase += seconds * (group.kind == ParticleKind::Sparkles ? p.spin * 6.2831853 : 1.3);
        if (group.kind == ParticleKind::Sparkles)
            continue;
        const double sway = group.kind == ParticleKind::Snow     ? 18
                          : group.kind == ParticleKind::Leaves   ? 40
                          : group.kind == ParticleKind::Bubbles  ? 12
                                                                 : 0;
        p.x += (p.vx + sway * std::cos(p.phase)) * seconds;
        p.y += p.vy * seconds;
        p.rotation += p.spin * seconds;
        const double margin = p.size * 8 + 2;
        const bool gone = p.vy >= 0 ? p.y > m_height + margin : p.y < -margin;
        if (gone)
            spawn(p, false);
        if (p.x < -margin)
            p.x += m_width + 2 * margin;
        else if (p.x > m_width + margin)
            p.x -= m_width + 2 * margin;
    }
}

} // namespace cutefish::shell::scenes
