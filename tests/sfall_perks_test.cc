// sfall's fake perks and traits (sfall_perks.h): set_fake_perk,
// set_fake_trait, has_fake_* and their records in sfallgv.sav.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

#include "sfall_perks.h"

#define CHECK(condition)                                                  \
    do {                                                                  \
        if (!(condition)) {                                               \
            fprintf(stderr, "FAIL: line %d: %s\n", __LINE__, #condition); \
            exit(EXIT_FAILURE);                                           \
        }                                                                 \
    } while (false)

using namespace fallout;

namespace {

void perks()
{
    sfallPerksReset();
    sfallSetFakePerk("Toaster", 1, 154, "Slots fixed.");
    CHECK(sfallHasFakePerk("Toaster") == 1);
    CHECK(sfallHasFakePerk("toaster") == 0); // exact, as sfall's strcmp
    CHECK(sfallFakePerks().size() == 1);
    CHECK(sfallFakePerks()[0].image == 154);

    sfallSetFakePerk("Toaster", 250, 7, "Changed.");
    CHECK(sfallFakePerks().size() == 1);
    CHECK(sfallHasFakePerk("Toaster") == 100); // at most 100
    CHECK(sfallFakePerks()[0].image == 7);
    CHECK(sfallFakePerks()[0].description == "Changed.");

    sfallSetFakePerk("Toaster", -1, 0, ""); // negative: ignored
    CHECK(sfallHasFakePerk("Toaster") == 100);
    sfallSetFakePerk("Toaster", 0, 0, ""); // 0 removes
    CHECK(sfallFakePerks().empty());
    CHECK(sfallHasFakePerk("") == 0);
}

void traits()
{
    sfallPerksReset();
    sfallSetFakeTrait("Night Person", 5, 3, "Sees well."); // active is 0 or 1
    CHECK(sfallHasFakeTrait("Night Person") == 1);
    CHECK(sfallFakeTraits()[0].level == 1);
    sfallSetFakeTrait("Night Person", 0, 3, "");
    CHECK(sfallHasFakeTrait("Night Person") == 0);
}

void longText()
{
    sfallPerksReset();
    std::string name(100, 'n');
    std::string desc(700, 'd');
    sfallSetFakePerk(name.c_str(), 1, 0, desc.c_str());
    CHECK(sfallFakePerks()[0].name.size() == 63);
    CHECK(sfallFakePerks()[0].description.size() == 511);
    CHECK(sfallHasFakePerk(name.substr(0, 63).c_str()) == 1);
}

void saveAndLoad()
{
    sfallPerksReset();
    sfallSetFakeTrait("Trait", 1, 2, "T");
    sfallSetFakePerk("Toaster", 1, 154, "Slots fixed.");
    sfallSetFakePerk("Second", 3, 9, "S");
    std::vector<unsigned char> saved = sfallPerksSerialize();
    // Three sections: count, then 1096-byte records.
    CHECK(saved.size() == 4 + 1096 + 4 + 2 * 1096 + 4);
    CHECK(saved[0] == 1 && saved[4 + 1096] == 2);
    // A record: level, image, name[64], ...
    const unsigned char* record = saved.data() + 4 + 1096 + 4;
    CHECK(record[0] == 1 && record[4] == 154);
    CHECK(memcmp(record + 8, "Toaster", 8) == 0);

    sfallPerksReset();
    CHECK(sfallFakePerks().empty());
    size_t consumed = 0;
    CHECK(sfallPerksDeserialize(saved.data(), saved.size(), &consumed));
    CHECK(consumed == saved.size());
    CHECK(sfallHasFakePerk("Toaster") == 1);
    CHECK(sfallHasFakePerk("Second") == 3);
    CHECK(sfallHasFakeTrait("Trait") == 1);
    CHECK(sfallFakePerks()[0].description == "Slots fixed.");

    // Cut short: nothing loaded.
    sfallPerksReset();
    CHECK(!sfallPerksDeserialize(saved.data(), saved.size() - 1, &consumed));
    CHECK(sfallFakePerks().empty() && sfallFakeTraits().empty());
}

void otherOwners()
{
    // Records sfall saved for party members (owner id) round-trip but aren't
    // the player's.
    sfallPerksReset();
    std::vector<unsigned char> data(4, 0);
    data[0] = 0; // no traits
    std::vector<unsigned char> record(1096, 0);
    record[0] = 2; // level
    memcpy(record.data() + 8, "Npc", 4);
    record[1090] = 0x2A; // ownerId 42 (after level, image, name, description, 506 reserved)
    data.push_back(1);
    data.push_back(0);
    data.push_back(0);
    data.push_back(0);
    data.insert(data.end(), record.begin(), record.end());
    data.insert(data.end(), 4, 0); // no selectable perks
    size_t consumed = 0;
    CHECK(sfallPerksDeserialize(data.data(), data.size(), &consumed));
    CHECK(sfallHasFakePerk("Npc") == 0);
    CHECK(sfallHasFakePerk("Npc", 42, false) == 2);
    CHECK(sfallHasFakePerk("Npc", 43, false) == 0);
    CHECK(sfallPerksSerialize() == data);

    data[8 + 1090] = 0; // player
    data[8 + 1094] = 155; // extra perk id, little-endian
    CHECK(sfallPerksDeserialize(data.data(), data.size(), &consumed));
    CHECK(sfallHasFakePerk(155) == 2);
    CHECK(sfallHasFakePerk("Npc", 42, false) == 0);
    CHECK(sfallHasFakePerk("Npc", 43, true) == 2);
    CHECK(sfallHasFakePerk(156) == 0);
    CHECK(sfallHasFakePerk(-1) == 0);
    CHECK(sfallHasFakePerk(0) == 0);
}

} // namespace

int main()
{
    perks();
    traits();
    longText();
    saveAndLoad();
    otherOwners();
    printf("sfall_perks_test: ok\n");
    return EXIT_SUCCESS;
}
