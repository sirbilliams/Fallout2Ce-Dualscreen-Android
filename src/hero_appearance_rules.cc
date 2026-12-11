#include "hero_appearance_rules.h"

#include <stdio.h>

namespace fallout {

namespace {

    constexpr int kObjectTypeMask = 0x0F000000;
    constexpr int kCritterType = 0x01000000;
    constexpr int kIndexMask = 0x00000FFF;

    // As sfall: up to 99 races and styles.
    constexpr int kMaxLooks = 100;

} // namespace

std::string heroAppearancePath(bool female, int race, int style, bool dat)
{
    char path[64];
    snprintf(path, sizeof(path), "appearance\\h%cR%02dS%02d%s", female ? 'f' : 'm', race, style, dat ? ".dat" : "");
    return path;
}

bool heroIsHeroIndex(int index, int count)
{
    return count > 0 && index >= count && index < count * 2;
}

int heroFidUp(int fid, int count)
{
    if (count <= 0 || (fid & kObjectTypeMask) != kCritterType) {
        return fid;
    }
    int index = fid & kIndexMask;
    if (index >= count) {
        return fid;
    }
    return (fid & ~kIndexMask) | (index + count);
}

int heroFidDown(int fid, int count)
{
    if (count <= 0 || (fid & kObjectTypeMask) != kCritterType) {
        return fid;
    }
    int index = fid & kIndexMask;
    if (!heroIsHeroIndex(index, count)) {
        return fid;
    }
    return (fid & ~kIndexMask) | (index - count);
}

std::vector<std::pair<int, int>> heroAppearanceLooks(bool female, const std::function<bool(const std::string& path)>& exists)
{
    auto has = [&](int race, int style) {
        return exists(heroAppearancePath(female, race, style, false)) || exists(heroAppearancePath(female, race, style, true));
    };

    std::vector<std::pair<int, int>> looks;
    for (int race = 0; race < kMaxLooks; race++) {
        if (race != 0 && !has(race, 0)) {
            break;
        }
        looks.emplace_back(race, 0);
        for (int style = 1; style < kMaxLooks && has(race, style); style++) {
            looks.emplace_back(race, style);
        }
    }
    return looks;
}

} // namespace fallout
