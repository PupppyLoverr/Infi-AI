// nexiloop: Snap Layouts.

#include "wm/snap_layouts.h"

#include <cmath>

namespace cutefish::wm {

const std::vector<SnapLayout> &snapLayouts()
{
    static const std::vector<SnapLayout> layouts = {
            {"halves", {{0, 0, 0.5, 1}, {0.5, 0, 0.5, 1}}},
            {"two-thirds", {{0, 0, 2.0 / 3, 1}, {2.0 / 3, 0, 1.0 / 3, 1}}},
            {"thirds", {{0, 0, 1.0 / 3, 1}, {1.0 / 3, 0, 1.0 / 3, 1}, {2.0 / 3, 0, 1.0 / 3, 1}}},
            {"quarters", {{0, 0, 0.5, 0.5}, {0.5, 0, 0.5, 0.5}, {0, 0.5, 0.5, 0.5}, {0.5, 0.5, 0.5, 0.5}}},
    };
    return layouts;
}

base::Rect snapZoneBounds(const SnapZone &zone, const base::Rect &workArea)
{
    const auto edge = [](double origin, double extent, double fraction) {
        return int(std::lround(origin + extent * fraction));
    };
    const int left = edge(workArea.x(), workArea.width(), zone.x);
    const int right = edge(workArea.x(), workArea.width(), zone.x + zone.width);
    const int top = edge(workArea.y(), workArea.height(), zone.y);
    const int bottom = edge(workArea.y(), workArea.height(), zone.y + zone.height);
    return base::Rect(left, top, right - left, bottom - top);
}

int snapZoneState(const SnapZone &zone)
{
    const auto near = [](double a, double b) { return std::abs(a - b) < 1e-6; };
    if (!near(zone.y, 0) || !near(zone.height, 1))
        return -1;
    if (near(zone.x, 0) && near(zone.width, 1))
        return 2;
    if (near(zone.width, 0.5))
        return near(zone.x, 0) ? 0 : near(zone.x, 0.5) ? 1 : -1;
    return -1;
}

} // namespace cutefish::wm
