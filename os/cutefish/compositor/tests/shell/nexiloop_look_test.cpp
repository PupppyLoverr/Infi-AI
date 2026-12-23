// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// The glass knobs in shell.conf: defaults keep the audited tokens, values are
// clamped, and a rewrite of the file is picked up without a restart.

#include <gtest/gtest.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <thread>
#include <unistd.h>

#include "shell/nexiloop/liquid_glass.h"
#include "shell/nexiloop/nexiloop_config.h"

namespace cutefish::shell::nexiloop {
namespace {

class NexiloopLook : public testing::Test
{
protected:
    void SetUp() override
    {
        m_dir = std::filesystem::temp_directory_path() / ("nexiloop-look-" + std::to_string(getpid()));
        std::filesystem::create_directories(m_dir);
        m_path = (m_dir / "shell.conf").string();
        Config::instance().setPathForTesting(m_path);
    }
    void TearDown() override
    {
        std::filesystem::remove_all(m_dir);
        Config::instance().setPathForTesting({});
    }
    void write(const std::string &text)
    {
        // A new mtime each time, so the reread is seen.
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        std::ofstream(m_path, std::ios::trunc) << text;
    }
    static render::GlassParams base()
    {
        render::GlassParams glass;
        glass.enabled = true;
        glass.tintRed = glass.tintGreen = glass.tintBlue = 0.9f;
        glass.tintAlpha = 0.72f;
        return glass;
    }

    std::filesystem::path m_dir;
    std::string m_path;
};

TEST_F(NexiloopLook, DefaultsAreTheAuditedTokens)
{
    write("[Appearance]\nMaterial=glass\n");
    const Look l = look();
    EXPECT_DOUBLE_EQ(l.rim, 1.0);
    EXPECT_DOUBLE_EQ(l.vibrancy, 0.5);
    EXPECT_DOUBLE_EQ(l.specular, GlassTokens::kSpecular);
    EXPECT_FALSE(l.avatarMenu);
    const render::GlassParams glass = applyMaterial(base());
    EXPECT_NEAR(glass.rim, GlassTokens::kRimWidth, 0.01);
    EXPECT_NEAR(glass.saturation, GlassTokens::kVibrancy, 0.01);
    EXPECT_NEAR(glass.specularIntensity, GlassTokens::kSpecular, 0.01);
    EXPECT_NEAR(glass.sheen, GlassTokens::kSheen, 0.01);
}

TEST_F(NexiloopLook, KnobsDriveTheGlassAndAreClamped)
{
    write("[Appearance]\nMaterial=glass\nRim=0.5\nVibrancy=1\nSpecular=7\n[MenuBar]\nLogo=avatar\n");
    const Look l = look();
    EXPECT_DOUBLE_EQ(l.rim, 0.5);
    EXPECT_DOUBLE_EQ(l.vibrancy, 1.0);
    EXPECT_DOUBLE_EQ(l.specular, 1.0);
    EXPECT_TRUE(l.avatarMenu);
    const render::GlassParams glass = applyMaterial(base());
    EXPECT_NEAR(glass.rim, GlassTokens::kRimWidth * 0.5, 0.01);
    EXPECT_NEAR(glass.saturation, 1.9, 0.01);
    EXPECT_NEAR(glass.specularIntensity, 1.0, 0.01);
    EXPECT_LE(glass.sheen, 0.3 + 0.01);
}

TEST_F(NexiloopLook, RewriteIsPickedUpLive)
{
    write("[Appearance]\nRim=0\n");
    EXPECT_DOUBLE_EQ(look().rim, 0.0);
    write("[Appearance]\nRim=0.25\n[MenuBar]\nLogo=nexiloop\n");
    EXPECT_DOUBLE_EQ(look().rim, 0.25);
    EXPECT_FALSE(look().avatarMenu);
}

TEST_F(NexiloopLook, AcrylicVibrancy)
{
    write("[Appearance]\nMaterial=acrylic\nVibrancy=0.5\n");
    EXPECT_NEAR(applyMaterial(base()).saturation, 1.25, 0.01);
    EXPECT_EQ(applyMaterial(base()).rim, 0);
}

TEST_F(NexiloopLook, MaterialStrengthsAreIndependentAndLeaveTheNotchUnchanged)
{
    write("[Appearance]\nNotchMaterial=glass\n");
    const auto defaultGlass = applyMaterial(base(), Material::Glass);
    const auto defaultFrost = applyMaterial(base(), Material::Acrylic);
    const auto notch = applyMaterial(base(), "Notch");
    write("[Appearance]\nGlassStrength=150\nFrostStrength=-20\nNotchMaterial=glass\n");
    const auto strongGlass = applyMaterial(base(), Material::Glass);
    const auto subtleFrost = applyMaterial(base(), Material::Acrylic);
    EXPECT_GT(strongGlass.specularIntensity, defaultGlass.specularIntensity);
    EXPECT_LT(strongGlass.tintAlpha, defaultGlass.tintAlpha);
    EXPECT_LT(subtleFrost.blurSigma, defaultFrost.blurSigma);
    EXPECT_LT(subtleFrost.tintAlpha, defaultFrost.tintAlpha);
    EXPECT_EQ(applyMaterial(base(), "Notch"), notch);
    write("[Appearance]\nGlassStrength=100\nFrostStrength=0\n");
    EXPECT_EQ(applyMaterial(base(), Material::Glass), strongGlass);
    EXPECT_EQ(applyMaterial(base(), Material::Acrylic), subtleFrost);
}

} // namespace
} // namespace cutefish::shell::nexiloop
