// nexiloop: Stage Manager's strip order, stage placement and tilt slices.

#include "shell/stagemanager/stage_manager.h"

#include <gtest/gtest.h>

namespace cutefish::shell {

TEST(StageManager, StripPutsThePreviousStageFirst)
{
    const auto order = StageManager::stripOrder({"files", "terminal", "editor"}, "terminal", "calc", 5);
    EXPECT_EQ(order, (std::vector<std::string>{"calc", "files", "editor"}));
}

TEST(StageManager, StripIsCapped)
{
    const auto order = StageManager::stripOrder({"a", "b", "c", "d", "e"}, "x", "f", 5);
    EXPECT_EQ(order, (std::vector<std::string>{"f", "a", "b", "c", "d"}));
    EXPECT_TRUE(StageManager::stripOrder({}, "x", "x", 5).empty());
}

TEST(StageManager, StageWindowsClearTheStrip)
{
    const base::Rect area(0, 30, 1920, 1000);
    EXPECT_EQ(StageManager::stageBounds(base::Rect(400, 100, 800, 600), area), base::Rect(400, 100, 800, 600));
    const base::Rect moved = StageManager::stageBounds(base::Rect(20, 100, 800, 600), area);
    EXPECT_EQ(moved.x(), StageManager::kStripWidth + 8);
    EXPECT_EQ(moved.width(), 800);
    const base::Rect wide = StageManager::stageBounds(base::Rect(0, 30, 1920, 1000), area);
    EXPECT_LE(wide.x() + wide.width(), 1920);
}

TEST(StageManager, TiltSlicesCoverTheImage)
{
    ui::Image image(50, 10);
    image.setPixel(49, 9, ui::Color::rgb(0xFF0000));
    const auto slices = StageManager::tiltSlices(image, 24);
    ASSERT_EQ(slices.size(), 24u);
    int width = 0;
    for (const auto &slice : slices) {
        EXPECT_EQ(slice.height(), 10);
        width += slice.width();
    }
    EXPECT_EQ(width, 50);
    EXPECT_EQ(slices.back().pixel(slices.back().width() - 1, 9).argb(), ui::Color::rgb(0xFF0000).argb());
}

} // namespace cutefish::shell
