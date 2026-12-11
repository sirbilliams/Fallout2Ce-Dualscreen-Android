#include "sfall_sound_alternative.h"

#include <stdio.h>
#include <string.h>

namespace fallout {

namespace {

    // sfall's search order (Sound.cpp SoundExtensions).
    struct Extension {
        const char* name;
        int format;
    };

    const Extension kExtensions[] = {
        { "mp3", SFALL_SOUND_FORMAT_MP3 },
        { "wma", SFALL_SOUND_FORMAT_WMA },
        { "wav", SFALL_SOUND_FORMAT_WAV },
    };

    bool sameLetters(const char* a, const char* b)
    {
        for (; *a != '\0' && *b != '\0'; a++, b++) {
            char ca = *a >= 'A' && *a <= 'Z' ? *a - 'A' + 'a' : *a;
            char cb = *b >= 'A' && *b <= 'Z' ? *b - 'A' + 'a' : *b;
            if (ca != cb) {
                return false;
            }
        }
        return *a == *b;
    }

} // namespace

int sfallSoundFormatOf(const char* path)
{
    const char* dot = strrchr(path, '.');
    if (dot == nullptr) {
        return 0;
    }

    for (const Extension& extension : kExtensions) {
        if (sameLetters(dot + 1, extension.name)) {
            return extension.format;
        }
    }
    return 0;
}

bool sfallSoundAlternative(const char* acmPath, SfallSoundKind kind, const char* patchesPath, int formats, bool (*exists)(const char* path), char* dest, size_t destSize)
{
    // sfall replaces the last three characters, the ACM's extension.
    size_t length = strlen(acmPath);
    if (length <= 4 || length + 1 > destSize) {
        return false;
    }

    size_t stem = length - 3;
    for (const Extension& extension : kExtensions) {
        if ((formats & extension.format) == 0) {
            continue;
        }

        snprintf(dest, destSize, "%.*s%s", static_cast<int>(stem), acmPath, extension.name);

        bool found;
        if (kind == SfallSoundKind::Music) {
            found = exists(dest);
        } else {
            char looseFile[1024];
            size_t patchesLength = strlen(patchesPath);
            bool separator = patchesLength == 0 || patchesPath[patchesLength - 1] == '\\' || patchesPath[patchesLength - 1] == '/';
            if (snprintf(looseFile, sizeof(looseFile), "%s%s%s", patchesPath, separator ? "" : "\\", dest) >= static_cast<int>(sizeof(looseFile))) {
                return false;
            }
            found = exists(looseFile);
        }

        if (found) {
            return true;
        }
    }

    return false;
}

} // namespace fallout
