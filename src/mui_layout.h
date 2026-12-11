#ifndef FALLOUT_MUI_LAYOUT_H_
#define FALLOUT_MUI_LAYOUT_H_

#include <vector>

#include "mui_rect.h"

namespace fallout {

// Geometry of the mobile UI's screens that depends on the shape of the
// surface they are on (a wide phone, a near-square second screen). Pure:
// rectangles in, rectangles out; lengths are in the caller's pixels, [dp] is
// pixels per dp.

enum class MuiAspect {
    Wide,
    Square,
    Tall,
};

// Square when 0.75 <= width / height < 1.5, Wide from 1.5, Tall below 0.75.
MuiAspect muiAspectFor(float width, float height);

// Where a game screen's navigation (Back and the screen tabs) is.
enum class MuiNavPlacement {
    // A column of buttons at the right edge.
    Rail,
    // The same, narrower.
    SlimRail,
    // A row of square buttons at the top.
    TopBar,
    // A row of equal buttons along the bottom edge, filling it.
    BottomBar,
};

// [setting] - `[touch] screen_nav`. The top surface and a single screen
// always get the rail; so do values outside 0..3.
MuiNavPlacement muiNavPlacementFor(int setting, bool bottomSurface);

// Where a screen's content and its navigation go inside [safe] (the
// surface's safe area, already inset by the caller).
void muiNavLayout(const MuiRect& safe, float dp, MuiNavPlacement placement, MuiRect* content, MuiRect* nav, int buttonCount = 5);

// Number of 36 dp touch targets that fit on one row, allowing for the gaps.
int muiButtonColumns(float width, float dp, float gap);

// The rectangles of [count] navigation buttons inside [nav], in order.
// Rails and the top bar: squares of the short side from the top or left. The
// bottom bar: five equal widths fill it (fewer buttons keep that width and
// start at the left), the gap giving way before the widths do.
std::vector<MuiRect> muiNavButtons(const MuiRect& nav, float dp, MuiNavPlacement placement, int count);

// One of several things sharing a row or a column.
struct MuiTrack {
    // Never smaller.
    float min;
    // Its size when there is room.
    float preferred;
    // Its share of the room left after every preferred size.
    float grow;
};

// Sizes for [tracks] side by side in [available] with [gap] between them.
// Room goes to the minimums first, then toward the preferred sizes in
// proportion to (preferred - min), then to `grow`. When even the minimums
// don't fit every track gets its minimum (the caller clips or stacks).
std::vector<float> muiDistribute(float available, float gap, const std::vector<MuiTrack>& tracks);

} // namespace fallout

#endif /* FALLOUT_MUI_LAYOUT_H_ */
