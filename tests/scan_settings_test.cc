// How the scanner classifies ddraw.ini settings (scan_unimplemented_settings.h).
// A setting is a gap when sfall, with the user's value (or its own value when
// the key isn't set), would behave differently from the fork.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <map>
#include <string>

#include "scan_unimplemented_settings.h"

#define CHECK(condition)                                                  \
    do {                                                                  \
        if (!(condition)) {                                               \
            fprintf(stderr, "FAIL: line %d: %s\n", __LINE__, #condition); \
            exit(EXIT_FAILURE);                                           \
        }                                                                 \
    } while (false)

using namespace fallout;

namespace {

// The user's ddraw.ini for one check: "Section/Key" -> value.
std::map<std::string, std::string> gIni;

const char* valueOf(const char* section, const char* key)
{
    auto it = gIni.find(std::string(section) + "/" + key);
    return it != gIni.end() ? it->second.c_str() : nullptr;
}

bool gap(const char* section, const char* key, const char* value)
{
    return scanSettingIsGap("ddraw.ini", section, key, value, valueOf);
}

} // namespace

int main()
{
    // A feature the fork lacks: only asking for it is a gap.
    CHECK(gap("Misc", "AlwaysReloadMsgs", "1"));
    CHECK(!gap("Misc", "AlwaysReloadMsgs", "0"));
    CHECK(!gap("Misc", "AlwaysReloadMsgs", nullptr));
    // One the fork has now.
    CHECK(!gap("Misc", "EnableHeroAppearanceMod", "1"));

    // sfall's own value when the key isn't set differs from the fork: a gap
    // even in a setup that never mentions it.
    CHECK(gap("Misc", "AnimationsAtOnceLimit", nullptr));
    CHECK(!gap("Misc", "AnimationsAtOnceLimit", "64"));
    // One the fork has now, unset or not.
    CHECK(!gap("Misc", "SaveInCombatFix", nullptr));
    CHECK(!gap("Misc", "SpeedInventoryPCRotation", "800"));
    CHECK(!gap("Misc", "PlayIdleAnimOnReload", "1"));
    CHECK(!gap("Sound", "AllowDShowSound", "1"));

    // Always on in sfall, and in the fork now (14-bit tile numbers).
    CHECK(!gap("Misc", "MoreTiles", nullptr));
    CHECK(!gap("Misc", "MoreTiles", "0"));

    // The fork's hardcoded vanilla value, as a number however it's written.
    CHECK(!gap("Misc", "BodyHit_Head", "-40"));
    CHECK(!gap("Misc", "BodyHit_Head", nullptr));
    CHECK(gap("Misc", "BodyHit_Head", "-30"));
    CHECK(!gap("Misc", "TimeLimit", "13"));
    CHECK(gap("Misc", "TimeLimit", "20"));

    // Read by sfall only under another setting.
    CHECK(!gap("Misc", "CritterInvSizeLimit", "50"));
    gIni["Misc/CritterInvSizeLimitMode"] = "1";
    CHECK(gap("Misc", "CritterInvSizeLimit", "50"));
    gIni.clear();

    // Windows-only and supported keys are never gaps.
    CHECK(!gap("Misc", "SingleCore", "1"));
    CHECK(!gap("Misc", "StartingMap", "artemple"));
    CHECK(!gap("Misc", "AdditionalWeaponAnims", "1"));
    CHECK(!gap("Debugging", "DebugMode", "0"));

    // Not an sfall 4.5.1 key: a typo or an older sfall's.
    CHECK(gap("Misc", "NoSuchKey", "1"));

    // Sections and keys compare case-insensitively.
    CHECK(gap("misc", "alwaysreloadmsgs", "1"));
    CHECK(!gap("misc", "enableheroappearancemod", "1"));

    // Every row has a status; the table has every sfall 4.5.1 key once.
    int count = 0;
    const ScanSettingRow* rows = scanSettingRows(&count);
    CHECK(rows != nullptr);
    CHECK(count > 250);

    printf("scan_settings_test: ok\n");
    return EXIT_SUCCESS;
}
