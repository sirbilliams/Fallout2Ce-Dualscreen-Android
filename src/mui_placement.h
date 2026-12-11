#ifndef FALLOUT_MUI_PLACEMENT_H_
#define FALLOUT_MUI_PLACEMENT_H_

#include "mui_surface.h"

namespace fallout {

struct TouchSettings;

// The game's screens that can open on either screen of a dual-screen device
// (docs/screen-placement.md). Dialogue and barter have their own layouts
// (`dialogue_layout`, `barter_layout`); pickers follow the screen that opened
// them.
enum class MuiGameScreen {
    Inventory,
    Character,
    // The character screen while making a new character.
    CharacterCreation,
    Pipboy,
    Automap,
    Loot,
    WorldMap,
    Elevator,
    LoadSave,
    Preferences,
};

// Where [screen] opens: the screen its `[touch] place_*` setting asks for
// while the bottom screen is in use, the top one otherwise.
MuiSurface muiPlacementSurface(MuiGameScreen screen, bool bottomActive, const TouchSettings& touch);

// Where an open screen stays: [openedOn] (its placement when it opened) while
// the bottom screen is in use, the top one otherwise. Settings changed while
// it is open move it the next time it opens.
MuiSurface muiPlacementKeep(MuiSurface openedOn, bool bottomActive);

// A game screen placed on top holds the game while the bottom has nothing of
// its own. Only placed screens count: the game menu, dialog boxes, the action
// menu and dialogue on top leave the bottom's dashboard alone.
bool muiPlacementTopHoldsGame(bool bottomActive, bool topPlacedScreen, bool bottomModal);

// Where the gamepad acts while both screens hold a modal screen: the bottom
// one (barter and the creation sheet's editing are there, the top only
// shows), the top after a focus switch ([switched]). A screen with nothing to
// focus gives way to the other one.
MuiSurface muiPlacementPadTarget(bool switched, bool topFocusable, bool bottomFocusable);

// The English name of a placement value (0 - bottom, 1 - top), for languages
// without the strings.
const char* muiPlacementChoiceName(int value);

} // namespace fallout

#endif /* FALLOUT_MUI_PLACEMENT_H_ */
