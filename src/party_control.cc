#include "party_control.h"

#include <string.h>

#include <algorithm>
#include <vector>

#include "art.h"
#include "character_editor.h"
#include "combat.h"
#include "critter.h"
#include "debug.h"
#include "display_monitor.h"
#include "game.h"
#include "interface.h"
#include "inventory.h"
#include "item.h"
#include "map.h"
#include "message.h"
#include "object.h"
#include "party_member.h"
#include "perk.h"
#include "proto.h"
#include "queue.h"
#include "scripts.h"
#include "skill.h"
#include "stat.h"
#include "trait.h"

namespace fallout {

namespace {

    constexpr int kMaxDrugs = 16;

    // The weapon mode a controlled critter had selected, kept for the next time
    // it is controlled.
    struct HandMode {
        int pid = -1;
        InterfaceItemAction action = INTERFACE_ITEM_ACTION_DEFAULT;
    };

    struct WeaponStateSlot {
        int npcId;
        HandMode hands[HAND_COUNT];
    };

    // A controlled critter's sneak state while another one is.
    struct PartySneakWorking {
        int objectId;
        int pid;
        unsigned int sneakQueueTime;
        int sneakWorking;
    };

    // The player's own state while a critter is controlled.
    struct DudeState {
        Object* dude = nullptr;
        CritterFrameId artVaultGuyNum;
        Trait traits[2];
        char name[32];
        int lastLevel;
        int level;
        int experience;
        int freePerk;
        int unspentSkillPoints;
        int sneakWorking;
        unsigned int sneakQueueTime;
        Hand currentHand;
        HandMode hands[HAND_COUNT];
        Object* turnObject;
        int perkRanks[PERK_COUNT];
        int addictionGvars[kMaxDrugs];
        Skill tags[NUM_TAGGED_SKILLS];
        bool isSaved = false;
    };

    bool gControllingNpc = false;
    bool gSkipArmorClassAnimation = false;
    int gDelayedExperience = 0;
    DudeState gRealDude;
    std::vector<PartySneakWorking> gPartySneakWorking;
    std::vector<WeaponStateSlot> gWeaponState;

    // Critter flags in the proto: 1 << 0 sneaking, 1 << 4 addicted.
    bool npcFlag(Object* critter, CritterFlags flag)
    {
        Proto* proto;
        return protoGetProto(ProtoId(critter->pid), &proto) != -1 && (proto->critter.data.flags & flag) != 0;
    }

    void setNpcFlag(int pid, CritterFlags flag, bool set)
    {
        Proto* proto;
        if (protoGetProto(ProtoId(pid), &proto) != -1) {
            if (set) {
                proto->critter.data.flags |= flag;
            } else {
                proto->critter.data.flags &= ~flag;
            }
        }
    }

    int weaponAnimationOf(Object* item)
    {
        if (item != nullptr && itemGetType(item) == ITEM_TYPE_WEAPON) {
            return static_cast<int>(weaponGetAnimationCode(item));
        }
        return 0;
    }

    // Whether [critter] has an addiction to drug [pid] (sfall CheckAddictByPid).
    bool isAddictedTo(Object* critter, int pid)
    {
        WithdrawalEvent* event = static_cast<WithdrawalEvent*>(queueFindFirstEvent(critter, EVENT_TYPE_WITHDRAWAL));
        while (event != nullptr && event->pid != pid) {
            event = static_cast<WithdrawalEvent*>(queueFindNextEvent(critter, EVENT_TYPE_WITHDRAWAL));
        }
        return event != nullptr;
    }

    // 1 and up: the critter's place in party.txt; 0: not a party member.
    int partyMemberIndexByPid(int pid)
    {
        for (size_t index = 0; index < gPartyMemberPids.size() && static_cast<int>(index) < gPartyMemberDescriptionsLength; index++) {
            if (gPartyMemberPids[index] == pid) {
                return static_cast<int>(index) + 1;
            }
        }
        return 0;
    }

    void removeSneakWorking(Object* object)
    {
        for (size_t index = 0; index < gPartySneakWorking.size(); index++) {
            if (gPartySneakWorking[index].objectId == object->id) {
                gPartySneakWorking.erase(gPartySneakWorking.begin() + index);
                break;
            }
        }
    }

    HandMode handMode(Object* item, Hand hand)
    {
        const auto& state = interfaceItemStates()[hand];
        if (state.item == item) {
            return { item != nullptr ? item->pid : -1, state.action };
        }
        return {};
    }

    // Bind live items even if a former item's storage was reused.
    void bindHands(const HandMode* saved)
    {
        Object* items[] = { critterGetItem1(gDude), critterGetItem2(gDude) };
        InterfaceItemAction actions[HAND_COUNT] {};
        for (int hand = 0; hand < HAND_COUNT; hand++) {
            const int pid = items[hand] != nullptr ? items[hand]->pid : -1;
            actions[hand] = saved != nullptr && saved[hand].pid == pid
                ? saved[hand].action
                : INTERFACE_ITEM_ACTION_DEFAULT;
            InterfaceItemState& state = interfaceItemStates()[hand];
            state.item = nullptr;
            state.action = actions[hand] == INTERFACE_ITEM_ACTION_DEFAULT ? INTERFACE_ITEM_ACTION_PRIMARY : actions[hand];
        }
        interfaceUpdateItems(false, actions[HAND_LEFT], actions[HAND_RIGHT]);
    }

    // Saves the player's state before control moves to a critter.
    void saveRealDudeState()
    {
        gRealDude.dude = gDude;
        gRealDude.artVaultGuyNum = _art_vault_guy_num;
        gRealDude.currentHand = interfaceGetCurrentHand();
        gRealDude.hands[HAND_LEFT] = handMode(critterGetItem1(gDude), HAND_LEFT);
        gRealDude.hands[HAND_RIGHT] = handMode(critterGetItem2(gDude), HAND_RIGHT);
        gRealDude.turnObject = _combat_whose_turn();
        gDelayedExperience = 0;
        traitsGetSelected(&gRealDude.traits[0], &gRealDude.traits[1]);
        perkGetDudeRanks(gRealDude.perkRanks);
        strncpy(gRealDude.name, critterGetName(gDude), sizeof(gRealDude.name) - 1);
        gRealDude.name[sizeof(gRealDude.name) - 1] = '\0';
        gRealDude.level = pcGetStat(PC_STAT_LEVEL);
        gRealDude.lastLevel = characterEditorGetLastLevel();
        gRealDude.experience = pcGetStat(PC_STAT_EXPERIENCE);
        gRealDude.freePerk = characterEditorGetFreePerk();
        gRealDude.unspentSkillPoints = pcGetStat(PC_STAT_UNSPENT_SKILL_POINTS);

        unsigned int sneakTime = 0;
        gRealDude.sneakWorking = dudeGetSneakWorking();
        if (dudeHasState(DUDE_STATE_SNEAKING)) {
            if (!queueFindEventTime(gRealDude.dude, EVENT_TYPE_SNEAK, &sneakTime)) {
                sneakTime = 0;
            }
            queueRemoveEventsByType(gRealDude.dude, EVENT_TYPE_SNEAK);
        }
        gRealDude.sneakQueueTime = sneakTime;

        skillsGetTagged(gRealDude.tags, NUM_TAGGED_SKILLS);

        for (int index = 0; index < drugGetAddictionCount() && index < kMaxDrugs; index++) {
            int pid;
            int gvar;
            drugGetAddiction(index, &pid, &gvar);
            gRealDude.addictionGvars[index] = gGameGlobalVars[gvar];
        }

        gRealDude.isSaved = true;
        gSkipArmorClassAnimation = true;
        debugPrint("\n[SFALL] Save dude state.");
    }

    // Takes control of [npc].
    void setCurrentDude(Object* npc)
    {
        debugPrint("\n[SFALL] Take control of critter.");

        Skill noTags[NUM_TAGGED_SKILLS];
        for (Skill& tag : noTags) {
            tag = SKILL_INVALID;
        }
        skillsSetTagged(noTags, NUM_TAGGED_SKILLS);

        traitsSetSelected(TRAIT_INVALID, TRAIT_INVALID);

        // A party member's own perks; none for anyone else.
        int partyIndex = partyMemberIndexByPid(npc->pid);
        perkLoadDudeRanksFromPartyMember(partyIndex - 1);

        int level = partyIndex != 0 ? partyMemberGetCurrentLevel(npc) : 0;
        pcSetStatRaw(PC_STAT_LEVEL, level);
        characterEditorSetLastLevel(level);

        dudeSetName(critterGetName(npc));

        pcSetStatRaw(PC_STAT_EXPERIENCE, 0);
        characterEditorSetFreePerk(0);
        pcSetStatRaw(PC_STAT_UNSPENT_SKILL_POINTS, 0);
        dudeSetSneakWorking(0);

        // The active hand is the one whose weapon the critter shows.
        int critterAnimation = static_cast<int>(FrmId(npc).weaponAnimation());
        Hand hand = weaponAnimationOf(critterGetItem1(npc)) == critterAnimation ? HAND_LEFT : HAND_RIGHT;
        interfaceSetCurrentHand(hand);

        // Its own addictions.
        bool isAddict = false;
        for (int index = 0; index < drugGetAddictionCount(); index++) {
            int pid;
            int gvar;
            drugGetAddiction(index, &pid, &gvar);
            gGameGlobalVars[gvar] = 0;
        }
        for (int index = 0; index < drugGetAddictionCount(); index++) {
            int pid;
            int gvar;
            drugGetAddiction(index, &pid, &gvar);
            if (isAddictedTo(npc, pid)) {
                gGameGlobalVars[gvar] = 1;
                isAddict = true;
            }
        }
        setNpcFlag(npc->pid, CRITTER_DUDE_ADDICTED, isAddict);

        // The dude pointers last.
        combatSetTurnObject(npc);
        gDude = npc;
        inventorySetDude(npc, npc->pid);
        _art_vault_guy_num = FrmId(npc).frameId<CritterFrameId>();

        gControllingNpc = true;
        auto slot = std::find_if(gWeaponState.begin(), gWeaponState.end(),
            [npc](const WeaponStateSlot& entry) { return entry.npcId == npc->id; });
        bindHands(slot == gWeaponState.end() ? nullptr : slot->hands);

        if (npcFlag(npc, CRITTER_DUDE_SNEAKING)) {
            bool exists = false;
            for (const PartySneakWorking& member : gPartySneakWorking) {
                if (member.objectId == npc->id) {
                    // A sneak check due before now runs again instead.
                    exists = member.sneakQueueTime > gameTimeGetTime();
                    if (exists) {
                        queueAddEvent(member.sneakQueueTime - gameTimeGetTime(), npc, nullptr, EVENT_TYPE_SNEAK);
                        dudeSetSneakWorking(member.sneakWorking);
                    }
                    break;
                }
            }
            if (!exists) {
                sneakEventProcess(npc, nullptr);
            }
        }

        interfaceBarRefresh();
    }

    // Gives the player his state back.
    void restoreRealDudeState(bool redraw)
    {
        Object* dude = gRealDude.dude;

        gElevation = dude->elevation;

        gDude = dude;
        inventorySetDude(dude, dude->pid);
        _art_vault_guy_num = gRealDude.artVaultGuyNum;

        interfaceSetCurrentHand(gRealDude.currentHand);
        combatSetTurnObject(gRealDude.turnObject);
        traitsSetSelected(gRealDude.traits[0], gRealDude.traits[1]);
        perkSetDudeRanks(gRealDude.perkRanks);
        dudeSetName(gRealDude.name);
        pcSetStatRaw(PC_STAT_LEVEL, gRealDude.level);
        characterEditorSetLastLevel(gRealDude.lastLevel);
        pcSetStatRaw(PC_STAT_EXPERIENCE, gRealDude.experience);
        characterEditorSetFreePerk(gRealDude.freePerk);
        pcSetStatRaw(PC_STAT_UNSPENT_SKILL_POINTS, gRealDude.unspentSkillPoints);

        dudeSetSneakWorking(0);
        if (gRealDude.sneakQueueTime != 0 && dudeHasState(DUDE_STATE_SNEAKING)) {
            unsigned int now = gameTimeGetTime();
            queueAddEvent(gRealDude.sneakQueueTime > now ? gRealDude.sneakQueueTime - now : 0, dude, nullptr, EVENT_TYPE_SNEAK);
            dudeSetSneakWorking(gRealDude.sneakWorking);
        }

        skillsSetTagged(gRealDude.tags, NUM_TAGGED_SKILLS);

        gControllingNpc = false;
        gRealDude.isSaved = false;

        for (int index = 0; index < drugGetAddictionCount() && index < kMaxDrugs; index++) {
            int pid;
            int gvar;
            drugGetAddiction(index, &pid, &gvar);
            gGameGlobalVars[gvar] = gRealDude.addictionGvars[index];
        }

        bindHands(gRealDude.hands);
        if (gDelayedExperience != 0) {
            int experience = gDelayedExperience;
            gDelayedExperience = 0;
            pcAddExperience(experience);
        }
        if (redraw) {
            gSkipArmorClassAnimation = false;
            interfaceBarRefresh();
        }

        debugPrint("\n[SFALL] Restore control to dude.\n");
    }

    void saveWeaponMode(bool swapped)
    {
        // Hand flags have moved, but the interface still refers to the old hands.
        WeaponStateSlot current { gDude->id, {
                                                 handMode(critterGetItem1(gDude), swapped ? HAND_RIGHT : HAND_LEFT),
                                                 handMode(critterGetItem2(gDude), swapped ? HAND_LEFT : HAND_RIGHT),
                                             } };
        for (auto& slot : gWeaponState) {
            if (slot.npcId == current.npcId) {
                slot = current;
                return;
            }
        }
        gWeaponState.push_back(current);
    }

    // A weapon in the active left hand moves to the right one (NPCs attack
    // with the right), and the selected weapon modes are kept.
    void npcWeaponTweak()
    {
        bool isSwap = false;
        if (interfaceGetCurrentHand() == HAND_LEFT) {
            Object* leftItem = critterGetItem1(gDude);
            if (leftItem != nullptr) {
                isSwap = true;
                Object* rightItem = critterGetItem2(gDude);
                leftItem->flags &= ~OBJECT_IN_LEFT_HAND;
                leftItem->flags |= OBJECT_IN_RIGHT_HAND;
                if (rightItem != nullptr) {
                    rightItem->flags &= ~OBJECT_IN_RIGHT_HAND;
                    rightItem->flags |= OBJECT_IN_LEFT_HAND;
                }
            }
        }
        saveWeaponMode(isSwap);
    }

} // namespace

static void switchToCritter(Object* critter)
{
    if (gSkipArmorClassAnimation && critter != nullptr && critter == gRealDude.dude) {
        gSkipArmorClassAnimation = false;
    }

    if (gControllingNpc) {
        if (npcFlag(gDude, CRITTER_DUDE_SNEAKING)) {
            // The controlled critter's sneak state waits for its next turn.
            unsigned int sneakTime = 0;
            if (!queueFindEventTime(gDude, EVENT_TYPE_SNEAK, &sneakTime)) {
                sneakTime = 0;
            }
            bool exists = false;
            for (PartySneakWorking& member : gPartySneakWorking) {
                if (member.objectId == gDude->id) {
                    member.sneakQueueTime = sneakTime;
                    member.sneakWorking = dudeGetSneakWorking();
                    exists = true;
                    break;
                }
            }
            if (!exists) {
                gPartySneakWorking.push_back({ gDude->id, gDude->pid, sneakTime, dudeGetSneakWorking() });
            }
            queueRemoveEventsByType(gDude, EVENT_TYPE_SNEAK);
        }

        npcWeaponTweak();
        if (critter == nullptr || critter == gRealDude.dude) {
            restoreRealDudeState(critter != nullptr);
        }
    }

    if (critter != nullptr && critter != partyControlRealDude()) {
        if (!gControllingNpc && !gRealDude.isSaved) {
            saveRealDudeState();
        }
        setCurrentDude(critter);
    }
}

bool partyControlSwitchToCritter(Object* critter)
{
    if (inventoryTransactionActive()) {
        return false;
    }
    switchToCritter(critter);
    return true;
}

Object* partyControlRealDude()
{
    return gControllingNpc ? gRealDude.dude : gDude;
}

bool partyControlIsNpcControlled()
{
    return gControllingNpc;
}

void partyControlEnd()
{
    if (gControllingNpc) {
        switchToCritter(gRealDude.dude);
    }
    gSkipArmorClassAnimation = false;
}

void partyControlOnObjectRemoved(Object* object)
{
    if (gControllingNpc) {
        if (gRealDude.turnObject == object) {
            gRealDude.turnObject = nullptr;
        }
        if (object == gDude || object == gRealDude.dude) {
            partyControlEnd();
        }
    }
}

void partyControlReset()
{
    partyControlEnd();
    gRealDude.dude = nullptr;
    gRealDude.isSaved = false;
    gPartySneakWorking.clear();
    gWeaponState.clear();
}

void partyControlOnMapExit()
{
    partyControlEnd();
    for (const PartySneakWorking& member : gPartySneakWorking) {
        setNpcFlag(member.pid, CRITTER_DUDE_SNEAKING, false);
    }
    gPartySneakWorking.clear();
    gWeaponState.clear();
}

bool partyControlSkipArmorClassAnimation()
{
    return gSkipArmorClassAnimation;
}

bool partyControlHoldExperience(int xp)
{
    if (!gControllingNpc) {
        return false;
    }
    gDelayedExperience += xp;
    return true;
}

int partyControlPerkRank(Object* critter, Perk perk)
{
    if (gControllingNpc && critter == gRealDude.dude) {
        return perk >= 0 && perk < PERK_COUNT ? gRealDude.perkRanks[perk] : 0;
    }
    return perkGetRank(critter, perk);
}

int partyControlTraitLevel(Object* critter, Trait trait)
{
    if (gControllingNpc && critter == gRealDude.dude) {
        return trait == gRealDude.traits[0] || trait == gRealDude.traits[1] ? 1 : 0;
    }
    return traitIsSelected(trait) ? 1 : 0;
}

const char* partyControlRealDudeName()
{
    return gControllingNpc ? gRealDude.name : nullptr;
}

void partyControlSneakTurnedOff()
{
    if (gControllingNpc) {
        removeSneakWorking(gDude);
    }
}

bool partyControlCanHold(int dudeFid, Object* item)
{
    if (item == nullptr || itemGetType(item) != ITEM_TYPE_WEAPON) {
        return true;
    }
    int fid = (dudeFid & 0xFFFF0FFF) | (weaponAnimationOf(item) << 12);
    return FrmId(fid).exist();
}

void partyControlShowCantDoThat()
{
    MessageListItem messageListItem;
    // I can't do that.
    char* text = getmsg(&gProtoMessageList, &messageListItem, 675);
    if (text != nullptr) {
        displayMonitorAddMessage(text);
    }
}

} // namespace fallout
