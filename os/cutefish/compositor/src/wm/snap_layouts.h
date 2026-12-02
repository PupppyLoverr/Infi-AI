// nexiloop: Snap Layouts, the layouts the green button's popover offers.

#ifndef CUTEFISH_WM_SNAP_LAYOUTS_H_
#define CUTEFISH_WM_SNAP_LAYOUTS_H_

#include <string>
#include <vector>

#include "base/geometry.h"

namespace cutefish::wm {

// A zone in work-area fractions (0..1).
struct SnapZone
{
    double x = 0, y = 0, width = 1, height = 1;
};

struct SnapLayout
{
    std::string name;
    std::vector<SnapZone> zones;
};

// Halves, two-thirds + one-third, thirds, quarters, in the popover's order.
const std::vector<SnapLayout> &snapLayouts();

// The zone in work-area pixels; edges are rounded so neighbouring zones meet with no gap.
base::Rect snapZoneBounds(const SnapZone &zone, const base::Rect &workArea);

// A zone the window manager's own snapped states cover: -1 none, 0 left half, 1 right half,
// 2 the whole work area.
int snapZoneState(const SnapZone &zone);

} // namespace cutefish::wm

#endif // CUTEFISH_WM_SNAP_LAYOUTS_H_
