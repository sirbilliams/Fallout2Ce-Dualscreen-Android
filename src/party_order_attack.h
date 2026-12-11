#ifndef FALLOUT_PARTY_ORDER_ATTACK_H_
#define FALLOUT_PARTY_ORDER_ATTACK_H_

#include "obj_types.h"

namespace fallout {

// SFALL: Party order attack (PartyControl.cpp OrderAttackPatch, turned on by
// metarule3(999) - gl_partycontrol's [CombatControl] Mode=3). In combat a
// party member's action menu orders it to attack a picked enemy; its AI then
// goes for that enemy until it dies or combat ends.

void partyOrderAttackEnable();
bool partyOrderAttackIsEnabled();

// Whether [critter]'s action menu has the order (in combat, a party member).
bool partyOrderAttackOffered(Object* critter);

// Picks the target for [partyMember]: the critter under the cursor, outlined
// flashing red when it can be ordered (in combat, seen and reachable by the
// member) or grey when not. A left click on a red one orders the attack;
// right click or Escape cancel. On touch see partyOrderAttackTouchTap.
void partyOrderAttackPickTarget(Object* partyMember);

// While picking, the cursor shows no hit chance.
bool partyOrderAttackIsPicking();

// CE: A tap on the map while picking (touch has no cursor to point with):
// [critter] tapped, or nullptr. The first tap on an enemy outlines it as
// the cursor would, a second on the same one orders the attack, anything
// else cancels.
void partyOrderAttackTouchTap(Object* critter);

// The enemy [member] was ordered to attack, nullptr when none or it died.
Object* partyOrderAttackTargetOf(Object* member);

// combat_ai: before the AI looks for an enemy, a player's-team critter's
// ordered target becomes the one that hit it.
void partyOrderAttackBeforeAiTarget(Object* attacker);

// Combat ended or the game was reset: orders are forgotten.
void partyOrderAttackReset();

} // namespace fallout

#endif /* FALLOUT_PARTY_ORDER_ATTACK_H_ */
