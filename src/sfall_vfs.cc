#include "sfall_vfs.h"

#include <string.h>

#include <algorithm>
#include <string>

#include "game_asset_path.h"

namespace fallout {

namespace {

    // The name field of a file in sfallfs.sav.
    constexpr size_t kSavedNameSize = 128;
    // Native sfall stops after the counted files. Keep their on-disk layout
    // and append CE's alias metadata in the same record order.
    constexpr unsigned char kAliasHeader[] = { 'C', 'E', 'A', 'L', 1 };
    constexpr unsigned int kUnknownSource = 0xFFFFFFFF;

    struct VirtualFile {
        // Shared with the game's open streams (later writes show through);
        // nullptr - a free slot.
        std::shared_ptr<std::vector<unsigned char>> data;
        std::string name;
        std::string source;
        bool sourceKnown = true;
        int pos = 0;
        bool saved = false;
    };

    std::vector<VirtualFile> gFiles;

    VirtualFile* fileOf(int id)
    {
        if (id < 0 || id >= static_cast<int>(gFiles.size()) || gFiles[id].data == nullptr) {
            return nullptr;
        }
        return &gFiles[id];
    }

    std::string fileName(const char* name)
    {
        std::string result = normalizeGameAssetPath(name != nullptr ? name : "");
        return result.size() < kSavedNameSize ? result : std::string();
    }

    int takeSlot(std::vector<VirtualFile>& files, size_t& next)
    {
        while (next < files.size() && files[next].data != nullptr) {
            next++;
        }
        if (next == files.size()) {
            files.emplace_back();
        }
        return static_cast<int>(next++);
    }

    // [count] bytes from the position, most significant first.
    bool readBigEndian(int id, int count, int* value)
    {
        VirtualFile* file = fileOf(id);
        if (file == nullptr || file->pos + count > static_cast<int>(file->data->size())) {
            return false;
        }
        unsigned int result = 0;
        for (int index = 0; index < count; index++) {
            result = (result << 8) | (*file->data)[file->pos++];
        }
        *value = static_cast<int>(result);
        return true;
    }

    void writeBigEndian(int id, int count, unsigned int value)
    {
        VirtualFile* file = fileOf(id);
        if (file == nullptr || file->pos + count > static_cast<int>(file->data->size())) {
            return;
        }
        for (int index = count - 1; index >= 0; index--) {
            (*file->data)[file->pos++] = static_cast<unsigned char>(value >> (index * 8));
        }
    }

    void putLittleEndian(std::vector<unsigned char>& out, unsigned int value)
    {
        for (int index = 0; index < 4; index++) {
            out.push_back(static_cast<unsigned char>(value >> (index * 8)));
        }
    }

    bool getLittleEndian(const unsigned char* data, size_t size, size_t* offset, unsigned int* value)
    {
        if (size - *offset < 4) {
            return false;
        }
        *value = 0;
        for (int index = 3; index >= 0; index--) {
            *value = (*value << 8) | data[*offset + index];
        }
        *offset += 4;
        return true;
    }

} // namespace

int sfallVfsCreate(const char* name, int size)
{
    std::string normalized = fileName(name);
    if (normalized.empty() || size < 0 || size > kSfallVfsMaxSize) {
        return -1;
    }
    size_t next = 0;
    int id = takeSlot(gFiles, next);
    VirtualFile& file = gFiles[id];
    file.data = std::make_shared<std::vector<unsigned char>>(size, 0);
    file.name = std::move(normalized);
    file.pos = 0;
    file.saved = false;
    return id;
}

int sfallVfsAdd(const char* name, const unsigned char* data, int size, const char* source)
{
    std::string normalizedSource;
    if (source != nullptr) {
        normalizedSource = normalizeGameAssetPath(source);
        if (normalizedSource.empty()) {
            return -1;
        }
    }
    if (size > 0 && data == nullptr) {
        return -1;
    }
    int existing = sfallVfsFind(name);
    if (existing != -1) {
        return existing;
    }
    int id = sfallVfsCreate(name, size);
    if (id != -1 && size > 0) {
        memcpy(gFiles[id].data->data(), data, size);
    }
    if (id != -1 && source != nullptr) {
        gFiles[id].source = std::move(normalizedSource);
    }
    return id;
}

int sfallVfsFind(const char* name)
{
    std::string normalized = fileName(name);
    if (normalized.empty()) {
        return -1;
    }
    for (size_t index = 0; index < gFiles.size(); index++) {
        if (gFiles[index].data != nullptr && gFiles[index].name == normalized) {
            return static_cast<int>(index);
        }
    }
    return -1;
}

const char* sfallVfsSource(int id)
{
    VirtualFile* file = fileOf(id);
    return file != nullptr && !file->source.empty() ? file->source.c_str() : nullptr;
}

bool sfallVfsRestoreSource(int id, const char* source)
{
    VirtualFile* file = fileOf(id);
    if (file == nullptr || file->sourceKnown) {
        return false;
    }
    std::string normalized = normalizeGameAssetPath(source != nullptr ? source : "");
    if (normalized.empty()) {
        return false;
    }
    file->source = std::move(normalized);
    file->sourceKnown = true;
    return true;
}

bool sfallVfsDelete(int id)
{
    VirtualFile* file = fileOf(id);
    if (file == nullptr) {
        return false;
    }
    *file = VirtualFile();
    return true;
}

void sfallVfsReset()
{
    gFiles.clear();
}

bool sfallVfsEmpty()
{
    for (const VirtualFile& file : gFiles) {
        if (file.data != nullptr) {
            return false;
        }
    }
    return true;
}

int sfallVfsSize(int id)
{
    VirtualFile* file = fileOf(id);
    return file != nullptr ? static_cast<int>(file->data->size()) : 0;
}

int sfallVfsPos(int id)
{
    VirtualFile* file = fileOf(id);
    return file != nullptr ? file->pos : 0;
}

void sfallVfsSeek(int id, int pos)
{
    VirtualFile* file = fileOf(id);
    if (file != nullptr && pos >= 0 && pos <= static_cast<int>(file->data->size())) {
        file->pos = pos;
    }
}

void sfallVfsResize(int id, int size)
{
    VirtualFile* file = fileOf(id);
    if (file == nullptr) {
        return;
    }
    if (size == -1) {
        file->saved = true;
        return;
    }
    if (size < 0 || size > kSfallVfsMaxSize) {
        return;
    }
    // A new buffer: streams the game has open keep the old bytes.
    auto data = std::make_shared<std::vector<unsigned char>>(*file->data);
    data->resize(size, 0);
    file->data = data;
    file->pos = 0;
}

void sfallVfsWriteByte(int id, int value)
{
    writeBigEndian(id, 1, static_cast<unsigned int>(value));
}

void sfallVfsWriteShort(int id, int value)
{
    writeBigEndian(id, 2, static_cast<unsigned int>(value));
}

void sfallVfsWriteInt(int id, int value)
{
    writeBigEndian(id, 4, static_cast<unsigned int>(value));
}

void sfallVfsWriteString(int id, const char* text, bool terminator)
{
    VirtualFile* file = fileOf(id);
    if (file == nullptr || text == nullptr) {
        return;
    }
    int length = static_cast<int>(strlen(text)) + (terminator ? 1 : 0);
    if (file->pos + length > static_cast<int>(file->data->size())) {
        return;
    }
    memcpy(file->data->data() + file->pos, text, length);
    file->pos += length;
}

int sfallVfsReadByte(int id)
{
    int value;
    return readBigEndian(id, 1, &value) ? value : 0;
}

int sfallVfsReadShort(int id)
{
    int value;
    // A signed short, as sfall returns it.
    return readBigEndian(id, 2, &value) ? static_cast<short>(value) : 0;
}

int sfallVfsReadInt(int id)
{
    int value;
    return readBigEndian(id, 4, &value) ? value : 0;
}

std::shared_ptr<std::vector<unsigned char>> sfallVfsData(const char* name)
{
    int id = sfallVfsFind(name);
    return id != -1 ? gFiles[id].data : nullptr;
}

std::vector<unsigned char> sfallVfsSerialize()
{
    std::vector<unsigned char> out;
    unsigned int count = 0;
    size_t payload = 0;
    for (const VirtualFile& file : gFiles) {
        if (file.data != nullptr && file.saved) {
            payload += file.data->size();
            if (++count > kSfallVfsMaxRecords || payload > kSfallVfsMaxPayload) {
                return {};
            }
        }
    }
    putLittleEndian(out, count);
    for (const VirtualFile& file : gFiles) {
        if (file.data == nullptr || !file.saved) {
            continue;
        }
        putLittleEndian(out, static_cast<unsigned int>(file.data->size()));
        char name[kSavedNameSize] = { 0 };
        memcpy(name, file.name.c_str(), std::min(file.name.size(), kSavedNameSize - 1));
        out.insert(out.end(), name, name + kSavedNameSize);
        putLittleEndian(out, static_cast<unsigned int>(file.pos));
        out.insert(out.end(), file.data->begin(), file.data->end());
    }
    if (count != 0) {
        out.insert(out.end(), kAliasHeader, kAliasHeader + sizeof(kAliasHeader));
        for (const VirtualFile& file : gFiles) {
            if (file.data != nullptr && file.saved) {
                putLittleEndian(out, file.sourceKnown ? static_cast<unsigned int>(file.source.size()) : kUnknownSource);
                out.insert(out.end(), file.source.begin(), file.source.end());
            }
        }
    }
    return out;
}

bool sfallVfsDeserialize(const unsigned char* data, size_t size)
{
    struct Loaded {
        std::string name;
        std::string source;
        bool sourceKnown = false;
        size_t offset;
        unsigned int length;
        unsigned int pos;
    };
    constexpr size_t kRecordHeaderSize = kSavedNameSize + 8;
    if (data == nullptr || size > kSfallVfsMaxSidecarSize) {
        return false;
    }
    size_t offset = 0;
    unsigned int count;
    if (!getLittleEndian(data, size, &offset, &count)
        || count > kSfallVfsMaxRecords || count > (size - offset) / kRecordHeaderSize) {
        return false;
    }

    std::vector<Loaded> loaded;
    loaded.reserve(count);
    size_t payload = 0;
    for (unsigned int index = 0; index < count; index++) {
        Loaded file;
        if (size - offset < kRecordHeaderSize
            || !getLittleEndian(data, size, &offset, &file.length)
            || file.length > kSfallVfsMaxSize || file.length > kSfallVfsMaxPayload - payload) {
            return false;
        }
        payload += file.length;

        const char* name = reinterpret_cast<const char*>(data + offset);
        std::string rawName(name, strnlen(name, kSavedNameSize));
        file.name = fileName(rawName.c_str());
        offset += kSavedNameSize;
        if (file.name.empty() || !getLittleEndian(data, size, &offset, &file.pos)
            || file.pos > file.length || file.length > size - offset) {
            return false;
        }
        file.offset = offset;
        offset += file.length;
        loaded.push_back(std::move(file));
    }

    if (offset < size) {
        if (size - offset < sizeof(kAliasHeader) || memcmp(data + offset, kAliasHeader, sizeof(kAliasHeader)) != 0) {
            return false;
        }
        offset += sizeof(kAliasHeader);
        for (Loaded& file : loaded) {
            unsigned int length;
            if (!getLittleEndian(data, size, &offset, &length)) {
                return false;
            }
            if (length == kUnknownSource) {
                continue;
            }
            if (length > size - offset) {
                return false;
            }
            if (length != 0) {
                std::string_view source(reinterpret_cast<const char*>(data + offset), length);
                file.source = normalizeGameAssetPath(source);
                if (file.source.empty()) {
                    return false;
                }
            }
            file.sourceKnown = true;
            offset += length;
        }
        if (offset != size) {
            return false;
        }
    }

    std::vector<VirtualFile> staged = gFiles;
    size_t next = 0;
    for (Loaded& file : loaded) {
        VirtualFile& entry = staged[takeSlot(staged, next)];
        const unsigned char* bytes = data + file.offset;
        entry.data = std::make_shared<std::vector<unsigned char>>(bytes, bytes + file.length);
        entry.name = std::move(file.name);
        entry.pos = static_cast<int>(file.pos);
        entry.saved = true;
        entry.source = std::move(file.source);
        entry.sourceKnown = file.sourceKnown;
    }
    gFiles.swap(staged);
    return true;
}

} // namespace fallout
