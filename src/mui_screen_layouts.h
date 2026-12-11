#ifndef FALLOUT_MUI_SCREEN_LAYOUTS_H_
#define FALLOUT_MUI_SCREEN_LAYOUTS_H_

#include <vector>

#include "mui_rect.h"

namespace fallout {

// Where the parts of the game screens go inside their content rectangle
// (`muiDialogLayout`), whatever the surface's shape. Pure, as mui_layout.h:
// lengths in the caller's pixels, [dp] is pixels per dp. A part that is not
// shown has no width.

// One has an area in common with the other (touching edges don't count,
// nor does a rectangle without width or height).
bool muiRectsOverlap(const MuiRect& a, const MuiRect& b);

struct MuiAutomapLayout {
    // The names of the place: the city and the map.
    MuiRect city;
    MuiRect name;
    // The Details and Motion sensor buttons.
    MuiRect details;
    MuiRect sensor;
    // The frame around the strip and the map.
    MuiRect panel;
    // A strip for the level, the time, Center and Legend.
    MuiRect controls;
    // The map: nothing else is laid out over it.
    MuiRect map;
};

// The four widths are what the texts need (with their padding), 0 for a
// name that is absent. The buttons always get theirs. The names share
// what is left, each at least 72 dp or its whole text if shorter; when
// that doesn't fit beside the buttons the header is two rows, the names
// above the buttons.
MuiAutomapLayout muiAutomapLayout(const MuiRect& content, float dp, float cityWidth, float nameWidth, float detailsWidth, float sensorWidth);

struct MuiFigureLayout {
    // Where the character's picture is fitted.
    MuiRect art;
    // The turn hint, under the picture.
    MuiRect turn;
};

// [figure] - the well the character stands in (the inventory). The hint to
// turn it has a band of its own along the bottom, so it is never over the
// feet: a wide, low arrow, or - [squareIcon] - the game's own button art,
// which is as tall as it is wide.
MuiFigureLayout muiFigureLayout(const MuiRect& figure, float dp, bool squareIcon);

// The Full map dashboard (`[touch] dashboard_layout` 3): the live map over
// the whole surface but one row of buttons along the bottom edge.
struct MuiFullMapLayout {
    // The live map.
    MuiRect map;
    // The quick slots' strip, between the map and the row when open.
    MuiRect quick;
    // A column right of the map for the combat buttons (combat without the
    // combat panel).
    MuiRect combat;
    // The button row and its buttons, in order.
    MuiRect row;
    std::vector<MuiRect> buttons;
};

// [safe] - the surface's safe area. The row has [buttonCount] buttons, the
// one at [weaponIndex] (-1: none) taking the room the others leave; they are
// squares of the row's height that narrow to 36 dp before the weapon goes
// under 96. A row too narrow even for that is shared equally. The weapon
// stops at 220 dp: on a wider surface the last [trailingCount] buttons stay
// together at the right end and the room is before them. [quickHeight]
// above 0 opens the strip, which the map makes room for.
MuiFullMapLayout muiFullMapLayout(const MuiRect& safe, float dp, int buttonCount, int weaponIndex, int trailingCount, float quickHeight, bool combatButtons);

// The combat views (`[touch] combat_view` 1 the list, 2 the map): a header
// of two lines, the list or the map, one row of buttons along the bottom
// edge.
struct MuiCombatViewLayout {
    // The action points' cells with the action's cost, and dude's HP
    // right of them.
    MuiRect points;
    MuiRect health;
    // The weapon's name and ammo, and its attack modes right of it.
    MuiRect weapon;
    MuiRect modes;
    // One line for the newest message of the log.
    MuiRect messages;
    // The enemies: a list or the map.
    MuiRect area;
    MuiRect map;
    MuiRect mapControls;
    // The quick slots' strip between the area and the row when open.
    MuiRect quick;
    MuiRect row;
    std::vector<MuiRect> buttons;
};

// The row's [buttonCount] buttons share its width, the last [wideCount]
// (end turn, end combat) 1.6 times as wide as the others.
int muiCombatButtonColumns(const MuiRect& safe, float dp);
MuiCombatViewLayout muiCombatViewLayout(const MuiRect& safe, float dp, int buttonCount, int wideCount, float quickHeight, bool mapView = false);

// The height of an enemy's row (5 dp between rows) so that up to six of
// [count] are in view in [listHeight]: 62 dp when they fit, never under 32.
float muiCombatRowHeight(float listHeight, float dp, int count);

// The combat map's view of a fight.
struct MuiFightFrame {
    // The tile at the view's middle.
    float centerX;
    float centerY;
    // dp per tile.
    float tileDp;
};

// Dude at ([dudeX], [dudeY]) and the box of the tiles he and the enemies in
// sight stand on, in a view of [widthDp] x [heightDp]: as close as holds
// the box with a margin, between 3 and 9 dp per tile, on the box's middle.
// A box too wide even at 3 leaves the view on dude.
MuiFightFrame muiFightFrame(float dudeX, float dudeY, float minX, float maxX, float minY, float maxY, float widthDp, float heightDp);

// Target indices at a point, in drawing order.
std::vector<int> muiTargetsAt(const std::vector<MuiRect>& targets, float x, float y);

} // namespace fallout

#endif /* FALLOUT_MUI_SCREEN_LAYOUTS_H_ */
