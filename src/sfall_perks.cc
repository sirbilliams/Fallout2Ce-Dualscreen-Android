#include "sfall_perks.h"

#include <string.h>

#include <algorithm>

#include "perk_defs.h"

namespace fallout {

namespace {

    // sfall's FakePerk record (Perks.cpp, packed): level, image, name[64],
    // description[512], 506 reserved bytes, ownerId, id.
    constexpr size_t kNameSize = 64;
    constexpr size_t kDescriptionSize = 512;
    constexpr size_t kReservedSize = 506;
    constexpr size_t kRecordSize = 4 + 4 + kNameSize + kDescriptionSize + kReservedSize + 4 + 2;
    static_assert(kRecordSize == 1096, "sfall's FakePerk record");

    std::vector<SfallFakePerk> gTraits;
    std::vector<SfallFakePerk> gPerks;
    // Kept for saves (the fork has no set_selectable_perk).
    std::vector<SfallFakePerk> gSelectablePerks;

    std::string cut(const char* text, size_t size)
    {
        std::string result = text != nullptr ? text : "";
        if (result.size() > size - 1) {
            result.resize(size - 1);
        }
        return result;
    }

    // sfall's SetFakePerk / SetFakeTrait for the player (owner 0).
    void set(std::vector<SfallFakePerk>& list, const char* name, int level, int image, const char* description)
    {
        std::string key = cut(name, kNameSize);
        auto it = std::find_if(list.begin(), list.end(), [&](const SfallFakePerk& perk) {
            return perk.ownerId == 0 && perk.name == key;
        });
        if (level == 0) {
            if (it != list.end()) {
                list.erase(it);
            }
            return;
        }
        if (it == list.end()) {
            list.emplace_back();
            it = list.end() - 1;
            it->name = key;
        }
        it->level = level;
        it->image = image;
        it->description = cut(description, kDescriptionSize);
    }

    int find(const std::vector<SfallFakePerk>& list, const char* name, int objectId, bool player)
    {
        if (name == nullptr || name[0] == '\0') {
            return 0;
        }
        for (const SfallFakePerk& perk : list) {
            if (sfallFakeOwnedBy(perk, objectId, player) && perk.name == name) {
                return perk.level;
            }
        }
        return 0;
    }

    void putInt(std::vector<unsigned char>& out, unsigned int value, int bytes)
    {
        for (int index = 0; index < bytes; index++) {
            out.push_back(static_cast<unsigned char>(value >> (index * 8)));
        }
    }

    unsigned int getInt(const unsigned char* data, int bytes)
    {
        unsigned int value = 0;
        for (int index = bytes - 1; index >= 0; index--) {
            value = (value << 8) | data[index];
        }
        return value;
    }

    void putText(std::vector<unsigned char>& out, const std::string& text, size_t size)
    {
        size_t length = std::min(text.size(), size - 1);
        out.insert(out.end(), text.begin(), text.begin() + length);
        out.insert(out.end(), size - length, 0);
    }

    std::string getText(const unsigned char* data, size_t size)
    {
        const char* text = reinterpret_cast<const char*>(data);
        return std::string(text, strnlen(text, size));
    }

    void putSection(std::vector<unsigned char>& out, const std::vector<SfallFakePerk>& list)
    {
        putInt(out, static_cast<unsigned int>(list.size()), 4);
        for (const SfallFakePerk& perk : list) {
            putInt(out, static_cast<unsigned int>(perk.level), 4);
            putInt(out, static_cast<unsigned int>(perk.image), 4);
            putText(out, perk.name, kNameSize);
            putText(out, perk.description, kDescriptionSize);
            out.insert(out.end(), kReservedSize, 0);
            putInt(out, static_cast<unsigned int>(perk.ownerId), 4);
            putInt(out, static_cast<unsigned short>(perk.id), 2);
        }
    }

    bool getSection(const unsigned char* data, size_t size, size_t* offset, std::vector<SfallFakePerk>* list)
    {
        if (*offset + 4 > size) {
            return false;
        }
        unsigned int count = getInt(data + *offset, 4);
        *offset += 4;
        if (count > (size - *offset) / kRecordSize) {
            return false;
        }
        for (unsigned int index = 0; index < count; index++) {
            const unsigned char* record = data + *offset;
            SfallFakePerk perk;
            perk.level = static_cast<int>(getInt(record, 4));
            perk.image = static_cast<int>(getInt(record + 4, 4));
            perk.name = getText(record + 8, kNameSize);
            perk.description = getText(record + 8 + kNameSize, kDescriptionSize);
            size_t tail = 8 + kNameSize + kDescriptionSize + kReservedSize;
            perk.ownerId = static_cast<int>(getInt(record + tail, 4));
            perk.id = static_cast<short>(getInt(record + tail + 4, 2));
            list->push_back(perk);
            *offset += kRecordSize;
        }
        return true;
    }

} // namespace

void sfallPerksReset()
{
    gTraits.clear();
    gPerks.clear();
    gSelectablePerks.clear();
}

void sfallSetFakePerk(const char* name, int level, int image, const char* description)
{
    if (level < 0) {
        return;
    }
    set(gPerks, name, std::min(level, 100), image, description);
}

void sfallSetFakeTrait(const char* name, int active, int image, const char* description)
{
    if (active < 0) {
        return;
    }
    set(gTraits, name, std::min(active, 1), image, description);
}

int sfallHasFakePerk(const char* name, int objectId, bool player)
{
    return find(gPerks, name, objectId, player);
}

int sfallHasFakePerk(int extraPerkId, int playerId)
{
    if (extraPerkId >= PERK_COUNT) {
        for (const SfallFakePerk& perk : gPerks) {
            if (perk.id == extraPerkId && sfallFakeOwnedBy(perk, playerId, true)) {
                return perk.level;
            }
        }
    }
    return 0;
}

int sfallHasFakeTrait(const char* name, int objectId, bool player)
{
    return find(gTraits, name, objectId, player) != 0 ? 1 : 0;
}

const std::vector<SfallFakePerk>& sfallFakePerks()
{
    return gPerks;
}

const std::vector<SfallFakePerk>& sfallFakeTraits()
{
    return gTraits;
}

bool sfallFakeOwnedBy(const SfallFakePerk& perk, int objectId, bool player)
{
    return perk.ownerId == 0 ? player : perk.ownerId == objectId;
}

std::vector<unsigned char> sfallPerksSerialize()
{
    std::vector<unsigned char> out;
    putSection(out, gTraits);
    putSection(out, gPerks);
    putSection(out, gSelectablePerks);
    return out;
}

bool sfallPerksDeserialize(const unsigned char* data, size_t size, size_t* consumed)
{
    std::vector<SfallFakePerk> traits;
    std::vector<SfallFakePerk> perks;
    std::vector<SfallFakePerk> selectable;
    size_t offset = 0;
    if (!getSection(data, size, &offset, &traits)
        || !getSection(data, size, &offset, &perks)
        || !getSection(data, size, &offset, &selectable)) {
        return false;
    }
    gTraits = std::move(traits);
    gPerks = std::move(perks);
    gSelectablePerks = std::move(selectable);
    *consumed = offset;
    return true;
}

} // namespace fallout
