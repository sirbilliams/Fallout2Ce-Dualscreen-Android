#ifndef FALLOUT_PARTY_CONTROL_H_
#define FALLOUT_PARTY_CONTROL_H_

#include "obj_types.h"
#include "perk_defs.h"
#include "trait_defs.h"

namespace fallout {

// SFALL: Party control (PartyControl.cpp): set_dude_obj makes another
// critter the dude. The player's name, level, experience, perks, traits,
// tagged skills, hands, sneak and addictions are put aside and the
// critter's own put in their place until control returns to the player.

// set_dude_obj: [critter] becomes the dude; the player (or nullptr) gives
// control back to the player.
bool partyControlSwitchToCritter(Object* critter);

// real_dude_obj: the player, whoever the dude is.
Object* partyControlRealDude();

bool partyControlIsNpcControlled();

// The game is reset (loaded or left): the player is the dude again.
void partyControlReset();

// Restore the player before an actor or turn leaves play.
void partyControlEnd();
void partyControlOnObjectRemoved(Object* object);

// map_exit_p_proc: controlled critters stop sneaking.
void partyControlOnMapExit();

// The end of the dude's combat turn doesn't animate the armor class
// counter while the player has handed control over.
bool partyControlSkipArmorClassAnimation();

// op_give_exp_points: experience a script gives while a critter is
// controlled waits for the player. True when [xp] was held.
bool partyControlHoldExperience(int xp);

// op_has_trait for the player while a critter is controlled: his own perks
// and traits, not the controlled critter's.
int partyControlPerkRank(Object* critter, Perk perk);
int partyControlTraitLevel(Object* critter, Trait trait);

// proto_name for the player's proto: his own name, not the controlled
// critter's. nullptr when the player is the dude.
const char* partyControlRealDudeName();

// pc_flag_off for sneaking: the controlled critter's saved sneak state goes.
void partyControlSneakTurnedOff();

// Whether the art [dudeFid] holding weapon [item] exists; anything that
// isn't a weapon can be held.
bool partyControlCanHold(int dudeFid, Object* item);

// "I can't do that."
void partyControlShowCantDoThat();

} // namespace fallout

#endif /* FALLOUT_PARTY_CONTROL_H_ */
