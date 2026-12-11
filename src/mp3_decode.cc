#include "mp3_decode.h"

#include <limits.h>

#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_STDIO
#include "dr_mp3.h"

namespace fallout {

bool mp3DecodeMemory(const unsigned char* data, size_t size, void* (*allocate)(size_t size), void (*release)(void* ptr), Mp3DecodedAudio* out)
{
    out->samples = nullptr;
    out->frameCount = 0;
    out->channels = 0;
    out->sampleRate = 0;

    if (data == nullptr || size == 0) {
        return false;
    }

    drmp3 mp3;
    if (!drmp3_init_memory(&mp3, data, size, nullptr)) {
        return false;
    }

    bool success = false;
    int channels = static_cast<int>(mp3.channels);
    drmp3_uint64 frameCount = drmp3_get_pcm_frame_count(&mp3);
    if (channels >= 1 && channels <= 2
        && frameCount > 0
        && frameCount <= static_cast<drmp3_uint64>(INT_MAX) / (sizeof(short) * channels)) {
        short* samples = static_cast<short*>(allocate(static_cast<size_t>(frameCount) * channels * sizeof(short)));
        if (samples != nullptr) {
            drmp3_uint64 framesRead = drmp3_read_pcm_frames_s16(&mp3, frameCount, samples);
            if (framesRead > 0) {
                out->samples = samples;
                out->frameCount = static_cast<size_t>(framesRead);
                out->channels = channels;
                out->sampleRate = static_cast<int>(mp3.sampleRate);
                success = true;
            } else {
                release(samples);
            }
        }
    }

    drmp3_uninit(&mp3);
    return success;
}

} // namespace fallout
