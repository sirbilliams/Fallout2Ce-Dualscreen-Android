// Which screen each game screen opens on (mui_placement.h), without a
// display, game data or SDL runtime.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mui_placement.h"
#include "settings.h"

#define CHECK(condition)                                                  \
    do {                                                                  \
        if (!(condition)) {                                               \
            fprintf(stderr, "FAIL: line %d: %s\n", __LINE__, #condition); \
            exit(EXIT_FAILURE);                                           \
        }                                                                 \
    } while (false)

using namespace fallout;

namespace {

constexpr MuiGameScreen kScreens[] = {
    MuiGameScreen::Inventory,
    MuiGameScreen::Character,
    MuiGameScreen::CharacterCreation,
    MuiGameScreen::Pipboy,
    MuiGameScreen::Automap,
    MuiGameScreen::Loot,
    MuiGameScreen::WorldMap,
    MuiGameScreen::Elevator,
    MuiGameScreen::LoadSave,
    MuiGameScreen::Preferences,
};

// The setting of each screen.
int* placeOf(TouchSettings& touch, MuiGameScreen screen)
{
    switch (screen) {
    case MuiGameScreen::Inventory:
        return &touch.place_inventory;
    case MuiGameScreen::Character:
        return &touch.place_character;
    case MuiGameScreen::CharacterCreation:
        return &touch.place_creation;
    case MuiGameScreen::Pipboy:
        return &touch.place_pipboy;
    case MuiGameScreen::Automap:
        return &touch.place_automap;
    case MuiGameScreen::Loot:
        return &touch.place_loot;
    case MuiGameScreen::WorldMap:
        return &touch.place_worldmap;
    case MuiGameScreen::Elevator:
        return &touch.place_elevator;
    case MuiGameScreen::LoadSave:
        return &touch.place_loadsave;
    case MuiGameScreen::Preferences:
        return &touch.place_preferences;
    }
    return nullptr;
}

void singleScreenIsAlwaysTop()
{
    TouchSettings touch;
    for (MuiGameScreen screen : kScreens) {
        *placeOf(touch, screen) = 0;
    }
    for (MuiGameScreen screen : kScreens) {
        CHECK(muiPlacementSurface(screen, false, touch) == MuiSurface::Top);
    }
}

void missingSettingsKeepAllGameScreensOnBottom()
{
    TouchSettings touch;
    for (MuiGameScreen screen : kScreens) {
        CHECK(muiPlacementSurface(screen, true, touch) == MuiSurface::Bottom);
    }
}

void characterAndCreationAreSeparate()
{
    TouchSettings touch;
    touch.place_character = 1;
    CHECK(muiPlacementSurface(MuiGameScreen::Character, true, touch) == MuiSurface::Top);
    CHECK(muiPlacementSurface(MuiGameScreen::CharacterCreation, true, touch) == MuiSurface::Bottom);

    touch.place_character = 0;
    touch.place_creation = 1;
    CHECK(muiPlacementSurface(MuiGameScreen::CharacterCreation, true, touch) == MuiSurface::Top);
    CHECK(muiPlacementSurface(MuiGameScreen::Character, true, touch) == MuiSurface::Bottom);
}

void eachSettingMovesOnlyItsScreen()
{
    for (MuiGameScreen moved : kScreens) {
        TouchSettings touch;
        for (MuiGameScreen screen : kScreens) {
            *placeOf(touch, screen) = 0;
        }
        *placeOf(touch, moved) = 1;
        for (MuiGameScreen screen : kScreens) {
            MuiSurface expected = screen == moved ? MuiSurface::Top : MuiSurface::Bottom;
            CHECK(muiPlacementSurface(screen, true, touch) == expected);
        }
    }
}

// The bottom waits under a dim only while a placed game screen on top holds
// the game and the bottom has nothing of its own. Other top modals (the game
// menu, dialog boxes, the action menu, dialogue) pass false for the placed
// screen and never dim it.
void topHoldsOnlyWithoutBottomModal()
{
    CHECK(muiPlacementTopHoldsGame(true, true, false));
    CHECK(!muiPlacementTopHoldsGame(true, true, true));
    CHECK(!muiPlacementTopHoldsGame(true, false, false));
    CHECK(!muiPlacementTopHoldsGame(true, false, true));
    CHECK(!muiPlacementTopHoldsGame(false, true, false));
}

// An open screen stays where it opened while settings change, and falls back
// to the top when the bottom screen goes away.
void openScreenKeepsItsSurface()
{
    TouchSettings touch;
    touch.place_preferences = 0;
    MuiSurface openedOn = muiPlacementSurface(MuiGameScreen::Preferences, true, touch);
    CHECK(openedOn == MuiSurface::Bottom);

    // Applied while open: the next open moves, this one stays.
    touch.place_preferences = 1;
    CHECK(muiPlacementKeep(openedOn, true) == MuiSurface::Bottom);
    CHECK(muiPlacementSurface(MuiGameScreen::Preferences, true, touch) == MuiSurface::Top);

    CHECK(muiPlacementKeep(openedOn, false) == MuiSurface::Top);
    CHECK(muiPlacementKeep(MuiSurface::Top, true) == MuiSurface::Top);
}

// Both screens hold a modal: the pad starts on the bottom one (barter's
// screen under its head on top, the creation sheet's editing), the top after
// a switch, and never on a screen with nothing to focus.
void padTargetWithModalsOnBoth()
{
    // Barter on the bottom, its head on top shows only.
    CHECK(muiPlacementPadTarget(false, false, true) == MuiSurface::Bottom);
    CHECK(muiPlacementPadTarget(true, false, true) == MuiSurface::Bottom);

    // Split dialogue: both take input.
    CHECK(muiPlacementPadTarget(false, true, true) == MuiSurface::Bottom);
    CHECK(muiPlacementPadTarget(true, true, true) == MuiSurface::Top);

    // Only the top has something (the bottom only shows).
    CHECK(muiPlacementPadTarget(false, true, false) == MuiSurface::Top);
    CHECK(muiPlacementPadTarget(true, true, false) == MuiSurface::Top);

    // Nothing built yet: the default.
    CHECK(muiPlacementPadTarget(false, false, false) == MuiSurface::Bottom);
    CHECK(muiPlacementPadTarget(true, false, false) == MuiSurface::Top);
}

// The choice labels in any language without the strings (ce.msg 1211, 1212).
void choiceNames()
{
    CHECK(strcmp(muiPlacementChoiceName(0), "Bottom screen") == 0);
    CHECK(strcmp(muiPlacementChoiceName(1), "Top screen") == 0);
}

} // namespace

int main()
{
    singleScreenIsAlwaysTop();
    missingSettingsKeepAllGameScreensOnBottom();
    characterAndCreationAreSeparate();
    eachSettingMovesOnlyItsScreen();
    topHoldsOnlyWithoutBottomModal();
    openScreenKeepsItsSurface();
    padTargetWithModalsOnBoth();
    choiceNames();
    printf("mui_placement_test: ok\n");
    return EXIT_SUCCESS;
}
