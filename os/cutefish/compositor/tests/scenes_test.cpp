// nexiloop: decoration scenes are declarative and stay inside their folder.

#include "shell/scenes/scene_spec.h"

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace cutefish::shell::scenes {

TEST(Scenes, ParsesLayersParticlesAndTint)
{
    const auto scene = parseScene(R"({"name":"Winter","fps":24,"tint":"#1E3A5F","tintOpacity":0.2,
        "layers":[{"svg":"art/hills.svg","anchor":"bottom","y":10,"width":1200,"height":300,"sway":2}],
        "particles":[{"kind":"snow","count":120,"colors":["#FFFFFF","#DDEEFF80"],"minSize":2,"maxSize":6,"wind":15}]})",
                                  "/scenes/winter");
    ASSERT_TRUE(scene);
    EXPECT_EQ(scene->name, "Winter");
    EXPECT_EQ(scene->fps, 24);
    ASSERT_TRUE(scene->tint);
    EXPECT_EQ(scene->tint->r, 0x1E);
    ASSERT_EQ(scene->layers.size(), 1u);
    EXPECT_EQ(scene->layers[0].svg, "/scenes/winter/art/hills.svg");
    EXPECT_EQ(scene->layers[0].anchor, Anchor::Bottom);
    ASSERT_EQ(scene->particles.size(), 1u);
    EXPECT_EQ(scene->particles[0].kind, ParticleKind::Snow);
    ASSERT_EQ(scene->particles[0].colors.size(), 2u);
    EXPECT_EQ(scene->particles[0].colors[1].a, 0x80);
}

TEST(Scenes, RefusesFilesOutsideTheSceneAndBadInput)
{
    std::string error;
    EXPECT_FALSE(parseScene(R"({"layers":[{"svg":"../../etc/passwd.svg"}]})", "/s", &error));
    EXPECT_NE(error.find("inside the scene"), std::string::npos);
    EXPECT_FALSE(parseScene(R"({"layers":[{"svg":"/usr/share/x.svg"}]})", "/s"));
    EXPECT_FALSE(parseScene(R"({"layers":[{"svg":"script.sh"}]})", "/s"));
    EXPECT_FALSE(parseScene(R"({"particles":[{"kind":"fireworks"}]})", "/s", &error));
    EXPECT_NE(error.find("fireworks"), std::string::npos);
    EXPECT_FALSE(parseScene(R"({"particles":[{"kind":"snow","count":300},{"kind":"rain","count":300}]})", "/s"));
    EXPECT_FALSE(parseScene(R"({"tint":"red"})", "/s"));
    EXPECT_FALSE(parseScene("not json", "/s"));
    // fps is clamped, not trusted.
    EXPECT_EQ(parseScene(R"({"fps":240})", "/s")->fps, kMaxFps);
}

TEST(Scenes, ParticlesFallAndWrap)
{
    auto scene = parseScene(R"({"particles":[{"kind":"snow","count":50},{"kind":"bubbles","count":20},
        {"kind":"sparkles","count":10}]})",
                            "/s");
    ASSERT_TRUE(scene);
    ParticleField field;
    field.reset(*scene, 800, 600, 7);
    ASSERT_EQ(field.particles().size(), 80u);
    const auto before = field.particles();
    field.step(0.25);
    int fell = 0, rose = 0, still = 0;
    for (size_t i = 0; i < before.size(); ++i) {
        const double dy = field.particles()[i].y - before[i].y;
        if (before[i].group == 0 && dy > 0)
            ++fell;
        if (before[i].group == 1 && dy < 0)
            ++rose;
        if (before[i].group == 2 && dy == 0)
            ++still;
    }
    EXPECT_GE(fell, 45);  // a few respawn at the top
    EXPECT_GE(rose, 15);
    EXPECT_EQ(still, 10);
    // A long run keeps every particle near the screen.
    for (int i = 0; i < 2000; ++i)
        field.step(0.05);
    for (const Particle &p : field.particles()) {
        EXPECT_GT(p.y, -200);
        EXPECT_LT(p.y, 800);
        EXPECT_GT(p.x, -200);
        EXPECT_LT(p.x, 1000);
    }
}

TEST(Scenes, FindsScenesByNameOnly)
{
    const auto dir = std::filesystem::temp_directory_path() / "nexiloop-scenes-test";
    std::filesystem::create_directories(dir / "nexiloop/scenes/demo");
    std::ofstream(dir / "nexiloop/scenes/demo/scene.json") << R"({"name":"Demo"})";
    setenv("XDG_DATA_HOME", dir.c_str(), 1);
    EXPECT_EQ(sceneFile("demo"), (dir / "nexiloop/scenes/demo/scene.json").string());
    EXPECT_EQ(loadScene("demo")->name, "Demo");
    EXPECT_EQ(sceneFile("../demo"), "");
    EXPECT_EQ(sceneFile("none"), "");
    EXPECT_FALSE(loadScene("missing"));
    std::filesystem::remove_all(dir);
}

} // namespace cutefish::shell::scenes

#ifdef NEXILOOP_SCENES_DIR
namespace cutefish::shell::scenes {
TEST(Scenes, BuiltInScenesAreValid)
{
    for (const char *name : {"winter", "autumn", "night", "ocean", "forest"}) {
        std::string error;
        const auto scene = loadScene(std::string(NEXILOOP_SCENES_DIR) + "/" + name, &error);
        ASSERT_TRUE(scene) << name << ": " << error;
        EXPECT_FALSE(scene->name.empty());
        for (const Layer &layer : scene->layers)
            EXPECT_TRUE(std::filesystem::exists(layer.svg)) << layer.svg;
        for (const Particles &group : scene->particles)
            EXPECT_TRUE(group.svg.empty() || std::filesystem::exists(group.svg)) << group.svg;
    }
}
} // namespace cutefish::shell::scenes
#endif
