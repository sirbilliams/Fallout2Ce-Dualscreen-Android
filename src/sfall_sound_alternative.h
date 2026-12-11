#ifndef FALLOUT_SFALL_SOUND_ALTERNATIVE_H_
#define FALLOUT_SFALL_SOUND_ALTERNATIVE_H_

#include <stddef.h>

namespace fallout {

// sfall's ddraw.ini [Sound] AllowDShowSound: a sound with an .mp3, .wma or
// .wav file of the same name plays that file instead of its ACM (sfall
// Sound.cpp SearchAlternativeFormats).

enum SfallSoundFormat {
    SFALL_SOUND_FORMAT_MP3 = 0x01,
    SFALL_SOUND_FORMAT_WMA = 0x02,
    SFALL_SOUND_FORMAT_WAV = 0x04,
    SFALL_SOUND_FORMAT_ALL = 0x07,
    // The ones the game decodes (audio.cc). The scan names files in the
    // others.
    SFALL_SOUND_FORMAT_PLAYABLE = SFALL_SOUND_FORMAT_MP3 | SFALL_SOUND_FORMAT_WAV,
};

enum class SfallSoundKind {
    // Background music: looked up next to the ACM path the game built from
    // music_path1/music_path2.
    Music,
    // Speech, talking heads, the ending slides, sound effects: only a loose
    // file in the patches folder (master_patches) counts.
    Other,
};

// The format [path]'s extension names, 0 for any other.
int sfallSoundFormatOf(const char* path);

// For [acmPath], the sound the game is about to load, the file sfall plays
// in its place - the first of mp3, wma, wav that [exists] (a loose file, by
// its path from the game folder) - skipping formats not in [formats]. [dest]
// gets the path the game loads it by: [acmPath] with the new extension.
// False when there's none, so the ACM plays.
bool sfallSoundAlternative(const char* acmPath, SfallSoundKind kind, const char* patchesPath, int formats, bool (*exists)(const char* path), char* dest, size_t destSize);

} // namespace fallout

#endif /* FALLOUT_SFALL_SOUND_ALTERNATIVE_H_ */
