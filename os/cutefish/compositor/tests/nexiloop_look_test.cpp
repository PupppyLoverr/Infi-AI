// nexiloop: the Liquid Glass dials (shell.conf [Appearance] Rim, Vibrancy, Specular) and the menu
// bar logo key. The defaults must reproduce GlassTokens exactly, so an untouched system looks the
// same as before the dials existed.

#include "shell/desktopwidgets/screen_corners.h"
#include "shell/nexiloop/liquid_glass.h"
#include "shell/nexiloop/nexiloop_config.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <thread>

#include <unistd.h>

namespace cutefish::shell::nexiloop {

namespace {

class LookTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_path = std::filesystem::temp_directory_path()
                / ("nexiloop-look-" + std::to_string(::getpid()) + "-" + ::testing::UnitTest::GetInstance()->current_test_info()->name()
                   + ".conf");
        write("");
    }
    void TearDown() override
    {
        std::filesystem::remove(m_path);
        Config::instance().setPathForTesting({});
    }
    void write(const std::string &text)
    {
        std::ofstream(m_path) << text;
        // A new mtime each write, so the config reloads.
        std::filesystem::last_write_time(m_path, std::filesystem::file_time_type::clock::now() + std::chrono::seconds(++m_tick));
        Config::instance().setPathForTesting(m_path.string());
    }
    render::GlassParams glass()
    {
        render::GlassParams params;
        params.enabled = true;
        params.tintRed = params.tintGreen = params.tintBlue = 0.2f;
        params.tintAlpha = 0.72f;
        return applyMaterial(params);
    }

    std::filesystem::path m_path;
    int m_tick = 0;
};

// GlassParams travel as wl_fixed (24.8), so each value is within half a step, 1/512, of the token.
constexpr double kFixedStep = 1.0 / 256.0;

} // namespace

TEST_F(LookTest, DefaultsReproduceTheGlassTokens)
{
    const GlassDials dials = glassDials();
    EXPECT_DOUBLE_EQ(dials.rim, 1.0);
    EXPECT_DOUBLE_EQ(dials.vibrancy, 0.5);
    EXPECT_DOUBLE_EQ(dials.specular, 0.5);
    const render::GlassParams g = glass();
    EXPECT_NEAR(g.rim, GlassTokens::kRimWidth, kFixedStep / 2);
    EXPECT_NEAR(g.saturation, GlassTokens::kVibrancy, kFixedStep / 2);
    EXPECT_NEAR(g.specularIntensity, GlassTokens::kSpecular, kFixedStep / 2);
}

TEST_F(LookTest, DialsScaleTheGlass)
{
    write("[Appearance]\nMaterial=glass\nRim=0.5\nVibrancy=1\nSpecular=0\n");
    const render::GlassParams g = glass();
    EXPECT_NEAR(g.rim, GlassTokens::kRimWidth * 0.5, kFixedStep / 2);
    EXPECT_NEAR(g.saturation, 1.0 + (GlassTokens::kVibrancy - 1.0) * 2.0, kFixedStep / 2);
    EXPECT_NEAR(g.specularIntensity, 0.0, kFixedStep / 2);
}

TEST_F(LookTest, DialsAreClampedAndBadValuesFallBack)
{
    write("[Appearance]\nRim=7\nVibrancy=-2\nSpecular=lots\n");
    const GlassDials dials = glassDials();
    EXPECT_DOUBLE_EQ(dials.rim, 1.0);
    EXPECT_DOUBLE_EQ(dials.vibrancy, 0.0);
    EXPECT_DOUBLE_EQ(dials.specular, 0.5);
}

TEST_F(LookTest, AcrylicFollowsVibrancyAndHasNoRim)
{
    write("[Appearance]\nMaterial=acrylic\nVibrancy=1\n");
    const render::GlassParams g = glass();
    EXPECT_NEAR(g.saturation, 1.5, 1e-3);
    EXPECT_NEAR(g.rim, 0.0, 1e-6);
}

TEST_F(LookTest, MenuBarLogoKey)
{
    EXPECT_FALSE(menuBarShowsAvatar());
    write("[MenuBar]\nLogo=avatar\n");
    EXPECT_TRUE(menuBarShowsAvatar());
    write("[MenuBar]\nLogo=nexiloop\n");
    EXPECT_FALSE(menuBarShowsAvatar());
}


// The rounded screen corners: black only outside the quarter circle, in the right corner; off
// unless shell.conf turns them on.
TEST(ScreenCornersTest, MasksFillOnlyTheOutsideOfTheQuarterCircle)
{
    using C = ScreenCorners::Corner;
    const double r = 14;
    const struct {
        C corner;
        ui::PointF outside, inside;
    } cases[] = {{C::TopLeft, {1, 1}, {r - 1, r - 1}},
                 {C::TopRight, {r - 1, 1}, {1, r - 1}},
                 {C::BottomLeft, {1, r - 1}, {r - 1, 1}},
                 {C::BottomRight, {r - 1, r - 1}, {1, 1}}};
    for (const auto &c : cases) {
        const ui::Path mask = ScreenCorners::mask(c.corner, r);
        EXPECT_TRUE(mask.contains(c.outside));
        EXPECT_FALSE(mask.contains(c.inside));
        const ui::RectF bounds = mask.boundingRect();
        EXPECT_GE(bounds.x, -0.01);
        EXPECT_GE(bounds.y, -0.01);
        EXPECT_LE(bounds.x + bounds.width, r + 0.01);
        EXPECT_LE(bounds.y + bounds.height, r + 0.01);
    }
}

} // namespace cutefish::shell::nexiloop
