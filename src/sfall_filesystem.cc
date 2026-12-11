#include "sfall_filesystem.h"

#include <stdio.h>
#include <string.h>

#include <memory>
#include <string>
#include <vector>

#include "art.h"
#include "config.h"
#include "db.h"
#include "debug.h"
#include "game_asset_path.h"
#include "platform_compat.h"
#include "sfall_config.h"
#include "sfall_vfs.h"

namespace fallout {

// Names already logged as served (once each).
static std::vector<std::string> served;

bool sfallFileSystemOverride()
{
    // ddraw.ini [Misc] UseFileSystemOverride, as sfall reads it at start.
    static int enabled = -1;
    if (enabled == -1) {
        if (!gSfallConfigInitialized) {
            return false;
        }
        int value = 0;
        configGetInt(&gSfallConfig, SFALL_CONFIG_MISC_KEY, "UseFileSystemOverride", &value);
        enabled = value != 0 ? 1 : 0;
    }
    return enabled == 1;
}

int sfallFileSystemCreate(const char* path, int size)
{
    if (path == nullptr || path[0] == '\0') {
        return -1;
    }
    return sfallVfsCreate(path, size);
}

int sfallFileSystemCopy(const char* path, const char* source)
{
    std::string normalized = normalizeGameAssetPath(path != nullptr ? path : "");
    std::string normalizedSource = normalizeGameAssetPath(source != nullptr ? source : "");
    if (normalized.empty() || normalized.size() >= 128 || normalizedSource.empty()) {
        return -1;
    }

    int existing = sfallVfsFind(path);
    if (existing != -1) {
        if (sfallVfsRestoreSource(existing, normalizedSource.c_str())) {
            artCacheFlush();
        }
        return existing;
    }

    File* stream = fileOpen(normalizedSource.c_str(), "rb");
    if (stream == nullptr) {
        return -1;
    }
    long size = xfileGetSize(stream);
    if (size < 0 || size > kSfallVfsMaxSize) {
        fileClose(stream);
        return -1;
    }
    std::vector<unsigned char> data(size);
    bool read = size == 0 || fileRead(data.data(), 1, size, stream) == static_cast<size_t>(size);
    fileClose(stream);
    if (!read) {
        return -1;
    }

    int id = sfallVfsAdd(path, data.data(), size, normalizedSource.c_str());
    // The game reads the file anew.
    artCacheFlush();
    return id;
}

int sfallFileSystemFind(const char* path)
{
    return sfallVfsFind(path);
}

void sfallFileSystemDelete(int id)
{
    if (sfallVfsDelete(id)) {
        artCacheFlush();
    }
}

void sfallFileSystemReset()
{
    // Art read from virtual files is read anew (only then: a flush costs).
    bool hadFiles = !sfallVfsEmpty();
    sfallVfsReset();
    served.clear();
    if (hadFiles) {
        artCacheFlush();
    }
}

bool sfallFileSystemResolveAlias(const char* path, char* resolvedPath, size_t resolvedPathSize)
{
    if (path == nullptr || path[0] == '\0' || resolvedPath == nullptr || resolvedPathSize == 0) {
        return false;
    }

    std::string normalized = normalizeGameAssetPath(path);
    if (normalized.empty()) {
        return false;
    }

    int id = sfallVfsFind(path);
    const char* source = sfallVfsSource(id);
    if (source == nullptr || source == normalized) {
        return false;
    }

    // With the override the copy itself is read (sfallFileSystemOpen).
    if (sfallFileSystemOverride()) {
        return false;
    }

    int written = snprintf(resolvedPath, resolvedPathSize, "%s", source);
    return written >= 0 && static_cast<size_t>(written) < resolvedPathSize;
}

std::shared_ptr<std::vector<unsigned char>> sfallFileSystemOpen(const char* path)
{
    if (path == nullptr) {
        return nullptr;
    }
    std::shared_ptr<std::vector<unsigned char>> data = sfallVfsData(path);
    if (data != nullptr && !sfallFileSystemOverride()) {
        return nullptr;
    }
    if (data != nullptr) {
        std::string normalized = normalizeGameAssetPath(path);
        bool logged = false;
        for (const std::string& name : served) {
            if (name == normalized) {
                logged = true;
                break;
            }
        }
        if (!logged) {
            served.push_back(normalized);
            debugPrint("sfall vfs: serving %s\n", path);
        }
    }
    return data;
}

bool sfallFileSystemSave(const char* path)
{
    std::vector<unsigned char> data = sfallVfsSerialize();
    if (data.empty()) {
        return false;
    }
    File* stream = fileOpen(path, "wb");
    if (stream == nullptr) {
        return false;
    }
    bool written = fileWrite(data.data(), 1, data.size(), stream) == data.size();
    return fileClose(stream) == 0 && written;
}

void sfallFileSystemLoad(const char* path)
{
    File* stream = fileOpen(path, "rb", FileLookup::PhysicalOnly);
    if (stream == nullptr) {
        return;
    }
    long size = xfileGetSize(stream);
    bool validSize = size >= 4 && static_cast<size_t>(size) <= kSfallVfsMaxSidecarSize;
    std::vector<unsigned char> data(validSize ? size : 0);
    bool read = validSize && fileRead(data.data(), 1, data.size(), stream) == data.size();

    if (fileClose(stream) != 0 || !read || !sfallVfsDeserialize(data.data(), data.size())) {
        debugPrint("LOADSAVE (SFALL): ** sfallfs.sav is damaged **\n");
        return;
    }
    if (!sfallVfsEmpty()) {
        artCacheFlush();
    }
}

} // namespace fallout
