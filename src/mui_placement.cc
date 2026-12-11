#include "mui_placement.h"

#include "settings.h"

namespace fallout {

namespace {

    // The `[touch] place_*` setting of [screen]: 0 - bottom, 1 - top.
    int placeSetting(MuiGameScreen screen, const TouchSettings& touch)
    {
        switch (screen) {
        case MuiGameScreen::Inventory:
            return touch.place_inventory;
        case MuiGameScreen::Character:
            return touch.place_character;
        case MuiGameScreen::CharacterCreation:
            return touch.place_creation;
        case MuiGameScreen::Pipboy:
            return touch.place_pipboy;
        case MuiGameScreen::Automap:
            return touch.place_automap;
        case MuiGameScreen::Loot:
            return touch.place_loot;
        case MuiGameScreen::WorldMap:
            return touch.place_worldmap;
        case MuiGameScreen::Elevator:
            return touch.place_elevator;
        case MuiGameScreen::LoadSave:
            return touch.place_loadsave;
        case MuiGameScreen::Preferences:
            return touch.place_preferences;
        }
        return 0;
    }

} // namespace

MuiSurface muiPlacementSurface(MuiGameScreen screen, bool bottomActive, const TouchSettings& touch)
{
    if (!bottomActive) {
        return MuiSurface::Top;
    }
    return placeSetting(screen, touch) == 1 ? MuiSurface::Top : MuiSurface::Bottom;
}

MuiSurface muiPlacementKeep(MuiSurface openedOn, bool bottomActive)
{
    return bottomActive ? openedOn : MuiSurface::Top;
}

bool muiPlacementTopHoldsGame(bool bottomActive, bool topPlacedScreen, bool bottomModal)
{
    return bottomActive && topPlacedScreen && !bottomModal;
}

MuiSurface muiPlacementPadTarget(bool switched, bool topFocusable, bool bottomFocusable)
{
    if (switched) {
        return topFocusable || !bottomFocusable ? MuiSurface::Top : MuiSurface::Bottom;
    }
    return bottomFocusable || !topFocusable ? MuiSurface::Bottom : MuiSurface::Top;
}

const char* muiPlacementChoiceName(int value)
{
    return value == 1 ? "Top screen" : "Bottom screen";
}

} // namespace fallout
