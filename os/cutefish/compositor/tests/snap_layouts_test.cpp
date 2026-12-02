// nexiloop: Snap Layouts zones.

#include "wm/snap_layouts.h"

#include <gtest/gtest.h>

namespace cutefish::wm {

TEST(SnapLayouts, FourLayoutsInPopoverOrder)
{
    const auto &layouts = snapLayouts();
    ASSERT_EQ(layouts.size(), 4u);
    EXPECT_EQ(layouts[0].name, "halves");
    EXPECT_EQ(layouts[2].zones.size(), 3u);
    EXPECT_EQ(layouts[3].zones.size(), 4u);
}

TEST(SnapLayouts, ZonesTileTheWorkAreaWithoutGaps)
{
    const base::Rect area(0, 32, 1920, 962);
    for (const SnapLayout &layout : snapLayouts()) {
        int covered = 0;
        for (const SnapZone &zone : layout.zones) {
            const base::Rect r = snapZoneBounds(zone, area);
            EXPECT_GE(r.x(), area.x());
            EXPECT_LE(r.x() + r.width(), area.x() + area.width());
            covered += r.width() * r.height();
        }
        EXPECT_EQ(covered, area.width() * area.height()) << layout.name;
    }
    const auto &thirds = snapLayouts()[2].zones;
    EXPECT_EQ(snapZoneBounds(thirds[0], area), base::Rect(0, 32, 640, 962));
    EXPECT_EQ(snapZoneBounds(thirds[2], area), base::Rect(1280, 32, 640, 962));
    EXPECT_EQ(snapZoneBounds(snapLayouts()[3].zones[3], area), base::Rect(960, 513, 960, 481));
}

TEST(SnapLayouts, HalvesUseTheSnappedStates)
{
    EXPECT_EQ(snapZoneState(snapLayouts()[0].zones[0]), 0);
    EXPECT_EQ(snapZoneState(snapLayouts()[0].zones[1]), 1);
    EXPECT_EQ(snapZoneState(SnapZone {0, 0, 1, 1}), 2);
    EXPECT_EQ(snapZoneState(snapLayouts()[1].zones[0]), -1);
    EXPECT_EQ(snapZoneState(snapLayouts()[3].zones[0]), -1);
}

} // namespace cutefish::wm
