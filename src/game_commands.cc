#include "game_commands.h"

#include <deque>
#include <string>

#include "action_log.h"
#include "actions.h"
#include "automap.h"
#include "character_editor.h"
#include "debug.h"
#include "display_monitor.h"
#include "game.h"
#include "game_mouse.h"
#include "game_sound.h"
#include "interface.h"
#include "inventory.h"
#include "loadsave.h"
#include "map.h"
#include "message.h"
#include "mui_combat_panel.h"
#include "options.h"
#include "pipboy.h"
#include "skill.h"
#include "skilldex.h"
#include "touch_hud.h"

namespace fallout {

static std::deque<GameCommand> gGameCommands;

void gameCommandPost(GameCommandType type, int value)
{
    gameCommandPost({ type, value });
}

void gameCommandPost(const GameCommand& command)
{
    if (command.type == GameCommandType::None) {
        return;
    }

    for (const GameCommand& pending : gGameCommands) {
        if (pending.type == command.type && pending.value == command.value
            && pending.target == command.target && pending.targetId == command.targetId) {
            return;
        }
    }

    gGameCommands.push_back(command);
}

bool gameCommandTake(GameCommand* command)
{
    if (gGameCommands.empty()) {
        return false;
    }

    *command = gGameCommands.front();
    gGameCommands.pop_front();
    return true;
}

void gameCommandsClear()
{
    gGameCommands.clear();
}

static const char* gameCommandName(GameCommandType type)
{
    switch (type) {
    case GameCommandType::None:
        return "none";
    case GameCommandType::Menu:
        return "menu";
    case GameCommandType::Inventory:
        return "inventory";
    case GameCommandType::Character:
        return "character";
    case GameCommandType::Pipboy:
        return "pipboy";
    case GameCommandType::Automap:
        return "automap";
    case GameCommandType::Skilldex:
        return "skilldex";
    case GameCommandType::Sneak:
        return "sneak";
    case GameCommandType::SwapHands:
        return "swap hands";
    case GameCommandType::UseItem:
        return "use item";
    case GameCommandType::QuickSave:
        return "quick save";
    case GameCommandType::QuickLoad:
        return "quick load";
    case GameCommandType::EndTurn:
        return "end turn";
    case GameCommandType::EndCombat:
        return "end combat";
    case GameCommandType::Hud:
        return "hud";
    case GameCommandType::Panel:
        return "quick slot";
    case GameCommandType::PanelAttack:
        return "panel attack";
    case GameCommandType::PanelAimedAttack:
        return "panel aimed attack";
    }
    return "?";
}

void gameCommandExecute(const GameCommand& command, bool isInCombatMode)
{
    actionLog("command %s%s%s", gameCommandName(command.type),
        command.type == GameCommandType::Hud ? (" " + std::to_string(command.value)).c_str() : "",
        isInCombatMode ? " (combat)" : "");

    switch (command.type) {
    case GameCommandType::None:
        break;
    case GameCommandType::Menu:
        if (interfaceBarEnabled()) {
            soundPlayFile("ib1p1xx1");
            showOptions();
        }
        break;
    case GameCommandType::Inventory:
        if (interfaceBarEnabled()) {
            soundPlayFile("ib1p1xx1");
            inventoryOpen();
        }
        break;
    case GameCommandType::Character:
        if (interfaceBarEnabled()) {
            soundPlayFile("ib1p1xx1");
            bool isoWasEnabled = isoDisable();
            characterEditorShow(false);
            if (isoWasEnabled) {
                isoEnable();
            }
        }
        break;
    case GameCommandType::Pipboy:
        if (interfaceBarEnabled()) {
            if (isInCombatMode) {
                pipboyShowUnavailable(PipboyUnavailable::InCombat);
            } else {
                soundPlayFile("ib1p1xx1");
                pipboyOpen(PIPBOY_OPEN_INTENT_UNSPECIFIED);
            }
        }
        break;
    case GameCommandType::Automap:
        if (interfaceBarEnabled()) {
            soundPlayFile("ib1p1xx1");
            automapShow(true, false);
        }
        break;
    case GameCommandType::Skilldex:
        if (interfaceBarEnabled()) {
            soundPlayFile("ib1p1xx1");
            gameHandleSkilldexResult(skilldexOpen());
        }
        break;
    case GameCommandType::Sneak:
        if (interfaceBarEnabled()) {
            soundPlayFile("ib1p1xx1");
            gameMouseSetCursor(MOUSE_CURSOR_USE_CROSSHAIR);
            _action_skill_use(SKILL_SNEAK);
        }
        break;
    case GameCommandType::SwapHands:
        if (interfaceBarEnabled()) {
            soundPlayFile("ib1p1xx1");
            interfaceBarSwapHands(true);
        }
        break;
    case GameCommandType::UseItem:
        if (interfaceBarEnabled()) {
            _intface_use_item();
        }
        break;
    case GameCommandType::QuickSave: {
        soundPlayFile("ib1p1xx1");

        int rc = lsgSaveGame(LOAD_SAVE_MODE_QUICK);
        if (rc == -1) {
            debugPrint("\n ** Error calling SaveGame()! **\n");
        } else if (rc == 1) {
            MessageListItem messageListItem;
            // Quick save game successfully saved.
            char* msg = getmsg(&gMiscMessageList, &messageListItem, 5);
            displayMonitorAddMessage(msg);
        }
        break;
    }
    case GameCommandType::QuickLoad: {
        soundPlayFile("ib1p1xx1");

        int rc = lsgLoadGame(LOAD_SAVE_MODE_QUICK);
        if (rc == -1) {
            debugPrint("\n ** Error calling LoadGame()! **\n");
        } else if (rc == 1) {
            MessageListItem messageListItem;
            // Quick load game successfully loaded.
            char* msg = getmsg(&gMiscMessageList, &messageListItem, 4);
            displayMonitorAddMessage(msg);
        }
        break;
    }
    case GameCommandType::EndTurn:
    case GameCommandType::EndCombat:
        // Only the combat loop ends turns (see `_combat_input`).
        break;
    case GameCommandType::Hud:
        touchHudHandleEvent(command.value);
        break;
    case GameCommandType::Panel:
    case GameCommandType::PanelAttack:
    case GameCommandType::PanelAimedAttack:
        muiCombatPanelRun(command);
        break;
    }
}

} // namespace fallout
