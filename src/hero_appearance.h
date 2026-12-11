#ifndef FALLOUT_HERO_APPEARANCE_H_
#define FALLOUT_HERO_APPEARANCE_H_

#include <string>
#include <utility>
#include <vector>

#include "art.h"
#include "xfile.h"

namespace fallout {

// sfall's Hero Appearance mod (ddraw.ini [Misc] EnableHeroAppearanceMod):
// the player's art comes from his look's folder or archive,
// appearance\h<m|f>R<race>S<style>[.dat], then that race's style 0, then
// the game's data (hero_appearance_rules.h). The critter list is doubled so
// that only the player gets it; his look is kept in sfall's global
// variables HAp_Race and HApStyle.

bool heroAppearanceEnabled();

// art.cc: the critter list's length before it was doubled (0 - not doubled,
// the mod off).
void heroAppearanceSetCritterCount(int count);
int heroAppearanceCritterCount();

// The player's critter FID in his own copy of the list (and back out of it).
int heroAppearanceFidUp(int fid);
int heroAppearanceFidDown(int fid);

// fileOpen: a read of [path] from the player's look (nullptr - not there,
// the game's data then).
XFile* heroAppearanceOpen(const char* path, const char* mode);

int heroAppearanceRace();
int heroAppearanceStyle();

// sfall's set_hero_style / set_hero_race: a look that isn't there keeps the
// old one (except the default, race 0 style 0); a new race starts at style 0.
void heroAppearanceSetStyle(int style);
void heroAppearanceSetRace(int race);

// Every look a hero of the player's sex can have, as (race, style).
std::vector<std::pair<int, int>> heroAppearanceLooks();
// A look's name and description (its appstyle.msg, or apprace.msg for a
// race's style 0; the default look's from the default files).
void heroAppearanceDescribe(int race, int style, std::string& name, std::string& description);

// The player's standing art (no armor, no weapon) in look (race, style),
// for pictures of the looks side by side; internal_free() it. nullptr when
// there is none.
Art* heroAppearanceLoadPreview(int race, int style);

// The player's sex changed in character creation: the default look.
void heroAppearanceClear();
void heroAppearanceReset();
// A game started (new: the look chosen in creation is kept; loaded: the
// saved look): the player's art follows it.
void heroAppearanceOnGameStarted(bool newGame);
// Redraws the player with his look (refresh_pc_art).
void heroAppearanceRefreshDude();

} // namespace fallout

#endif /* FALLOUT_HERO_APPEARANCE_H_ */
