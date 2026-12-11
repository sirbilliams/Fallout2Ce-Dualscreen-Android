#include "ce_save_game.h"

#include <charconv>
#include <cstring>
#include <string>
#include <system_error>
#include <vector>

#include "art.h"
#include "character_editor.h"
#include "config.h"
#include "debug.h"
#include "map.h"
#include "platform_compat.h"
#include "stat.h"

namespace fallout {

static constexpr char kPerksSection[] = "perks";
static constexpr char kOwedLevelsKey[] = "owed_levels";

static std::string serializeOwedPerkLevels(const std::vector<int>& levels)
{
    std::string value;
    for (size_t index = 0; index < levels.size(); index++) {
        if (index != 0) {
            value += ',';
        }

        value += std::to_string(levels[index]);
    }

    return value;
}

static bool parseOwedPerkLevels(const char* value, std::vector<int>& levels)
{
    levels.clear();

    const char* end = value + strlen(value);
    while (value != end) {
        int level;
        auto result = std::from_chars(value, end, level);
        if (result.ec != std::errc() || result.ptr == value) {
            return false;
        }

        levels.push_back(level);
        if (result.ptr == end) {
            return true;
        }

        if (*result.ptr != ',') {
            return false;
        }

        value = result.ptr + 1;
        if (value == end) {
            return false;
        }
    }

    return true;
}

bool ceSaveGameData(const char* path, bool automaticSuspend)
{
    ScopedConfig config;
    if (!config) {
        return false;
    }

    // Unvisited maps are copied through the slot untouched. Retain their
    // input format even after other maps have been rewritten and marked.
    if (!configSetInt(config.get(), "maps", "unmarked_tile_bits", static_cast<int>(gUnmarkedSavedMapTileEncoding))) {
        return false;
    }
    if ((gSavedMapsUseMoreTiles || gUnmarkedSavedMapTileEncoding == MapTileEncoding::MoreTiles14)
        && !configSetInt(config.get(), "maps", "tile_format_version", 1)) {
        return false;
    }
    if (!configSetBool(config.get(), "sfall", "little_endian_object_id", true)
        || !configSetInt(config.get(), "player", "level", pcGetStat(PC_STAT_LEVEL))
        || !configSetBool(config.get(), "player", "automatic_suspend", automaticSuspend)) {
        return false;
    }
    std::string owedLevels = serializeOwedPerkLevels(characterEditorGetOwedPerkLevels());
    if (!configSetString(config.get(), kPerksSection, kOwedLevelsKey, owedLevels.c_str())) {
        return false;
    }

    return configWrite(config.get(), path, false);
}

void ceLoadMapTileEncoding(const char* slotDir)
{
    std::string dir = slotDir;
    std::string cePath = dir + "ce.sav";
    int bits = 0;
    int version = 0;
    if (compat_access(cePath.c_str(), 0) == 0) {
        ScopedConfig config { cePath.c_str(), false };
        if (config) {
            configGetInt(config.get(), "maps", "unmarked_tile_bits", &bits);
            configGetInt(config.get(), "maps", "tile_format_version", &version);
        }
    }
    gUnmarkedSavedMapTileEncoding = mapTileEncoding(0, bits, mapDefaultTileEncoding());
    gSavedMapsUseMoreTiles = version == 1 || gUnmarkedSavedMapTileEncoding == MapTileEncoding::MoreTiles14;
}

bool ceUsesLegacySfallObjectId(const char* path)
{
    if (compat_access(path, 0) != 0) {
        return false;
    }
    ScopedConfig config { path, false };
    if (!config) {
        return false;
    }
    bool littleEndian;
    if (configGetBool(config.get(), "sfall", "little_endian_object_id", &littleEndian)) {
        return !littleEndian;
    }
    // CE always wrote the player level. A tile-only override can be used
    // with an imported native sfall slot.
    int level;
    return configGetInt(config.get(), "player", "level", &level);
}

void ceLoadGameData(const char* path)
{
    if (compat_access(path, 0) == 0) {
        ScopedConfig config { path, false };
        char* owedLevelsValue;
        std::vector<int> owedLevels;
        if (config
            && configGetString(config.get(), kPerksSection, kOwedLevelsKey, &owedLevelsValue)
            && parseOwedPerkLevels(owedLevelsValue, owedLevels)
            && characterEditorSetOwedPerkLevels(owedLevels)) {
            return;
        }

        debugPrint("LOADSAVE (CE): Invalid perk state in %s; using legacy fallback.\n", path);
    }

    characterEditorMigrateLegacyPerkSelectionState();
}

} // namespace fallout
