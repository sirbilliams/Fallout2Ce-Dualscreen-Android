// The rectangles of the game screens at several surface shapes
// (mui_screen_layouts.h): everything inside the content, nothing over
// anything else, the parts that matter wide enough.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include <vector>

#include "mui_layout.h"
#include "mui_screen_layouts.h"

#define CHECK(condition)                                                                                   \
    do {                                                                                                   \
        if (!(condition)) {                                                                                \
            fprintf(stderr, "FAIL: line %d (%s, nav %d): %s\n", __LINE__, gSurfaceName, gNav, #condition); \
            exit(EXIT_FAILURE);                                                                            \
        }                                                                                                  \
    } while (false)

using namespace fallout;

static const char* gSurfaceName = "";
static int gNav = 0;

static bool inside(const MuiRect& part, const MuiRect& whole)
{
    return part.x >= whole.x - 0.5f && part.right() <= whole.right() + 0.5f
        && part.y >= whole.y - 0.5f && part.bottom() <= whole.bottom() + 0.5f;
}

static void checkAutomap(const MuiRect& content, float dp)
{
    // Short names, as in the Temple: one header row.
    MuiAutomapLayout a = muiAutomapLayout(content, dp, 60 * dp, 110 * dp, 70 * dp, 120 * dp);
    const MuiRect* parts[] = { &a.city, &a.name, &a.details, &a.sensor, &a.map, &a.controls };
    for (const MuiRect* p : parts) {
        CHECK(inside(*p, content));
        for (const MuiRect* q : parts) {
            CHECK(p == q || !muiRectsOverlap(*p, *q));
        }
    }
    CHECK(inside(a.map, a.panel) && inside(a.controls, a.panel) && inside(a.panel, content));
    CHECK(!muiRectsOverlap(a.panel, a.city) && !muiRectsOverlap(a.panel, a.sensor));
    // Buttons show their whole label, chips their whole name.
    CHECK(a.details.w >= 70 * dp - 0.5f && a.sensor.w >= 120 * dp - 0.5f);
    CHECK(a.city.w >= 60 * dp - 0.5f && a.name.w >= 110 * dp - 0.5f);
    // One row: the names from the left, the buttons to the right edge.
    CHECK(a.city.x == content.x && a.name.y == a.city.y && a.details.y == a.city.y);
    CHECK(fabsf(a.sensor.right() - content.right()) < 0.5f && a.details.right() <= a.sensor.x);
    // The map keeps most of the screen and the strip is a finger high.
    CHECK(a.map.h >= content.h * 0.6f);
    CHECK(a.controls.h >= 32 * dp - 0.5f && a.controls.w >= a.map.w - 0.5f);

    // A long translated name (30+ characters): still inside, still apart,
    // the buttons whole and the chips readable.
    MuiAutomapLayout b = muiAutomapLayout(content, dp, 150 * dp, 320 * dp, 90 * dp, 150 * dp);
    const MuiRect* long_[] = { &b.city, &b.name, &b.details, &b.sensor, &b.map, &b.controls };
    for (const MuiRect* p : long_) {
        CHECK(inside(*p, content));
        for (const MuiRect* q : long_) {
            CHECK(p == q || !muiRectsOverlap(*p, *q));
        }
    }
    CHECK(b.details.w >= 90 * dp - 0.5f && b.sensor.w >= 150 * dp - 0.5f);
    CHECK(b.city.w >= 72 * dp - 0.5f && b.name.w >= 72 * dp - 0.5f);
    CHECK(b.map.h >= content.h * 0.45f);

    // No city (a random encounter map): the name starts at the left edge.
    MuiAutomapLayout c = muiAutomapLayout(content, dp, 0, 110 * dp, 70 * dp, 120 * dp);
    CHECK(c.city.w == 0 && c.name.x == content.x && c.name.w >= 110 * dp - 0.5f);
    // No names at all: the buttons and the map are still laid out.
    MuiAutomapLayout d = muiAutomapLayout(content, dp, 0, 0, 70 * dp, 120 * dp);
    CHECK(d.city.w == 0 && d.name.w == 0 && inside(d.sensor, content) && d.map.h >= content.h * 0.6f);
}

// The character's figure in the inventory: the turn hint has a band of its
// own under the picture, whichever art the theme draws it with.
static void checkFigure(float dp)
{
    for (float width : { 60.0f, 72.0f, 110.0f }) {
        for (float height : { 120.0f, 180.0f, 260.0f }) {
            MuiRect figure = { 300, 40, width * dp, height * dp };
            for (bool square : { false, true }) {
                MuiFigureLayout f = muiFigureLayout(figure, dp, square);
                CHECK(inside(f.art, figure) && inside(f.turn, figure));
                CHECK(!muiRectsOverlap(f.art, f.turn));
                CHECK(f.turn.y >= f.art.bottom() - 0.5f);
                // The picture keeps most of the well.
                CHECK(f.art.h >= figure.h * 0.7f);
                // The game's button art is as tall as wide and big enough to see;
                // the flat arrow is wide and low.
                if (square) {
                    CHECK(fabsf(f.turn.w - f.turn.h) < 0.5f && f.turn.w >= 16 * dp);
                } else {
                    CHECK(f.turn.w >= figure.w * 0.5f && f.turn.h <= f.turn.w * 0.35f);
                }
                CHECK(fabsf(f.turn.centerX() - figure.centerX()) < 0.5f);
            }
        }
    }
}

// The Full map dashboard: one row of buttons along the bottom edge, the map
// over everything above it.
static void checkFullMapRow(const MuiFullMapLayout& f, const MuiRect& safe, float dp, int count, float minWidth)
{
    CHECK(static_cast<int>(f.buttons.size()) == count);
    CHECK(inside(f.row, safe) && safe.bottom() - f.row.bottom() <= 10 * dp + 0.5f);
    for (int index = 0; index < count; index++) {
        CHECK(inside(f.buttons[index], f.row));
        CHECK(f.buttons[index].w >= minWidth - 0.5f && f.buttons[index].h >= 36 * dp);
        for (int other = 0; other < index; other++) {
            CHECK(!muiRectsOverlap(f.buttons[index], f.buttons[other]));
        }
        CHECK(index == 0 || f.buttons[index].x >= f.buttons[index - 1].right() - 0.5f);
    }
    // The row fills the edge.
    CHECK(fabsf(f.buttons.front().x - (safe.x + 10 * dp)) < 0.5f);
    CHECK(fabsf(f.buttons.back().right() - (safe.right() - 10 * dp)) < 0.5f);
    CHECK(inside(f.map, safe) && f.map.bottom() <= f.row.y + 0.5f);
}

static void checkFullMap(const MuiRect& safe, float dp)
{
    // Hand swap, weapon, modes, quick slots, items, character, Pip-Boy, more.
    MuiFullMapLayout a = muiFullMapLayout(safe, dp, 8, 1, 4, 0, false);
    MuiFullMapLayout b = muiFullMapLayout(safe, dp, 6, 1, 4, 0, false);
    checkFullMapRow(a, safe, dp, 8, 36 * dp);
    CHECK(a.buttons[1].w >= 96 * dp - 0.5f);
    // On a wide surface the weapon stops at 220 dp: the room left is
    // between it and the screens' buttons, which stay together at the
    // right end.
    CHECK(a.buttons[1].w <= 220 * dp + 0.5f && b.buttons[1].w <= 220 * dp + 0.5f);
    for (int index = 5; index < 8; index++) {
        CHECK(a.buttons[index].x - a.buttons[index - 1].right() <= 6 * dp + 0.5f);
    }
    for (int index = 1; index < 4; index++) {
        CHECK(a.buttons[index].x - a.buttons[index - 1].right() <= 6 * dp + 0.5f);
    }
    for (int index = 0; index < 8; index++) {
        CHECK(index == 1 || a.buttons[index].w <= a.buttons[1].w);
        CHECK(index == 1 || a.buttons[index].w <= 48 * dp + 0.5f);
    }
    CHECK(a.map.h >= safe.h * 0.7f && a.map.w >= safe.w - 20 * dp - 0.5f);
    CHECK(a.quick.w == 0 && a.combat.w == 0);

    // Fewer buttons (one attack mode, no hotbar): no hole, the weapon wider.
    checkFullMapRow(b, safe, dp, 6, 36 * dp);
    CHECK(b.buttons[1].w >= a.buttons[1].w);

    // The quick slots open: a strip between the map and the row.
    MuiFullMapLayout c = muiFullMapLayout(safe, dp, 8, 1, 4, 58 * dp, false);
    checkFullMapRow(c, safe, dp, 8, 36 * dp);
    CHECK(inside(c.quick, safe) && fabsf(c.quick.h - 58 * dp) < 0.5f && c.quick.w >= a.map.w - 0.5f);
    CHECK(!muiRectsOverlap(c.quick, c.map) && !muiRectsOverlap(c.quick, c.row));
    CHECK(c.quick.y >= c.map.bottom() - 0.5f && c.quick.bottom() <= c.row.y + 0.5f);
    CHECK(fabsf((a.map.h - c.map.h) - (58 * dp + 6 * dp)) < 0.5f);

    // Combat without the combat panel: a column for its buttons.
    MuiFullMapLayout d = muiFullMapLayout(safe, dp, 8, 1, 4, 0, true);
    checkFullMapRow(d, safe, dp, 8, 36 * dp);
    CHECK(inside(d.combat, safe) && fabsf(d.combat.w - 110 * dp) < 0.5f && d.combat.h >= 3 * 48 * dp);
    CHECK(!muiRectsOverlap(d.combat, d.map) && !muiRectsOverlap(d.combat, d.row));
    CHECK(d.combat.x >= d.map.right() - 0.5f);

    // No weapon button: equal widths.
    MuiFullMapLayout e = muiFullMapLayout(safe, dp, 5, -1, 0, 0, false);
    checkFullMapRow(e, safe, dp, 5, 36 * dp);
    CHECK(fabsf(e.buttons[0].w - e.buttons[4].w) < 0.5f);

    // A surface too narrow for the row (a phone-size second screen, 360 dp):
    // the weapon gives way, every button still in the row and a finger wide.
    MuiRect narrow = { safe.x, safe.y, 360 * dp, safe.h };
    MuiFullMapLayout g = muiFullMapLayout(narrow, dp, 8, 1, 4, 0, false);
    checkFullMapRow(g, narrow, dp, 8, 36 * dp);
    for (float scale : { 1.5f, 2.0f }) {
        float density = 2.6f * scale;
        MuiRect thor { 0, 0, 1240, 1080 };
        auto compact = muiFullMapLayout(thor, density, 8, 1, 4, 0, false);
        for (size_t i = 0; i < compact.buttons.size(); ++i) {
            const auto& button = compact.buttons[i];
            CHECK(button.w >= 36 * density - 0.01f && button.h >= 36 * density - 0.01f);
            CHECK(inside(button, thor) && button.y >= compact.map.bottom());
            for (size_t j = 0; j < i; ++j) CHECK(!muiRectsOverlap(button, compact.buttons[j]));
        }
    }
}

// The combat views: a header, the list or the map, one row of buttons.
static void checkCombatView(const MuiRect& safe, float dp)
{
    // Swap hands, aim, quick slots, items, view, more, end turn, end combat.
    for (float quick : { 0.0f, 58.0f * dp }) {
        MuiCombatViewLayout c = muiCombatViewLayout(safe, dp, 8, 2, quick);
        const MuiRect* parts[] = { &c.points, &c.health, &c.weapon, &c.modes, &c.messages, &c.area, &c.quick, &c.row };
        for (const MuiRect* p : parts) {
            CHECK(p->w == 0 || inside(*p, safe));
            for (const MuiRect* q : parts) {
                CHECK(p == q || !muiRectsOverlap(*p, *q));
            }
        }
        // The header is two short lines over the area.
        CHECK(c.points.y == c.health.y && c.weapon.y == c.modes.y && c.weapon.y >= c.points.bottom() - 0.5f);
        // The newest message has a line of its own under them, so it is
        // never over an enemy's row.
        CHECK(c.messages.y >= c.modes.bottom() - 0.5f && c.area.y >= c.messages.bottom() - 0.5f);
        CHECK(c.messages.h >= 22 * dp && fabsf(c.messages.w - c.area.w) < 0.5f);
        CHECK(c.area.y - (safe.y + 10 * dp) <= 110 * dp);
        CHECK(c.points.w >= c.health.w && c.health.w >= 90 * dp - 0.5f);
        CHECK(c.modes.w >= c.weapon.w);
        CHECK(safe.bottom() - c.row.bottom() <= 10 * dp + 0.5f && c.area.bottom() <= c.row.y + 0.5f);
        CHECK(static_cast<int>(c.buttons.size()) == 8);
        for (int index = 0; index < 8; index++) {
            CHECK(inside(c.buttons[index], c.row) && c.buttons[index].w >= 36 * dp - 0.5f);
            CHECK(index == 0 || c.buttons[index].x >= c.buttons[index - 1].right() - 0.5f);
        }
        CHECK(c.buttons[6].w > c.buttons[5].w * 1.3f && fabsf(c.buttons[6].w - c.buttons[7].w) < 0.5f);
        CHECK(fabsf(c.buttons[7].right() - (safe.right() - 10 * dp)) < 0.5f);
        if (quick == 0.0f) {
            CHECK(c.quick.w == 0 && c.area.h >= safe.h * 0.45f);
        } else {
            CHECK(fabsf(c.quick.h - quick) < 0.5f && c.quick.y >= c.area.bottom() - 0.5f && c.quick.bottom() <= c.row.y + 0.5f);
        }
    }

    // On the Thor's bottom screen six rows fit the list (the area less
    // its 6 dp frame) without scrolling.
    if (safe.w == 1240 && safe.h == 1080) {
        MuiCombatViewLayout thor = muiCombatViewLayout(safe, dp, 8, 2, 0);
        float list = thor.area.h - 12 * dp;
        CHECK(muiCombatRowHeight(list, dp, 6) * 6 + 5 * dp * 5 <= list + 0.5f);
    }

    // Rows: up to six in view, never thinner than a finger nor taller
    // than today's.
    CHECK(fabsf(muiCombatRowHeight(400 * dp, dp, 1) - 62 * dp) < 0.5f);
    CHECK(fabsf(muiCombatRowHeight(400 * dp, dp, 3) - 62 * dp) < 0.5f);
    float six = muiCombatRowHeight(230 * dp, dp, 6);
    CHECK(six >= 32 * dp && six * 6 + 5 * dp * 5 <= 230 * dp + 0.5f);
    CHECK(fabsf(muiCombatRowHeight(230 * dp, dp, 14) - six) < 0.5f);
    CHECK(fabsf(muiCombatRowHeight(100 * dp, dp, 6) - 32 * dp) < 0.5f);
}

static void checkCombatMapWithQuickSlots()
{
    const MuiRect thor = { 0, 0, 1240, 1080 };
    const float dp = 2.6f * 1.5f;
    // At 150%, the HUD puts Inventory in More and keeps seven buttons.
    MuiCombatViewLayout layout = muiCombatViewLayout(thor, dp, 7, 2, 58 * dp, true);
    CHECK(layout.quick.h >= 58 * dp - 0.5f);
    CHECK(layout.map.h >= 56 * dp - 0.5f);
    CHECK(inside(layout.map, layout.area));
    CHECK(!muiRectsOverlap(layout.map, layout.quick));
    CHECK(!muiRectsOverlap(layout.map, layout.row));
    CHECK(!muiRectsOverlap(layout.map, layout.mapControls));

    const MuiRect shorter = { 0, 0, 1240, 1000 };
    layout = muiCombatViewLayout(shorter, dp, 7, 2, 58 * dp, true);
    CHECK(layout.quick.h >= 36 * dp);
    CHECK(layout.map.h >= 56 * dp - 0.5f);
    CHECK(!muiRectsOverlap(layout.map, layout.quick));
}

// The combat map's view of a fight.
static void checkFightFrame()
{
    // A fight at arm's length: as close as the map goes, on its middle.
    MuiFightFrame close = muiFightFrame(100, 100, 100, 103, 99, 100, 440, 240);
    CHECK(fabsf(close.tileDp - 9.0f) < 0.01f && fabsf(close.centerX - 101.5f) < 0.01f && fabsf(close.centerY - 99.5f) < 0.01f);

    // Enemies across the room: far enough out that all of them and dude
    // are in view with a margin.
    MuiFightFrame room = muiFightFrame(100, 100, 80, 120, 90, 110, 440, 240);
    CHECK(room.tileDp < 9.0f && room.tileDp >= 3.0f);
    CHECK((120 - 80 + 4) * room.tileDp <= 440 && (110 - 90 + 4) * room.tileDp <= 240);
    CHECK(fabsf(room.centerX - 100.0f) < 0.01f && fabsf(room.centerY - 100.0f) < 0.01f);

    // One seen from across the map: the map doesn't go out that far, so
    // dude stays in the middle, not the empty ground between them.
    MuiFightFrame far = muiFightFrame(20, 100, 20, 190, 100, 104, 440, 240);
    CHECK(fabsf(far.tileDp - 3.0f) < 0.01f && fabsf(far.centerX - 20.0f) < 0.01f && fabsf(far.centerY - 100.0f) < 0.01f);
}

static void checkTargets()
{
    std::vector<MuiRect> targets = { { 0, 0, 40, 40 }, { 30, 0, 40, 40 }, { 30, 10, 20, 20 } };
    CHECK(muiTargetsAt(targets, 5, 5) == std::vector<int>({ 0 }));
    CHECK(muiTargetsAt(targets, 33, 5) == std::vector<int>({ 0, 1 }));
    CHECK(muiTargetsAt(targets, 33, 15) == std::vector<int>({ 0, 1, 2 }));
    CHECK(muiTargetsAt(targets, 65, 5) == std::vector<int>({ 1 }));
    CHECK(muiTargetsAt(targets, 80, 50).empty());

    for (float scale : { 1.5f, 2.0f }) {
        float dp = 2.6f * scale;
        MuiRect thor = { 0, 0, 1240, 1080 };
        int columns = muiCombatButtonColumns(thor, dp);
        CHECK(columns >= 5 && columns < 8);
        auto mainRow = muiCombatViewLayout(thor, dp, columns, 2, 0);
        CHECK(mainRow.area.h > 0 && mainRow.buttons.front().y == mainRow.buttons.back().y);
        auto combat = muiCombatViewLayout(thor, dp, 8, 2, 0);
        CHECK(combat.buttons.size() == 8);
        for (size_t i = 0; i < combat.buttons.size(); ++i) {
            const MuiRect& button = combat.buttons[i];
            CHECK(inside(button, combat.row) && inside(button, thor));
            CHECK(button.w >= 36 * dp - 0.5f && button.h >= 36 * dp - 0.5f);
            for (size_t j = 0; j < i; ++j) CHECK(!muiRectsOverlap(button, combat.buttons[j]));
        }
    }
}

int main()
{
    checkTargets();
    checkFightFrame();
    gSurfaceName = "Thor at 150% with Quick Slots";
    checkCombatMapWithQuickSlots();
    // Empty rectangles overlap nothing; touching edges are not an overlap.
    CHECK(!muiRectsOverlap({ 0, 0, 0, 10 }, { 0, 0, 10, 10 }));
    CHECK(!muiRectsOverlap({ 0, 0, 10, 10 }, { 10, 0, 10, 10 }));
    CHECK(muiRectsOverlap({ 0, 0, 10, 10 }, { 9, 9, 10, 10 }));

    struct SurfaceShape {
        const char* name;
        float width;
        float height;
        float dp;
    };
    // The AYN Thor's bottom screen, a 4:3 and a 16:9 second screen.
    const SurfaceShape shapes[] = {
        { "1240x1080@2.6", 1240, 1080, 2.6f },
        { "1024x768@2.0", 1024, 768, 2.0f },
        { "1280x720@2.0", 1280, 720, 2.0f },
    };
    const MuiNavPlacement placements[] = { MuiNavPlacement::Rail, MuiNavPlacement::SlimRail, MuiNavPlacement::TopBar, MuiNavPlacement::BottomBar };

    for (const SurfaceShape& shape : shapes) {
        gSurfaceName = shape.name;
        float dp = shape.dp;
        checkFigure(dp);
        gNav = -1;
        checkFullMap({ 0, 0, shape.width, shape.height }, dp);
        checkCombatView({ 0, 0, shape.width, shape.height }, dp);
        MuiRect safe = MuiRect { 0, 0, shape.width, shape.height }.inset(10 * dp);
        for (MuiNavPlacement placement : placements) {
            gNav = static_cast<int>(placement);
            MuiRect content;
            MuiRect nav;
            muiNavLayout(safe, dp, placement, &content, &nav);

            checkAutomap(content, dp);
        }
    }

    printf("mui_screen_layouts_test: ok\n");
    return 0;
}
