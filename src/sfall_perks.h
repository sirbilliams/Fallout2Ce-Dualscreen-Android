#ifndef FALLOUT_SFALL_PERKS_H_
#define FALLOUT_SFALL_PERKS_H_

#include <stddef.h>

#include <string>
#include <vector>

namespace fallout {

// sfall's fake perks and traits: perks and traits scripts give the player
// (set_fake_perk, set_fake_trait) beside the game's own, shown in the
// character screen's perks list and kept in sfallgv.sav.

struct SfallFakePerk {
    // Perks: the rank (1 to 100); traits: 1.
    int level = 0;
    // The picture: a frame of skilldex.lst.
    int image = 0;
    std::string name;
    std::string description;
    // 0 - the player's; sfall's party control gives party members theirs (an
    // object id), kept in saves as they are.
    int ownerId = 0;
    // sfall's extra perks (perks.ini); -1 for a script's fake perk.
    short id = -1;
};

void sfallPerksReset();

// [level] 0 removes the perk, a negative one does nothing; at most 100.
void sfallSetFakePerk(const char* name, int level, int image, const char* description);
// [active] 0 removes the trait, a negative one does nothing.
void sfallSetFakeTrait(const char* name, int active, int image, const char* description);
// Rank for the active critter, or 0 if it does not own the perk.
int sfallHasFakePerk(const char* name, int objectId = 0, bool player = true);
int sfallHasFakePerk(int extraPerkId, int playerId = 0);
// 1 when the active critter has the fake trait.
int sfallHasFakeTrait(const char* name, int objectId = 0, bool player = true);

// All fake perks and traits from the save.
const std::vector<SfallFakePerk>& sfallFakePerks();
const std::vector<SfallFakePerk>& sfallFakeTraits();
bool sfallFakeOwnedBy(const SfallFakePerk& perk, int objectId, bool player);

// sfall's three sections of sfallgv.sav (traits, perks, selectable perks):
// each a count, then packed 1096-byte records.
std::vector<unsigned char> sfallPerksSerialize();
// Replaces the lists with [data]'s; false, changing nothing, when it is cut
// short. [consumed] - the bytes the three sections take.
bool sfallPerksDeserialize(const unsigned char* data, size_t size, size_t* consumed);

} // namespace fallout

#endif /* FALLOUT_SFALL_PERKS_H_ */
