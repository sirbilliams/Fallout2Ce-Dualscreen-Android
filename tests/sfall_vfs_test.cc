// sfall's virtual files (sfall_vfs.h): the fs_* opcodes' store.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sfall_vfs.h"

#define CHECK(condition)                                                  \
    do {                                                                  \
        if (!(condition)) {                                               \
            fprintf(stderr, "FAIL: line %d: %s\n", __LINE__, #condition); \
            exit(EXIT_FAILURE);                                           \
        }                                                                 \
    } while (false)

using namespace fallout;

namespace {

void bigEndianValues()
{
    sfallVfsReset();
    int id = sfallVfsCreate("art\\test.frm", 8);
    CHECK(id == 0);
    sfallVfsWriteShort(id, 0x1234);
    sfallVfsWriteInt(id, 0x0A0B0C0D);
    auto data = sfallVfsData("ART\\TEST.FRM");
    CHECK(data != nullptr);
    CHECK((*data)[0] == 0x12 && (*data)[1] == 0x34);
    CHECK((*data)[2] == 0x0A && (*data)[5] == 0x0D);
    CHECK(sfallVfsPos(id) == 6);

    sfallVfsSeek(id, 0);
    CHECK(sfallVfsReadShort(id) == 0x1234);
    CHECK(sfallVfsReadInt(id) == 0x0A0B0C0D);
    CHECK(sfallVfsReadByte(id) == 0);
}

void endOfFile()
{
    sfallVfsReset();
    int id = sfallVfsCreate("a", 3);
    sfallVfsSeek(id, 2);
    CHECK(sfallVfsReadShort(id) == 0); // needs 2, has 1
    CHECK(sfallVfsPos(id) == 2);
    sfallVfsWriteInt(id, 7); // no room: nothing written
    CHECK(sfallVfsPos(id) == 2);
    sfallVfsSeek(id, 9); // past the end: ignored
    CHECK(sfallVfsPos(id) == 2);
    sfallVfsSeek(id, 3); // the end itself is fine
    CHECK(sfallVfsPos(id) == 3);
}

void strings()
{
    sfallVfsReset();
    int id = sfallVfsCreate("s", 8);
    sfallVfsWriteString(id, "abc", true);
    CHECK(sfallVfsPos(id) == 4);
    sfallVfsWriteString(id, "de", false);
    CHECK(sfallVfsPos(id) == 6);
    auto data = sfallVfsData("s");
    CHECK(memcmp(data->data(), "abc\0de", 6) == 0);
    sfallVfsWriteString(id, "xyz", true); // 4 bytes, 2 left: nothing
    CHECK(sfallVfsPos(id) == 6);
}

void resize()
{
    sfallVfsReset();
    int id = sfallVfsCreate("r", 4);
    sfallVfsWriteInt(id, 0x01020304);
    sfallVfsResize(id, 6);
    CHECK(sfallVfsSize(id) == 6);
    CHECK(sfallVfsPos(id) == 0);
    CHECK(sfallVfsReadInt(id) == 0x01020304);
    sfallVfsResize(id, 2);
    CHECK(sfallVfsSize(id) == 2);
    CHECK(sfallVfsReadShort(id) == 0x0102);
    CHECK(sfallVfsCreate("big", kSfallVfsMaxSize + 1) == -1);
}

void idsAndNames()
{
    sfallVfsReset();
    int a = sfallVfsCreate("a", 1);
    int b = sfallVfsCreate("b", 1);
    CHECK(a == 0 && b == 1);
    sfallVfsDelete(a);
    CHECK(sfallVfsFind("a") == -1);
    CHECK(sfallVfsSize(a) == 0);
    int c = sfallVfsCreate("c", 1);
    CHECK(c == a); // the free slot is reused

    const unsigned char bytes[] = { 1, 2, 3 };
    int copy = sfallVfsAdd("Art\\X.frm", bytes, 3);
    CHECK(sfallVfsFind("art\\x.FRM") == copy);
    const unsigned char other[] = { 9 };
    CHECK(sfallVfsAdd("art\\x.frm", other, 1) == copy); // existing: kept as is
    CHECK(sfallVfsSize(copy) == 3);

    // A bad id does nothing.
    sfallVfsWriteByte(42, 1);
    CHECK(sfallVfsReadByte(42) == 0);
    CHECK(sfallVfsData("nope") == nullptr);
}

void saveAndLoad()
{
    sfallVfsReset();
    int kept = sfallVfsCreate("kept", 3);
    sfallVfsWriteByte(kept, 7);
    sfallVfsWriteByte(kept, 8);
    sfallVfsResize(kept, -1); // marked for saving
    CHECK(sfallVfsSize(kept) == 3);
    int dropped = sfallVfsCreate("dropped", 2);
    (void)dropped;

    std::vector<unsigned char> saved = sfallVfsSerialize();
    // count 1, then length 3, name[128], wpos 2, 3 bytes.
    constexpr size_t nativeSize = 4 + 4 + 128 + 4 + 3;
    CHECK(saved.size() > nativeSize);
    CHECK(saved[0] == 1 && saved[4] == 3 && saved[4 + 4 + 128] == 2);

    sfallVfsReset();
    CHECK(sfallVfsFind("kept") == -1);
    CHECK(sfallVfsDeserialize(saved.data(), saved.size()));
    int id = sfallVfsFind("kept");
    CHECK(id != -1);
    CHECK(sfallVfsPos(id) == 2);
    sfallVfsSeek(id, 0);
    CHECK(sfallVfsReadByte(id) == 7);
    CHECK(sfallVfsFind("dropped") == -1);
    // Loaded files stay saved.
    CHECK(sfallVfsSerialize().size() == saved.size());

    CHECK(!sfallVfsDeserialize(saved.data(), 10)); // cut short

    // Native sfall stops at the end of the payload. Loading that prefix
    // leaves its source unknown until an old script repeats fs_copy.
    sfallVfsReset();
    CHECK(sfallVfsDeserialize(saved.data(), nativeSize));
    id = sfallVfsFind("kept");
    CHECK(sfallVfsRestoreSource(id, "art/source.frm"));
    CHECK(!sfallVfsRestoreSource(id, "art/other.frm"));
    CHECK(sfallVfsPos(id) == 2);
    CHECK(strcmp(sfallVfsSource(id), "art\\source.frm") == 0);
}

void aliasesFollowSavedFiles()
{
    sfallVfsReset();
    sfallVfsCreate("temporary", 0);
    int plain = sfallVfsCreate("plain", 0);
    int alias = sfallVfsAdd("copy", nullptr, 0, "original");
    sfallVfsResize(plain, -1);
    sfallVfsResize(alias, -1);
    auto data = sfallVfsSerialize();
    sfallVfsReset();
    CHECK(sfallVfsDeserialize(data.data(), data.size()));
    CHECK(sfallVfsSource(sfallVfsFind("plain")) == nullptr);
    CHECK(!sfallVfsRestoreSource(sfallVfsFind("plain"), "wrong"));
    alias = sfallVfsFind("copy");
    CHECK(strcmp(sfallVfsSource(alias), "original") == 0);
    CHECK(!sfallVfsDelete(0x7fffffff));
    CHECK(sfallVfsDelete(alias));
    CHECK(sfallVfsCreate("reused", 1) == alias);
    CHECK(sfallVfsSource(alias) == nullptr);
}

void damagedSaveAddsNothing()
{
    sfallVfsReset();
    int a = sfallVfsCreate("a", 1);
    sfallVfsResize(a, -1);
    int b = sfallVfsCreate("b", 2);
    sfallVfsResize(b, -1);
    std::vector<unsigned char> saved = sfallVfsSerialize();
    sfallVfsReset();
    int existing = sfallVfsCreate("existing", 1);
    sfallVfsWriteByte(existing, 42);
    CHECK(!sfallVfsDeserialize(saved.data(), saved.size() - 1));
    CHECK(sfallVfsFind("a") == -1);
    CHECK(sfallVfsFind("existing") == existing && sfallVfsPos(existing) == 1);

    auto badCount = saved;
    badCount[3] = 0xFF;
    CHECK(!sfallVfsDeserialize(badCount.data(), badCount.size()));
    auto badPosition = saved;
    badPosition[4 + 4 + 128] = 2;
    CHECK(!sfallVfsDeserialize(badPosition.data(), badPosition.size()));
    auto badName = saved;
    memcpy(badName.data() + 8, "..\\a", 5);
    CHECK(!sfallVfsDeserialize(badName.data(), badName.size()));
    CHECK(sfallVfsFind("a") == -1);
    CHECK(sfallVfsFind("existing") == existing);
}

void slashesAndEmptiness()
{
    sfallVfsReset();
    CHECK(sfallVfsEmpty());
    int id = sfallVfsCreate("art/critters/x.frm", 1);
    CHECK(!sfallVfsEmpty());
    CHECK(sfallVfsFind("ART\\CRITTERS\\X.FRM") == id);
    CHECK(sfallVfsData("art\\critters/x.frm") != nullptr);
    sfallVfsDelete(id);
    CHECK(sfallVfsEmpty());
}

void aliasPaths()
{
    sfallVfsReset();
    int id = sfallVfsAdd("art//./copy.frm", nullptr, 0, "ART//./tiles/source.frm");
    CHECK(id == sfallVfsFind("ART\\copy.frm"));
    CHECK(strcmp(sfallVfsSource(id), "art\\tiles\\source.frm") == 0);
    for (const char* path : { "../outside", "art/../outside", "C:/outside", "/outside", "\\\\host\\share", "art/.. /outside" }) {
        CHECK(sfallVfsCreate(path, 0) == -1);
        CHECK(sfallVfsAdd("alias", nullptr, 0, path) == -1);
    }
    sfallVfsResize(id, -1);
    auto data = sfallVfsSerialize();
    constexpr size_t sourceOffset = 4 + 4 + 128 + 4 + 5 + 4;
    memcpy(data.data() + sourceOffset, "../", 3);
    CHECK(!sfallVfsDeserialize(data.data(), data.size()));
    CHECK(strcmp(sfallVfsSource(id), "art\\tiles\\source.frm") == 0);
}

} // namespace

int main()
{
    bigEndianValues();
    endOfFile();
    strings();
    resize();
    idsAndNames();
    saveAndLoad();
    aliasesFollowSavedFiles();
    damagedSaveAddsNothing();
    slashesAndEmptiness();
    aliasPaths();
    printf("sfall_vfs_test: ok\n");
    return EXIT_SUCCESS;
}
