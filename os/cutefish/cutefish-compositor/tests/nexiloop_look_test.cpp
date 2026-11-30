// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdio>
#include <fstream>
#include <string>

#include <gtest/gtest.h>
#include <unistd.h>

#include "shell/nexiloop/look.h"
#include "shell/shell_data.h"

using namespace cutefish;
using namespace cutefish::shell::nexiloop;

namespace {

std::string writeTemp(const std::string &text)
{
    char name[] = "/tmp/nexiloop-look-XXXXXX";
    const int fd = mkstemp(name);
    close(fd);
    std::ofstream(name) << text;
    return name;
}

} // namespace

TEST(NexiloopLook, DefaultsAreGlassWithABlackNotch)
{
    const Look look = parseLook("/nonexistent/look.conf");
    EXPECT_EQ(look.material, Material::Glass);
    EXPECT_EQ(look.surfaces[int(Surface::Dock)], Material::Glass);
    EXPECT_EQ(look.surfaces[int(Surface::Notch)], Material::Normal);
    EXPECT_DOUBLE_EQ(look.rim, 1.0);
}

TEST(NexiloopLook, ReadsMaterialsAndClampsValues)
{
    const std::string path = writeTemp("[Look]\nMaterial=acrylic\nRim=9\nVibrancy=-1\n"
                                       "[Surfaces]\nDock=glass\n");
    const Look look = parseLook(path);
    std::remove(path.c_str());
    EXPECT_EQ(look.material, Material::Acrylic);
    EXPECT_EQ(look.surfaces[int(Surface::Popup)], Material::Acrylic);
    EXPECT_EQ(look.surfaces[int(Surface::Dock)], Material::Glass);
    EXPECT_DOUBLE_EQ(look.rim, 1.0);
    EXPECT_DOUBLE_EQ(look.vibrancy, 0.0);
}

TEST(NexiloopLook, MaterialsChangeTheGlass)
{
    Look look;
    setLookForTesting(look);
    const render::GlassParams glass = shell::popupGlass(0.17, 0.17, 0.19, 0.6);
    EXPECT_GE(glass.rim, 0.99f);
    EXPECT_GT(glass.specularIntensity, 0.f);
    EXPECT_GT(glass.saturation, 1.f);
    EXPECT_GT(glass.displacement, 0.f);   // still a lens

    look.surfaces[int(Surface::Popup)] = Material::Acrylic;
    setLookForTesting(look);
    const render::GlassParams acrylic = shell::popupGlass(0.17, 0.17, 0.19, 0.6);
    EXPECT_EQ(acrylic.displacement, 0.f);
    EXPECT_GT(acrylic.tintAlpha, glass.tintAlpha);

    look.surfaces[int(Surface::Popup)] = Material::Normal;
    setLookForTesting(look);
    EXPECT_GT(shell::popupGlass(1, 1, 1, 0.6).tintAlpha, 0.9f);
}
