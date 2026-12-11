#ifndef FALLOUT_SCAN_UNIMPLEMENTED_SETTINGS_H_
#define FALLOUT_SCAN_UNIMPLEMENTED_SETTINGS_H_

namespace fallout {

// What Fallout 2 Dualscreen does with each setting of sfall's ddraw.ini, for
// --scan-unimplemented.
enum class ScanSettingStatus {
    // Read by Fallout 2 Dualscreen, directly or migrated to game.cfg / fallout2.cfg.
    Supported,
    // Means nothing on this engine (DirectDraw, Windows processes, the
    // console window...); [note] says why.
    NotApplicable,
    // Changes the game and Fallout 2 Dualscreen doesn't have it yet.
    Missing,
};

struct ScanSettingRow {
    const char* file;
    const char* section;
    const char* key;
    // The value in sfall's shipped ddraw.ini, "" for keys shipped commented out.
    const char* sfallDefault;
    ScanSettingStatus status;
    const char* note;
    // Missing keys: the value sfall uses when the key isn't set ("always" -
    // sfall no longer reads it and the behaviour is always on).
    const char* sfallAbsent;
    // Missing keys: the values (separated by '|') under which sfall behaves
    // as Fallout 2 Dualscreen does; "none" - no value does, "any" - every value does.
    const char* forkValues;
    // sfall reads the key only when [dependsSection] [dependsKey] is at least
    // [dependsAtLeast] (nullptr - always).
    const char* dependsSection;
    const char* dependsKey;
    int dependsAtLeast;
};

// Every key of sfall 4.5.1's ddraw.ini, one row each.
const ScanSettingRow* scanSettingRows(int* count);

// The user's value of a key, nullptr when it isn't set.
using ScanSettingValueOf = const char* (*)(const char* section, const char* key);

// A setting is a gap when sfall, with [value] (or its own value when [value]
// is nullptr, the key not set), would behave differently from Fallout 2 Dualscreen; and
// for keys that aren't sfall 4.5.1's at all. [valueOf] answers for the keys
// a key depends on.
bool scanSettingIsGap(const char* file, const char* section, const char* key, const char* value, ScanSettingValueOf valueOf);

} // namespace fallout

#endif /* FALLOUT_SCAN_UNIMPLEMENTED_SETTINGS_H_ */
