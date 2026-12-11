// The file sfall's AllowDShowSound plays in place of an ACM
// (sfall_sound_alternative.h), and sfall's SimplePatch value rule.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <set>
#include <string>

#include "sfall_simple_patch.h"
#include "sfall_sound_alternative.h"

#define CHECK(condition)                                                  \
    do {                                                                  \
        if (!(condition)) {                                               \
            fprintf(stderr, "FAIL: line %d: %s\n", __LINE__, #condition); \
            exit(EXIT_FAILURE);                                           \
        }                                                                 \
    } while (false)

using namespace fallout;

namespace {

// Loose files on disk, as the game would name them.
std::set<std::string> gFiles;

bool exists(const char* path)
{
    return gFiles.count(path) != 0;
}

std::string find(const char* acmPath, SfallSoundKind kind, int formats = SFALL_SOUND_FORMAT_ALL)
{
    char dest[260];
    if (!sfallSoundAlternative(acmPath, kind, "data", formats, exists, dest, sizeof(dest))) {
        return "";
    }
    return dest;
}

} // namespace

int main()
{
    // Music: next to the ACM, mp3 before wma before wav.
    gFiles = { "sound\\music\\01hub.wav" };
    CHECK(find("sound\\music\\01hub.ACM", SfallSoundKind::Music) == "sound\\music\\01hub.wav");
    gFiles.insert("sound\\music\\01hub.wma");
    CHECK(find("sound\\music\\01hub.ACM", SfallSoundKind::Music) == "sound\\music\\01hub.wma");
    gFiles.insert("sound\\music\\01hub.mp3");
    CHECK(find("sound\\music\\01hub.ACM", SfallSoundKind::Music) == "sound\\music\\01hub.mp3");

    // A format the game can't decode is passed over, as if it weren't there.
    CHECK(find("sound\\music\\01hub.ACM", SfallSoundKind::Music, SFALL_SOUND_FORMAT_WAV) == "sound\\music\\01hub.wav");

    // Nothing there: the ACM plays.
    gFiles.clear();
    CHECK(find("sound\\music\\01hub.ACM", SfallSoundKind::Music) == "");

    // Anything else: only a loose file in the patches folder counts, and the
    // game loads it by its path inside that folder.
    gFiles = { "sound\\speech\\narrator\\nar_1.wav" };
    CHECK(find("sound\\speech\\narrator\\nar_1.ACM", SfallSoundKind::Other) == "");
    gFiles = { "data\\sound\\speech\\narrator\\nar_1.wav" };
    CHECK(find("sound\\speech\\narrator\\nar_1.ACM", SfallSoundKind::Other) == "sound\\speech\\narrator\\nar_1.wav");

    // Lowercase extension too.
    gFiles = { "sound\\music\\05raider.wav" };
    CHECK(find("sound\\music\\05raider.acm", SfallSoundKind::Music) == "sound\\music\\05raider.wav");

    // Too short to have an extension, or too long for the buffer.
    CHECK(find("a", SfallSoundKind::Music) == "");
    char small[8];
    gFiles = { "sound\\music\\05raider.wav" };
    CHECK(!sfallSoundAlternative("sound\\music\\05raider.acm", SfallSoundKind::Music, "data", SFALL_SOUND_FORMAT_ALL, exists, small, sizeof(small)));

    // Which formats the file names.
    CHECK(sfallSoundFormatOf("a\\b.MP3") == SFALL_SOUND_FORMAT_MP3);
    CHECK(sfallSoundFormatOf("a\\b.wma") == SFALL_SOUND_FORMAT_WMA);
    CHECK(sfallSoundFormatOf("a\\b.wav") == SFALL_SOUND_FORMAT_WAV);
    CHECK(sfallSoundFormatOf("a\\b.acm") == 0);

    // The game decodes mp3 and wav (audio.cc), not wma.
    CHECK((SFALL_SOUND_FORMAT_PLAYABLE & SFALL_SOUND_FORMAT_MP3) != 0);
    CHECK((SFALL_SOUND_FORMAT_PLAYABLE & SFALL_SOUND_FORMAT_WAV) != 0);
    CHECK((SFALL_SOUND_FORMAT_PLAYABLE & SFALL_SOUND_FORMAT_WMA) == 0);

    // SimplePatch: a value other than the default is held in [min, max]; the
    // setting is a DWORD, so a negative one is above max.
    CHECK(sfallSimplePatchValue(166, 166, 0, 1000) == 166);
    CHECK(sfallSimplePatchValue(0, 166, 0, 1000) == 0);
    CHECK(sfallSimplePatchValue(400, 166, 0, 1000) == 400);
    CHECK(sfallSimplePatchValue(5000, 166, 0, 1000) == 1000);
    CHECK(sfallSimplePatchValue(-5, 166, 0, 1000) == 1000);

    printf("sfall_sound_alternative_test: ok\n");
    return EXIT_SUCCESS;
}
