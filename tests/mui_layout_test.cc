// Where a screen's navigation and content go, and how a row shares its
// width (mui_layout.h).

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include <vector>

#include "mui_layout.h"

#define CHECK(condition)                                                  \
    do {                                                                  \
        if (!(condition)) {                                               \
            fprintf(stderr, "FAIL: line %d: %s\n", __LINE__, #condition); \
            exit(EXIT_FAILURE);                                           \
        }                                                                 \
    } while (false)

using namespace fallout;

static bool near(float a, float b)
{
    return fabsf(a - b) < 0.5f;
}

int main()
{
    // The AYN Thor's bottom screen (1240x1080 at 2.6), inset by 10 dp.
    const float dp = 2.6f;
    const MuiRect safe = { 26, 26, 1188, 1028 };

    // Aspect classes.
    CHECK(muiAspectFor(1240, 1080) == MuiAspect::Square);
    CHECK(muiAspectFor(1280, 720) == MuiAspect::Wide);
    CHECK(muiAspectFor(1024, 768) == MuiAspect::Square);
    CHECK(muiAspectFor(720, 1280) == MuiAspect::Tall);

    // Only the bottom surface takes the setting; bad values are the rail.
    CHECK(muiNavPlacementFor(3, true) == MuiNavPlacement::BottomBar);
    CHECK(muiNavPlacementFor(2, true) == MuiNavPlacement::TopBar);
    CHECK(muiNavPlacementFor(1, true) == MuiNavPlacement::SlimRail);
    CHECK(muiNavPlacementFor(0, true) == MuiNavPlacement::Rail);
    CHECK(muiNavPlacementFor(3, false) == MuiNavPlacement::Rail);
    CHECK(muiNavPlacementFor(9, true) == MuiNavPlacement::Rail);
    CHECK(muiNavPlacementFor(-1, true) == MuiNavPlacement::Rail);

    // Today's three placements keep their geometry.
    MuiRect content;
    MuiRect nav;
    muiNavLayout(safe, dp, MuiNavPlacement::Rail, &content, &nav);
    CHECK(near(nav.w, 52 * dp) && near(nav.right(), safe.right()) && nav.h == safe.h && nav.y == safe.y);
    CHECK(content.x == safe.x && content.y == safe.y && content.h == safe.h && near(content.right(), nav.x - 10 * dp));
    muiNavLayout(safe, dp, MuiNavPlacement::SlimRail, &content, &nav);
    CHECK(near(nav.w, 40 * dp) && near(content.right(), nav.x - 10 * dp));
    muiNavLayout(safe, dp, MuiNavPlacement::TopBar, &content, &nav);
    CHECK(nav.x == safe.x && nav.y == safe.y && nav.w == safe.w && near(nav.h, 44 * dp));
    CHECK(near(content.y, nav.bottom() + 10 * dp) && near(content.bottom(), safe.bottom()) && content.w == safe.w);

    // The bottom bar: full width at the bottom edge, content above it.
    muiNavLayout(safe, dp, MuiNavPlacement::BottomBar, &content, &nav);
    CHECK(nav.x == safe.x && nav.w == safe.w && near(nav.h, 46 * dp) && near(nav.bottom(), safe.bottom()));
    CHECK(content.x == safe.x && content.y == safe.y && content.w == safe.w && near(content.bottom(), nav.y - 10 * dp));

    // Bottom bar buttons: equal widths, inside the bar, in order, filling it.
    std::vector<MuiRect> buttons = muiNavButtons(nav, dp, MuiNavPlacement::BottomBar, 5);
    CHECK(buttons.size() == 5);
    CHECK(near(buttons[0].x, nav.x) && near(buttons[4].right(), nav.right()));
    for (int i = 0; i < 5; i++) {
        CHECK(near(buttons[i].y, nav.y) && near(buttons[i].h, nav.h));
    }
    for (int i = 1; i < 5; i++) {
        CHECK(near(buttons[i].w, buttons[0].w));
        CHECK(near(buttons[i].x - buttons[i - 1].right(), 6 * dp));
    }
    // One tab (Back alone) still starts at the left, as wide as one of five.
    std::vector<MuiRect> one = muiNavButtons(nav, dp, MuiNavPlacement::BottomBar, 1);
    CHECK(one.size() == 1 && near(one[0].x, nav.x) && near(one[0].w, buttons[0].w));
    // A 360 dp wide surface: five buttons side by side, at least 4 dp apart.
    MuiRect narrow = { 0, 0, 340 * dp, 46 * dp };
    buttons = muiNavButtons(narrow, dp, MuiNavPlacement::BottomBar, 5);
    CHECK(buttons[4].right() <= narrow.right() + 0.5f);
    CHECK(buttons[1].x - buttons[0].right() >= 4 * dp - 0.5f);
    // No buttons asked for.
    MuiRect small { 0, 0, 180 * dp, 320 * dp };
    muiNavLayout(small, dp, MuiNavPlacement::BottomBar, &content, &nav);
    buttons = muiNavButtons(nav, dp, MuiNavPlacement::BottomBar, 5);
    for (const MuiRect& button : buttons) {
        CHECK(button.w >= 36 * dp && button.h >= 36 * dp);
        CHECK(button.y > content.bottom() && button.bottom() <= small.bottom() + 0.5f);
        CHECK(button.right() <= small.right() + 0.5f);
    }
    CHECK(muiNavButtons(nav, dp, MuiNavPlacement::BottomBar, 0).empty());

    // Rail buttons are squares from the top, 8 dp apart.
    muiNavLayout(safe, dp, MuiNavPlacement::Rail, &content, &nav);
    buttons = muiNavButtons(nav, dp, MuiNavPlacement::Rail, 5);
    CHECK(buttons.size() == 5 && buttons[0].x == nav.x && buttons[0].y == nav.y);
    CHECK(buttons[0].w == nav.w && buttons[0].h == nav.w && near(buttons[1].y, buttons[0].bottom() + 8 * dp));
    // Top bar buttons are squares from the left, 8 dp apart.
    muiNavLayout(safe, dp, MuiNavPlacement::TopBar, &content, &nav);
    buttons = muiNavButtons(nav, dp, MuiNavPlacement::TopBar, 5);
    CHECK(buttons[0].w == nav.h && buttons[0].h == nav.h && near(buttons[1].x, buttons[0].right() + 8 * dp) && buttons[1].y == nav.y);

    // Distribution: preferred sizes when there is room, the rest to `grow`.
    std::vector<float> sizes = muiDistribute(500, 10, { { 50, 100, 0 }, { 50, 100, 1 } });
    CHECK(near(sizes[0], 100) && near(sizes[1], 390));
    // Room left and nothing grows: the preferred sizes.
    sizes = muiDistribute(500, 10, { { 50, 100, 0 }, { 50, 120, 0 } });
    CHECK(near(sizes[0], 100) && near(sizes[1], 120));
    // Short of the preferred sizes: shrink toward the minimums in proportion.
    sizes = muiDistribute(160, 10, { { 50, 100, 0 }, { 50, 100, 1 } });
    CHECK(near(sizes[0], 75) && near(sizes[1], 75));
    sizes = muiDistribute(190, 10, { { 60, 80, 0 }, { 40, 120, 0 } });
    CHECK(near(sizes[0], 76) && near(sizes[1], 104));
    // Short of the minimums: the minimums.
    sizes = muiDistribute(60, 10, { { 50, 100, 0 }, { 50, 100, 1 } });
    CHECK(near(sizes[0], 50) && near(sizes[1], 50));
    // Nothing to lay out.
    CHECK(muiDistribute(100, 10, {}).empty());

    printf("mui_layout_test: ok\n");
    return 0;
}
