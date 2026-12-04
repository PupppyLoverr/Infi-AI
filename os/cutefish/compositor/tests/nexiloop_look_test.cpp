// nexiloop: the Liquid Glass dials (shell.conf [Appearance] Rim, Vibrancy, Specular) and the menu
// bar logo key. The defaults must reproduce GlassTokens exactly, so an untouched system looks the
// same as before the dials existed.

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

} // namespace

TEST_F(LookTest, DefaultsReproduceTheGlassTokens)
{
    const GlassDials dials = glassDials();
    EXPECT_DOUBLE_EQ(dials.rim, 1.0);
    EXPECT_DOUBLE_EQ(dials.vibrancy, 0.5);
    EXPECT_DOUBLE_EQ(dials.specular, 0.5);
    const render::GlassParams g = glass();
    EXPECT_NEAR(g.rim, GlassTokens::kRimWidth, 1e-3);
    EXPECT_NEAR(g.saturation, GlassTokens::kVibrancy, 1e-3);
    EXPECT_NEAR(g.specularIntensity, GlassTokens::kSpecular, 1e-3);
}

TEST_F(LookTest, DialsScaleTheGlass)
{
    write("[Appearance]\nMaterial=glass\nRim=0.5\nVibrancy=1\nSpecular=0\n");
    const render::GlassParams g = glass();
    EXPECT_NEAR(g.rim, GlassTokens::kRimWidth * 0.5, 1e-3);
    EXPECT_NEAR(g.saturation, 1.0 + (GlassTokens::kVibrancy - 1.0) * 2.0, 1e-3);
    EXPECT_NEAR(g.specularIntensity, 0.0, 1e-3);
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

} // namespace cutefish::shell::nexiloop
