#ifndef FALLOUT_MP3_DECODE_H_
#define FALLOUT_MP3_DECODE_H_

#include <stddef.h>

namespace fallout {

// 16-bit PCM decoded from an mp3, frames interleaved by channel.
struct Mp3DecodedAudio {
    short* samples;
    size_t frameCount;
    int channels;
    int sampleRate;
};

// Decodes a whole mp3 held in memory (dr_mp3). [allocate] provides the
// sample buffer, which the caller owns; [release] frees it if decoding
// fails after it was allocated. False, with [samples] null, when the
// data isn't a 1 or 2 channel mp3 or is too long to fit an int in bytes.
bool mp3DecodeMemory(const unsigned char* data, size_t size, void* (*allocate)(size_t size), void (*release)(void* ptr), Mp3DecodedAudio* out);

} // namespace fallout

#endif /* FALLOUT_MP3_DECODE_H_ */
