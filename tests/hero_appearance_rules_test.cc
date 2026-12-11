// sfall's Hero Appearance rules (hero_appearance_rules.h).

#include <stdio.h>
#include <stdlib.h>

#include <set>
#include <string>
#include <utility>
#include <vector>

#include "hero_appearance_rules.h"

#define CHECK(condition)                                                  \
    do {                                                                  \
        if (!(condition)) {                                               \
            fprintf(stderr, "FAIL: line %d: %s\n", __LINE__, #condition); \
            exit(EXIT_FAILURE);                                           \
        }                                                                 \
    } while (false)

using namespace fallout;

namespace {

void paths()
{
    CHECK(heroAppearancePath(false, 0, 1, false) == "appearance\\hmR00S01");
    CHECK(heroAppearancePath(true, 12, 3, true) == "appearance\\hfR12S03.dat");
}

void heroRange()
{
    // 151 critters: the player's art is 151 up.
    const int count = 151;
    const int critter = 0x01000000;
    int fid = critter | (2 << 16) | 0x0B; // walk animation, entry 11
    CHECK(heroFidUp(fid, count) == (critter | (2 << 16) | (0x0B + count)));
    CHECK(heroFidUp(heroFidUp(fid, count), count) == heroFidUp(fid, count)); // already up
    CHECK(heroFidDown(heroFidUp(fid, count), count) == fid);
    CHECK(heroFidDown(fid, count) == fid);
    // Not a critter: untouched. Off (count 0): untouched.
    CHECK(heroFidUp(0x05000010, count) == 0x05000010);
    CHECK(heroFidUp(fid, 0) == fid);
    CHECK(heroIsHeroIndex(11 + count, count) && !heroIsHeroIndex(11, count));
}

void looks()
{
    // RPU's files: male R00 S00..S02, R01 S00, R02 S00; female R00 S00..S03.
    std::set<std::string> files = {
        "appearance\\hmR00S00.dat",
        "appearance\\hmR00S01.dat",
        "appearance\\hmR00S02.dat",
        "appearance\\hmR01S00.dat",
        "appearance\\hmR02S00.dat",
        "appearance\\hfR00S00.dat",
        "appearance\\hfR00S01.dat",
        "appearance\\hfR00S02.dat",
        "appearance\\hfR00S03.dat",
    };
    auto exists = [&](const std::string& path) { return files.count(path) != 0; };

    std::vector<std::pair<int, int>> male = heroAppearanceLooks(false, exists);
    CHECK(male.size() == 5);
    CHECK(male[0] == std::make_pair(0, 0) && male[2] == std::make_pair(0, 2));
    CHECK(male[3] == std::make_pair(1, 0) && male[4] == std::make_pair(2, 0));

    std::vector<std::pair<int, int>> female = heroAppearanceLooks(true, exists);
    CHECK(female.size() == 4 && female[3] == std::make_pair(0, 3));

    // No files at all: the default look only.
    std::vector<std::pair<int, int>> none = heroAppearanceLooks(false, [](const std::string&) { return false; });
    CHECK(none.size() == 1 && none[0] == std::make_pair(0, 0));

    // A folder counts as a .dat does.
    files = { "appearance\\hmR00S01" };
    CHECK(heroAppearanceLooks(false, exists).size() == 2);
}

} // namespace

int main()
{
    paths();
    heroRange();
    looks();
    printf("hero_appearance_rules_test: ok\n");
    return EXIT_SUCCESS;
}
