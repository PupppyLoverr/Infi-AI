// nexiloop: decoration scenes. A scene is a folder with scene.json and the SVG files it names:
// layers placed on the desktop and particles (snow, leaves, sparkles, rain, bubbles) drawn by the
// compositor. Declarative only: nothing in a scene runs, and it can name no file outside its folder.

#ifndef CUTEFISH_SHELL_SCENES_SCENE_SPEC_H_
#define CUTEFISH_SHELL_SCENES_SCENE_SPEC_H_

#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include "ui/geometry.h"

namespace cutefish::shell::scenes {

enum class Anchor { TopLeft, Top, TopRight, Left, Center, Right, BottomLeft, Bottom, BottomRight };

struct Layer
{
    std::string svg;  // absolute, inside the scene's folder
    Anchor anchor = Anchor::BottomLeft;
    double x = 0, y = 0;            // offset from the anchor, logical pixels
    double width = 200, height = 0;  // height 0: square
    double opacity = 1;
    double sway = 0;                 // degrees of gentle rocking, 0 for none
};

enum class ParticleKind { Snow, Leaves, Sparkles, Rain, Bubbles };

struct Particles
{
    ParticleKind kind = ParticleKind::Snow;
    int count = 60;
    std::vector<ui::Color> colors;
    double minSize = 2, maxSize = 5;
    double speed = 1;  // multiplier of the kind's natural speed
    double wind = 0;   // logical pixels per second sideways
    std::string svg;   // optional sprite, inside the scene's folder
};

struct Scene
{
    std::string name;
    std::string folder;
    std::vector<Layer> layers;
    std::vector<Particles> particles;
    std::optional<ui::Color> tint;  // a wash over the wallpaper
    double tintOpacity = 0.15;
    int fps = 20;
};

constexpr int kMaxParticles = 400;  // over all particle groups
constexpr int kMaxLayers = 12;
constexpr int kMaxFps = 30;

std::optional<ui::Color> parseColor(const std::string &text);
// Null, with *error set, when the text is not a valid scene. Files are resolved against `folder`
// and refused when absolute, when they climb out with "..", or when they are not .svg.
std::optional<Scene> parseScene(const std::string &json, const std::string &folder, std::string *error = nullptr);
// The scene.json of `name` (a folder name, or an absolute folder), looked up in
// $XDG_DATA_HOME/nexiloop/scenes then /usr/share/nexiloop/scenes; empty when there is none.
std::string sceneFile(const std::string &name);
std::optional<Scene> loadScene(const std::string &name, std::string *error = nullptr);

struct Particle
{
    double x = 0, y = 0;
    double vx = 0, vy = 0;
    double size = 3;
    double phase = 0;     // sway, twinkle
    double rotation = 0;  // degrees
    double spin = 0;      // degrees per second
    int color = 0;
    int group = 0;
};

// The moving part of a scene, separate from drawing so it can be tested.
class ParticleField
{
public:
    void reset(const Scene &scene, double width, double height, uint32_t seed = 1);
    void step(double seconds);
    const std::vector<Particle> &particles() const { return m_particles; }
    const Scene &scene() const { return m_scene; }
    double width() const { return m_width; }
    double height() const { return m_height; }

private:
    void spawn(Particle &p, bool anywhere);

    Scene m_scene;
    std::vector<Particle> m_particles;
    double m_width = 0, m_height = 0;
    std::mt19937 m_random;
};

} // namespace cutefish::shell::scenes

#endif
