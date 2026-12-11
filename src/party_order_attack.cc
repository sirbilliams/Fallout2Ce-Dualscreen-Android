#include "party_order_attack.h"

#include <string>
#include <vector>

#include "animation.h"
#include "combat.h"
#include "combat_ai.h"
#include "critter.h"
#include "dev_autotest.h"
#include "game_mouse.h"
#include "input.h"
#include "kb.h"
#include "map.h"
#include "mouse.h"
#include "object.h"
#include "party_member.h"
#include "random.h"
#include "sfall_translate.h"
#include "svga.h"
#include "text_object.h"
#include "tile.h"
#include "touch_controls.h"
#include "world_view.h"

namespace fallout {

namespace {

    struct PartyTarget {
        Object* member;
        Object* target;
    };

    // sfall's custom outline colours (palette index << 8): 254 cycles red.
    constexpr int kOutlineFlashingRed = 254 << 8;
    constexpr int kOutlineGrey = 10 << 8;

    bool gEnabled = false;
    bool gPicking = false;
    // CE: A tap on the map while picking, and the critter it hit.
    bool gTouchTapped = false;
    Object* gTouchCritter = nullptr;
    std::vector<PartyTarget> gTargets;
    std::vector<std::string> gMessages;

    void loadMessages()
    {
        if (!gMessages.empty()) {
            return;
        }
        gMessages.push_back(sfallTranslate("sfall", "PartyOrderAttackCreature", "::Growl::"));
        gMessages.push_back(sfallTranslate("sfall", "PartyOrderAttackRobot", "::Beep::"));
        std::vector<std::string> human = sfallTranslateList("sfall", "PartyOrderAttackHuman", "I'll take care of it.|Okay, I got it.", '|');
        gMessages.insert(gMessages.end(), human.begin(), human.end());
    }

    void setMemberTarget(Object* member, Object* target)
    {
        for (PartyTarget& entry : gTargets) {
            if (entry.member->id == member->id) {
                entry.target = target;
                return;
            }
        }
        gTargets.push_back({ member, target });
    }

    void refreshOutline(Object* object, bool hadOutline)
    {
        Rect rect;
        objectGetRect(object, &rect);
        // An outline that goes leaves a pixel round the art (sfall).
        if (!hadOutline) {
            rect.left--;
            rect.top--;
            rect.right++;
            rect.bottom++;
        }
        tileWindowRefreshRect(&rect, gElevation);
    }

    // Whether [member] can be ordered to attack [critter]: an enemy alive, in
    // combat, seen by the member, with a path to it that only scenery and walls
    // block.
    bool canOrder(Object* member, Object* critter)
    {
        return (_combatNumTurns != 0 || critter->data.critter.combat.maneuver != CRITTER_MANEUVER_NONE)
            && isWithinPerception(member, critter)
            && pathfinderFindPath(member, member->tile, critter->tile, nullptr, 0, objectPathBlockingAt) > 0;
    }

    void announce(Object* member)
    {
        loadMessages();

        AiPacket* ai = aiGetPacket(member);
        if (ai->disposition == DISPOSITION_CUSTOM) {
            ai->attack_who = ATTACK_WHO_WHOMEVER;
        }

        const char* message;
        switch (critterGetBodyType(member)) {
        case BODY_TYPE_QUADRUPED:
            message = gMessages[0].c_str();
            break;
        case BODY_TYPE_ROBOTIC:
            message = gMessages[1].c_str();
            break;
        default: {
            int max = static_cast<int>(gMessages.size()) - 1;
            int index = max > 2 ? randomBetween(2, max) : 2;
            message = index < static_cast<int>(gMessages.size()) ? gMessages[index].c_str() : "";
            break;
        }
        }

        Rect rect;
        if (textObjectAdd(member, const_cast<char*>(message), ai->font, ai->color, ai->outline_color, &rect) == 0) {
            tileWindowRefreshRect(&rect, member->elevation);
        }
    }

} // namespace

void partyOrderAttackEnable()
{
    gEnabled = true;
}

bool partyOrderAttackIsEnabled()
{
    return gEnabled;
}

bool partyOrderAttackOffered(Object* critter)
{
    return gEnabled && isInCombat() && critter != gDude && objectIsPartyMember(critter);
}

bool partyOrderAttackIsPicking()
{
    return gPicking;
}

void partyOrderAttackPickTarget(Object* partyMember)
{
    gameMouseSetCursor(MOUSE_CURSOR_CROSSHAIR);
    gameMouseSetMode(GAME_MOUSE_MODE_CROSSHAIR);

    Object* outlined = nullptr;
    Object* validTarget = nullptr;
    OutlineType savedOutline = OUTLINE_TYPE_NONE;
    bool picked = false;
    bool touch = touchControlsIsEnabled();
    Object* touched = nullptr;
    gPicking = true;
    gTouchTapped = false;

    while (true) {
        sharedFpsLimiter.mark();

        int keyCode = inputGetInput();
        int mouseEvent = mouseGetEvent();

        // What the player points at: the critter under the cursor, or on
        // touch the one last tapped.
        Object* under;
        if (touch) {
            if (gTouchTapped) {
                gTouchTapped = false;
                // A second tap on the outlined enemy orders it; a tap on
                // anything that isn't an enemy cancels.
                if (gTouchCritter != nullptr && gTouchCritter == validTarget) {
                    picked = true;
                    break;
                }
                if (gTouchCritter == nullptr
                    || gTouchCritter->data.critter.combat.team == partyMember->data.critter.combat.team
                    || critterIsDead(gTouchCritter)) {
                    break;
                }
                touched = gTouchCritter;
            }
            under = touched;
        } else {
            under = gameMouseGetObjectUnderCursor(OBJ_TYPE_CRITTER, false, gElevation);
        }

        if (outlined != nullptr && outlined != under) {
            outlined->outline = savedOutline;
            refreshOutline(outlined, savedOutline != OUTLINE_TYPE_NONE);
            outlined = nullptr;
            validTarget = nullptr;
        }

        if (under != nullptr && under != outlined
            && under->data.critter.combat.team != partyMember->data.critter.combat.team
            && !critterIsDead(under)) {
            savedOutline = under->outline;
            if (canOrder(partyMember, under)) {
                under->outline = static_cast<OutlineType>(kOutlineFlashingRed);
                validTarget = under;
            } else {
                under->outline = static_cast<OutlineType>(kOutlineGrey);
            }
            refreshOutline(under, true);
            outlined = under;
        }

        if (!touch && (mouseEvent & MOUSE_EVENT_LEFT_BUTTON_DOWN) != 0 && validTarget != nullptr) {
            picked = true;
            break;
        }

        if ((mouseEvent & MOUSE_EVENT_RIGHT_BUTTON_DOWN) != 0 || keyCode == KEY_ESCAPE || _game_user_wants_to_quit != 0) {
            break;
        }

        devAutotestTick();

        renderPresent();
        sharedFpsLimiter.throttle();
    }

    if (outlined != nullptr) {
        outlined->outline = savedOutline;
        refreshOutline(outlined, savedOutline != OUTLINE_TYPE_NONE);
    }

    if (picked) {
        setMemberTarget(partyMember, validTarget);
        announce(partyMember);
    }

    gPicking = false;

    gameMouseSetCursor(MOUSE_CURSOR_NONE);
    gameMouseSetMode(GAME_MOUSE_MODE_ARROW);
}

void partyOrderAttackTouchTap(Object* critter)
{
    gTouchTapped = true;
    gTouchCritter = critter;
}

Object* partyOrderAttackTargetOf(Object* member)
{
    for (PartyTarget& entry : gTargets) {
        if (entry.member->id == member->id) {
            if (entry.target != nullptr && critterIsDead(entry.target)) {
                entry.target = nullptr;
            }
            return entry.target;
        }
    }
    return nullptr;
}

void partyOrderAttackBeforeAiTarget(Object* attacker)
{
    if (attacker->data.critter.combat.team != 0 || gTargets.empty()) {
        return;
    }
    Object* target = partyOrderAttackTargetOf(attacker);
    if (target != nullptr) {
        attacker->data.critter.combat.whoHitMe = target;
    }
}

void partyOrderAttackReset()
{
    gTargets.clear();
}

} // namespace fallout
