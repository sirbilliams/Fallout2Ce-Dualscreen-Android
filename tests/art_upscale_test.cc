// The game's art redrawn at twice its resolution: flat areas and straight
// edges stay exactly as they are (pixel for pixel doubled), steps of a
// diagonal edge are smoothed, and transparency never turns into a fringe.
#include "art_upscale.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

#define CHECK(condition)                                                    \
    do {                                                                    \
        if (!(condition)) {                                                 \
            std::fprintf(stderr, "FAIL at %d: %s\n", __LINE__, #condition); \
            std::abort();                                                   \
        }                                                                   \
    } while (false)

using fallout::artUpscale2x;
using fallout::artUpscaleFactor;

static const uint32_t kBlack = 0xFF000000;
static const uint32_t kWhite = 0xFFFFFFFF;

// Doubled with nearest neighbour: what any output must be where no
// diagonal edge runs.
static std::vector<uint32_t> nearest(const std::vector<uint32_t>& in, int w, int h)
{
    std::vector<uint32_t> out(static_cast<size_t>(w) * h * 4);
    for (int y = 0; y < h * 2; y++) {
        for (int x = 0; x < w * 2; x++) {
            out[static_cast<size_t>(y) * w * 2 + x] = in[static_cast<size_t>(y / 2) * w + x / 2];
        }
    }
    return out;
}

static bool pure(uint32_t c)
{
    return c == kBlack || c == kWhite;
}

int main()
{
    // One pixel: itself, four times.
    {
        uint32_t one = 0xFF336699;
        std::vector<uint32_t> out = artUpscale2x(&one, 1, 1);
        CHECK(out.size() == 4);
        for (uint32_t c : out) {
            CHECK(c == one);
        }
    }

    // Flat color: unchanged.
    {
        std::vector<uint32_t> in(5 * 4, 0xFF804020);
        CHECK(artUpscale2x(in.data(), 5, 4) == nearest(in, 5, 4));
    }

    // A straight vertical edge: exactly doubled, no blur.
    {
        const int w = 6, h = 6;
        std::vector<uint32_t> in(w * h);
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                in[y * w + x] = x < 3 ? kBlack : kWhite;
            }
        }
        CHECK(artUpscale2x(in.data(), w, h) == nearest(in, w, h));
    }

    // A 45 degree edge (white below the diagonal): the steps get blended
    // corners, and only next to the edge.
    {
        const int w = 8, h = 8;
        std::vector<uint32_t> in(w * h);
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                in[y * w + x] = x <= y ? kWhite : kBlack;
            }
        }
        std::vector<uint32_t> out = artUpscale2x(in.data(), w, h);
        CHECK(out.size() == static_cast<size_t>(w * h * 4));
        int blended = 0;
        for (int y = 0; y < h * 2; y++) {
            for (int x = 0; x < w * 2; x++) {
                uint32_t c = out[y * w * 2 + x];
                if (!pure(c)) {
                    blended++;
                    // Next to the diagonal only.
                    int sx = x / 2;
                    int sy = y / 2;
                    CHECK(sx - sy >= -1 && sx - sy <= 1);
                    // A mix of the two, fully opaque.
                    CHECK((c >> 24) == 0xFF);
                }
            }
        }
        // Interior steps (away from the border) all smoothed.
        CHECK(blended >= w - 2);
        // Far from the edge, untouched.
        CHECK(out[0 * w * 2 + 15] == kBlack);
        CHECK(out[15 * w * 2 + 0] == kWhite);
    }

    // Transparent pixels (alpha 0) around a shape: no half transparent
    // output, whatever is next to what.
    {
        const int w = 8, h = 8;
        std::vector<uint32_t> in(w * h, 0);
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                if (x <= y) {
                    in[y * w + x] = 0xFF20A040;
                }
            }
        }
        for (uint32_t c : artUpscale2x(in.data(), w, h)) {
            uint32_t alpha = c >> 24;
            CHECK(alpha == 0 || alpha == 0xFF);
        }
    }

    // Noise (the game's dithered metal): every output pixel is one of the
    // pixel's own color or a mix of it with a neighbour, never a color from
    // outside; here: channels stay within the image's range.
    {
        const int w = 16, h = 16;
        std::vector<uint32_t> in(w * h);
        uint32_t seed = 12345;
        for (uint32_t& c : in) {
            seed = seed * 1103515245u + 12345u;
            uint32_t v = 0x40 + ((seed >> 16) & 0x7F);
            c = 0xFF000000 | (v << 16) | (v << 8) | v;
        }
        for (uint32_t c : artUpscale2x(in.data(), w, h)) {
            uint32_t v = c & 0xFF;
            CHECK(v >= 0x40 && v <= 0xBF);
        }
    }

    // 4x for portraits only, larger art (backgrounds, whole screens) 2x.
    {
        CHECK(artUpscaleFactor(100, 120) == 4);
        CHECK(artUpscaleFactor(160, 160) == 4);
        CHECK(artUpscaleFactor(161, 100) == 2);
        CHECK(artUpscaleFactor(100, 161) == 2);
        CHECK(artUpscaleFactor(400, 400) == 2);
        CHECK(artUpscaleFactor(640, 480) == 2);
    }

    // 4x is 2x twice: a flat picture stays flat and is 4 times as wide.
    {
        std::vector<uint32_t> in(3 * 2, 0xFF336699);
        std::vector<uint32_t> twice = artUpscale2x(artUpscale2x(in.data(), 3, 2).data(), 6, 4);
        CHECK(twice.size() == static_cast<size_t>(12 * 8));
        for (uint32_t c : twice) {
            CHECK(c == 0xFF336699);
        }
    }

    return 0;
}
