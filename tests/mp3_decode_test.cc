// Decoding the mp3 files sfall's AllowDShowSound plays in place of an ACM
// (mp3_decode.h).

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

#include "mp3_decode.h"

#define CHECK(condition)                                                  \
    do {                                                                  \
        if (!(condition)) {                                               \
            fprintf(stderr, "FAIL: line %d: %s\n", __LINE__, #condition); \
            exit(EXIT_FAILURE);                                           \
        }                                                                 \
    } while (false)

using namespace fallout;

namespace {

std::vector<unsigned char> readFixture(const char* name)
{
    std::string path = std::string(MP3_FIXTURE_DIR) + "/" + name;
    FILE* stream = fopen(path.c_str(), "rb");
    CHECK(stream != nullptr);
    std::vector<unsigned char> data;
    unsigned char buffer[4096];
    size_t read;
    while ((read = fread(buffer, 1, sizeof(buffer), stream)) > 0) {
        data.insert(data.end(), buffer, buffer + read);
    }
    fclose(stream);
    return data;
}

void* allocate(size_t size)
{
    return malloc(size);
}

void release(void* ptr)
{
    free(ptr);
}

// A 440 Hz tone: louder than silence, and in the middle of the clip (away
// from the encoder's padding) it crosses zero 880 times a second.
void checkTone(const Mp3DecodedAudio& audio)
{
    int peak = 0;
    int crossings = 0;
    size_t first = audio.frameCount / 4;
    size_t last = audio.frameCount * 3 / 4;
    for (size_t frame = first; frame < last; frame++) {
        short sample = audio.samples[frame * audio.channels];
        if (abs(sample) > peak) {
            peak = abs(sample);
        }
        if (frame > first && (audio.samples[(frame - 1) * audio.channels] < 0) != (sample < 0)) {
            crossings++;
        }
    }
    CHECK(peak > 1000);
    double seconds = static_cast<double>(last - first) / audio.sampleRate;
    double perSecond = crossings / seconds;
    CHECK(perSecond > 860 && perSecond < 900);
}

} // namespace

int main()
{
    // Half a second of stereo at 22050 Hz (an encoder pads a frame or two).
    std::vector<unsigned char> stereo = readFixture("tone_stereo_22050.mp3");
    Mp3DecodedAudio audio;
    CHECK(mp3DecodeMemory(stereo.data(), stereo.size(), allocate, release, &audio));
    CHECK(audio.channels == 2);
    CHECK(audio.sampleRate == 22050);
    CHECK(audio.frameCount >= 11025 && audio.frameCount < 11025 + 2 * 1152 + 1105);
    checkTone(audio);
    free(audio.samples);

    // Mono at 44100 Hz.
    std::vector<unsigned char> mono = readFixture("tone_mono_44100.mp3");
    CHECK(mp3DecodeMemory(mono.data(), mono.size(), allocate, release, &audio));
    CHECK(audio.channels == 1);
    CHECK(audio.sampleRate == 44100);
    CHECK(audio.frameCount >= 22050 && audio.frameCount < 22050 + 2 * 1152 + 1105);
    checkTone(audio);
    free(audio.samples);

    // Not an mp3, or nothing at all: no audio, nothing allocated.
    const char text[] = "this is not an mp3 file, just some text in one";
    audio.samples = reinterpret_cast<short*>(1);
    CHECK(!mp3DecodeMemory(reinterpret_cast<const unsigned char*>(text), sizeof(text), allocate, release, &audio));
    CHECK(audio.samples == nullptr);
    CHECK(!mp3DecodeMemory(nullptr, 0, allocate, release, &audio));
    CHECK(audio.samples == nullptr);

    printf("mp3_decode_test: ok\n");
    return EXIT_SUCCESS;
}
