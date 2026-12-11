#ifndef PARTY_MEMBER_H
#define PARTY_MEMBER_H

#include <vector>

#include "combat_ai_defs.h"
#include "config.h"
#include "db.h"
#include "obj_types.h"
#include "scripts.h"
#include "skill_defs.h"

namespace fallout {

extern int gPartyMemberDescriptionsLength;
extern std::vector<int> gPartyMemberPids;

int partyMemberParseConfig(Config* config, bool reindex = false);
int partyMembersInit();
void partyMembersReset();
void partyMembersExit();
int partyMemberAdd(Object* object);
int partyMemberRemove(Object* object);
int _partyMemberPrepSave();
int _partyMemberUnPrepSave();
int partyMembersSave(File* stream);
int _partyMemberPrepLoad();
int _partyMemberRecoverLoad();
int partyMembersLoad(File* stream);
void _partyMemberClear();
int _partyMemberSyncPosition();
int _partyMemberRestingHeal(int hours);
Object* partyMemberFindByProtoId(const ProtoId& protoId);
bool _isPotentialPartyMember(Object* object);
bool objectIsPartyMember(Object* object);
bool partyMemberProtoIdCanEquipArmor(const ProtoId& protoId);
int _getPartyMemberCount();
int _partyMemberPrepItemSaveAll();
int partyMemberGetCurrentLevel(Object* object);
Skill partyMemberGetBestSkill(Object* object);
Object* partyMemberGetBestInSkill(Skill skill);
int partyGetBestSkillValue(Skill skill);
void _partyMemberSaveProtos();
bool partyMemberSupportsDisposition(Object* object, Disposition disposition);
bool partyMemberSupportsAreaAttackMode(Object* object, AreaAttackMode areaAttackMode);
bool partyMemberSupportsRunAwayMode(Object* object, RunAwayMode runAwayMode);
bool partyMemberSupportsBestWeapon(Object* object, BestWeapon bestWeapon);
bool partyMemberSupportsDistance(Object* object, DistanceMode distanceMode);
bool partyMemberSupportsAttackWho(Object* object, AttackWho attackWho);
bool partyMemberSupportsChemUse(Object* object, ChemUse chemUse);
int _partyMemberIncLevels();
// SFALL: inc_npc_level - the party member of [pid] (or named [name] when
// [pid] is 0) levels up now, whatever the player's level and the chance.
void partyMemberIncLevel(int pid, const char* name);
// SFALL: get_npc_level - the member's level (stage), -1 when not in the party.
int partyMemberGetLevel(int pid, const char* name);
bool partyMemberEngineLevelUpEnabled();
void partyMemberSetEngineLevelUpEnabled(bool enabled);
bool partyIsAnyoneCanBeHealedByRest();
int partyGetMaxWoundToHealByRest();
std::vector<Object*> get_all_party_members_objects(bool include_hidden);

} // namespace fallout

#endif /* PARTY_MEMBER_H */
