#include "sfall_ext.h"

#include <SDL_endian.h>
#include <string.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "db.h"
#include "debug.h"
#include "platform_compat.h"
#include "scripts.h"
#include "sfall_arrays.h"
#include "sfall_global_vars.h"
#include "sfall_perks.h"

namespace fallout {

/**
 * Load mods from the mod directory
 */
void sfallLoadMods()
{
    // SFALL: additional mods from the mods directory / mods_order.txt
    const char* modsPath = "mods";
    const char* loadOrderFilename = "mods_order.txt";

    char loadOrderFilepath[COMPAT_MAX_PATH];
    compat_makepath(loadOrderFilepath, nullptr, modsPath, loadOrderFilename, nullptr);

    // If the mods folder does not exist, create it.
    compat_mkdir(modsPath);

    // If load order file does not exist, initialize it automatically with mods already in the mods folder.
    if (compat_access(loadOrderFilepath, 0) != 0) {
        debugPrint("Generating Mods Order file based on the contents of Mods folder: %s\n", loadOrderFilepath);

        File* stream = fileOpen(loadOrderFilepath, "wt");
        if (stream != nullptr) {
            char** fileList;
            int fileListLength = fileNameListInit("mods\\*.dat", &fileList);

            for (int index = 0; index < fileListLength; index++) {
                fileWriteString(fileList[index], stream);
                fileWriteString("\n", stream);
            }
            fileClose(stream);
            fileNameListFree(&fileList, 0);
        }
    }

    // Add mods from load order file.
    File* stream = fileOpen(loadOrderFilepath, "r");
    if (stream != nullptr) {
        int numMods = 0;
        char mod[COMPAT_MAX_PATH];
        while (fileReadString(mod, COMPAT_MAX_PATH, stream)) {
            std::string modPath { mod };

            if (modPath.find_first_of(";#") != std::string::npos)
                continue; // skip comments

            // ltrim
            modPath.erase(modPath.begin(), std::find_if(modPath.begin(), modPath.end(), [](unsigned char ch) {
                return !isspace(ch);
            }));

            // rtrim
            modPath.erase(std::find_if(modPath.rbegin(), modPath.rend(), [](unsigned char ch) {
                return !isspace(ch);
            }).base(),
                modPath.end());

            if (modPath.empty())
                continue; // skip empty lines

            char normalizedModPath[COMPAT_MAX_PATH];
            compat_makepath(normalizedModPath, nullptr, modsPath, modPath.c_str(), nullptr);

            if (compat_access(normalizedModPath, 0) == 0) {
                debugPrint("Loading mod %s\n", normalizedModPath);
                if (dbOpen(normalizedModPath, nullptr) != -1) {
                    numMods++;
                } else {
                    debugPrint("Error opening mod %s\n", normalizedModPath);
                }
            } else {
                debugPrint("Skipping invalid mod entry %s in %s\n", normalizedModPath, loadOrderFilepath);
            }
        }
        fileClose(stream);
        debugPrint("Loaded %d mods from %s\n", numMods, loadOrderFilepath);
    } else {
        debugPrint("Error opening %s for read\n", loadOrderFilepath);
    }
}

// Binary layout of sfallgv.sav (must match sfall's SaveGame2 / LoadGame_Before order):
//   global vars | nextObjectId(4) | addedYears(4) | fakeTraitsCount(4) |
//   fakePerksCount(4) | fakeSelectablePerksCount(4) | arrays | drugPidsCount(4)
// Each fake* count is followed by that many packed 1096-byte records.
//
// Native sfall uses little-endian words. Earlier CE saves used big-endian
// only for nextObjectId. CE writes zeros for addedYears and drugPidsCount.

bool sfallSaveGameData(File* stream)
{
    if (!sfall_gl_vars_save(stream)) {
        debugPrint("LOADSAVE (SFALL): ** Error saving global vars **\n");
        return false;
    }

    uint32_t nextObjectId = SDL_SwapLE32(static_cast<uint32_t>(scriptsGetUniqueObjectIdCounter()));
    if (fileWrite(&nextObjectId, sizeof(nextObjectId), 1, stream) != 1) {
        debugPrint("LOADSAVE (SFALL): ** Error saving next object id **\n");
        return false;
    }

    // addedYears (not in CE: zero), then the fake perks and traits.
    int32_t zero = 0;
    if (fileWrite(&zero, sizeof(zero), 1, stream) != 1) {
        debugPrint("LOADSAVE (SFALL): ** Error saving added years **\n");
        return false;
    }
    std::vector<unsigned char> perks = sfallPerksSerialize();
    if (fileWrite(perks.data(), 1, perks.size(), stream) != perks.size()) {
        debugPrint("LOADSAVE (SFALL): ** Error saving fake perks **\n");
        return false;
    }

    if (!sfallArraysSave(stream)) {
        debugPrint("LOADSAVE (SFALL): ** Error saving arrays **\n");
        return false;
    }

    if (fileWrite(&zero, sizeof(zero), 1, stream) != 1) { // drugPidsCount
        debugPrint("LOADSAVE (SFALL): ** Error saving drug pids **\n");
        return false;
    }

    return true;
}

bool sfallLoadGameData(File* stream, bool legacyCeObjectId)
{
    constexpr int kMaxSidecarSize = 64 * 1024 * 1024;
    const long size = xfileGetSize(stream);
    if (size < 0 || size > kMaxSidecarSize || !sfall_gl_vars_load(stream)) {
        debugPrint("LOADSAVE (SFALL): ** Error loading global vars **\n");
        return false;
    }

    if (fileTell(stream) == size) {
        scriptsRestoreUniqueObjectIdCounter(OBJECT_ID_UNIQUE_START);
        return true; // globals-only sidecar
    }

    uint32_t encodedObjectId;
    if (fileRead(&encodedObjectId, sizeof(encodedObjectId), 1, stream) != 1) {
        return false;
    }
    // Older CE sidecars used the engine's big-endian writer for this word.
    // Native sfall and current CE write it little-endian.
    int nextObjectId = static_cast<int32_t>(legacyCeObjectId
            ? SDL_SwapBE32(encodedObjectId)
            : SDL_SwapLE32(encodedObjectId));

    // addedYears is one DWORD; each fake-perk section is a count followed
    // by packed 1096-byte FakePerk records (Perks::Save in real sfall).
    // Reading just the counts puts the arrays reader inside the first record.
    int32_t ignored;
    if (fileTell(stream) == size) {
        scriptsRestoreUniqueObjectIdCounter(nextObjectId);
        return true;
    }
    if (fileRead(&ignored, sizeof(ignored), 1, stream) != 1) {
        return false;
    }
    // The three fake perk sections (sfall_perks.h): each a count, then
    // 1096-byte records.
    std::vector<unsigned char> perks;
    for (int section = 0; section < 3; section++) {
        uint32_t encodedCount;
        if (fileRead(&encodedCount, sizeof(encodedCount), 1, stream) != 1) {
            return false;
        }
        constexpr int kFakePerkSize = 1096;
        constexpr uint32_t kMaxFakePerks = 4096;
        uint32_t count = SDL_SwapLE32(encodedCount);
        long pos = fileTell(stream);
        long remaining = size - pos;
        if (pos < 0 || remaining < 0 || count > kMaxFakePerks
            || count > static_cast<unsigned long>(remaining) / kFakePerkSize) {
            return false;
        }
        size_t start = perks.size();
        perks.resize(start + 4 + static_cast<size_t>(count) * kFakePerkSize);
        memcpy(perks.data() + start, &encodedCount, 4);
        size_t records = static_cast<size_t>(count) * kFakePerkSize;
        if (records != 0 && fileRead(perks.data() + start + 4, 1, records, stream) != records) return false;
    }
    size_t consumed;
    if (!sfallPerksDeserialize(perks.data(), perks.size(), &consumed)) return false;

    if (!sfallArraysLoad(stream)) {
        // Corrupted save.
        debugPrint("LOADSAVE (SFALL): ** Error loading arrays **\n");
        return false;
    }

    scriptsRestoreUniqueObjectIdCounter(nextObjectId);

    return true;
}

} // namespace fallout
