#ifndef FALLOUT_MUI_COMBAT_PANEL_H_
#define FALLOUT_MUI_COMBAT_PANEL_H_

#include <string>
#include <vector>

#include "mui.h"

namespace fallout {

struct GameCommand;

// Dual-screen devices (AYN Thor): the combat panel and the quick-use hotbar
// of the bottom screen (mui_combat_panel.cc). Both only call the game's own
// functions (hit chances, action points, attacks, item use); the commands
// they post run in the game loop (`GameCommandType::Panel`).

constexpr int kQuickUseSlotCount = 6;

// Settings `[touch] combat_panel` and `hotbar` are on.
bool muiCombatPanelEnabled();
bool muiQuickUseEnabled();

// Bottom screen, the dashboard's middle: the combat panel in dude's combat,
// over [rect] (the hotbar is under it, see `muiQuickUseBuild`).
bool muiCombatPanelActive();
// [modes] gets the rect the HUD draws the attack mode chips in.
void muiCombatPanelBuild(MuiContext& ui, const MuiRect& rect, MuiRect* modes);

// The combat views (`[touch] combat_view` 1 the list, 2 the map; 0 is the
// panel above): the HUD lays them out (mui_screen_layouts.h) and owns the
// map and the buttons, these are the parts that know the fight. 0 when the
// combat panel isn't active.
int muiCombatView();

// The action points with the action's cost over [points], dude's HP over
// [health], the weapon's name and ammo over [weapon].
void muiCombatHeaderBuild(MuiContext& ui, const MuiRect& points, const MuiRect& health, const MuiRect& weapon);

// The enemies in sight as rows over [area], nearest first, up to six in
// view; a tap is `muiCombatTapTarget`. Once a target is picked in aim
// mode: the called shot's body instead, in
// either view.
void muiCombatListBuild(MuiContext& ui, const MuiRect& area);

// Aim mode: a tap on an enemy opens the called shot's body instead of
// attacking. Only with a weapon that has an aimed action.
bool muiCombatCanAim();
void muiCombatResetTargets();
bool muiCombatAimMode();
void muiCombatSetAimMode(bool on);

struct MuiCombatant {
    Object* critter = nullptr;
    int id = -1;

    bool operator==(const MuiCombatant& other) const { return critter == other.critter && id == other.id; }
};

MuiCombatant muiCombatAimTarget();
std::string muiCombatTargetWidgetId(const std::string& prefix, MuiCombatant combatant);

// An enemy in sight, for the map.
struct MuiCombatTarget {
    MuiCombatant combatant;
    // To hit with the current action, -1 when it can't be attacked now.
    int chance;
    // A tap does something now (dude's turn; in aim mode: can be aimed at).
    bool active;
    MuiColor color;
    std::u32string name;
};
std::vector<MuiCombatTarget> muiCombatTargets();
// What a tap on the enemy does: the attack, or in aim mode the body to
// choose a part on. Nothing when it isn't dude's turn or [combatant] is not
// an enemy in sight any more.
void muiCombatTapTarget(MuiCombatant combatant);

// The hotbar's strip over [rect].
void muiQuickUseBuild(MuiContext& ui, const MuiRect& rect);
float muiQuickUseHeight(MuiContext& ui);

// Quick-use slots assigned by long-pressing an inventory item.
bool muiQuickUseCanAssign(Object* item);
// Slot [slot] (0-based) takes [item]'s kind, -1 clears the slot [item]'s kind
// is in.
void muiQuickUseAssign(int slot, Object* item);
void muiQuickUseClear(Object* item);
int muiQuickUseSlotOf(Object* item);

// Runs a posted `GameCommandType::Panel` command in the game loop.
void muiCombatPanelRun(const GameCommand& command);

} // namespace fallout

#endif /* FALLOUT_MUI_COMBAT_PANEL_H_ */
