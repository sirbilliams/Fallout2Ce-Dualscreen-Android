#ifndef FALLOUT_HERO_APPEARANCE_RULES_H_
#define FALLOUT_HERO_APPEARANCE_RULES_H_

#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace fallout {

// sfall's Hero Appearance mod, the parts that are only rules
// (hero_appearance.h does the rest).

// A look's folder ([dat] false) or archive: appearance\h<m|f>R<race>S<style>.
std::string heroAppearancePath(bool female, int race, int style, bool dat);

// The critter list is doubled: entry [count] + i is the player's own copy
// of entry i. A critter FID moved into the player's copy (up) and back.
// [count] 0 - the mod is off, nothing moves.
int heroFidUp(int fid, int count);
int heroFidDown(int fid, int count);
bool heroIsHeroIndex(int index, int count);

// Every look a hero of that sex can have, as (race, style): race 0 style 0
// always; then each style while its folder or archive exists, races in
// order while their style 0 exists. [exists] - whether a path (folder or
// .dat) is there.
std::vector<std::pair<int, int>> heroAppearanceLooks(bool female, const std::function<bool(const std::string& path)>& exists);

} // namespace fallout

#endif /* FALLOUT_HERO_APPEARANCE_RULES_H_ */
