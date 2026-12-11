#include "art_upscale.h"

#include <algorithm>
#include <cmath>

namespace fallout {

namespace {

    // Weighted difference in YUV (brightness counts most): how far apart
    // two colors look. Pixels of different transparency are as far apart
    // as anything gets.
    int colorDistance(uint32_t a, uint32_t b)
    {
        if (a == b) {
            return 0;
        }
        bool opaqueA = (a >> 24) != 0;
        bool opaqueB = (b >> 24) != 0;
        if (opaqueA != opaqueB) {
            return 48 * 255 * 2;
        }
        if (!opaqueA) {
            return 0;
        }
        int dr = static_cast<int>((a >> 16) & 0xFF) - static_cast<int>((b >> 16) & 0xFF);
        int dg = static_cast<int>((a >> 8) & 0xFF) - static_cast<int>((b >> 8) & 0xFF);
        int db = static_cast<int>(a & 0xFF) - static_cast<int>(b & 0xFF);
        float y = 0.299f * dr + 0.587f * dg + 0.114f * db;
        float u = -0.169f * dr - 0.331f * dg + 0.5f * db;
        float v = 0.5f * dr - 0.419f * dg - 0.081f * db;
        return static_cast<int>(48.0f * std::fabs(y) + 7.0f * std::fabs(u) + 6.0f * std::fabs(v));
    }

    // Halfway between two opaque colors.
    uint32_t mix(uint32_t a, uint32_t b)
    {
        uint32_t r = (((a >> 16) & 0xFF) + ((b >> 16) & 0xFF) + 1) / 2;
        uint32_t g = (((a >> 8) & 0xFF) + ((b >> 8) & 0xFF) + 1) / 2;
        uint32_t bl = ((a & 0xFF) + (b & 0xFF) + 1) / 2;
        return 0xFF000000 | (r << 16) | (g << 8) | bl;
    }

} // namespace

std::vector<uint32_t> artUpscale2x(const uint32_t* pixels, int width, int height)
{
    std::vector<uint32_t> out;
    if (pixels == nullptr || width <= 0 || height <= 0) {
        return out;
    }
    int outWidth = width * 2;
    out.resize(static_cast<size_t>(outWidth) * height * 2);

    auto at = [&](int x, int y) {
        x = std::clamp(x, 0, width - 1);
        y = std::clamp(y, 0, height - 1);
        return pixels[static_cast<size_t>(y) * width + x];
    };

    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            uint32_t e = at(x, y);
            // Each of the pixel's four output pixels looks at the corner it
            // sits in: [sx], [sy] point there. The rules are written for the
            // bottom right corner and mirrored for the others.
            for (int sy = -1; sy <= 1; sy += 2) {
                for (int sx = -1; sx <= 1; sx += 2) {
                    auto n = [&](int u, int v) { return at(x + u * sx, y + v * sy); };
                    uint32_t result = e;
                    uint32_t f = n(1, 0);
                    uint32_t h = n(0, 1);
                    if (e != f && e != h) {
                        uint32_t i = n(1, 1);
                        // How strongly an edge runs across the corner (F to
                        // H) against one running into it (E to I).
                        int across = colorDistance(e, n(1, -1)) + colorDistance(e, n(-1, 1))
                            + colorDistance(i, n(2, 0)) + colorDistance(i, n(0, 2))
                            + 4 * colorDistance(h, f);
                        int along = colorDistance(h, n(-1, 0)) + colorDistance(h, n(1, 2))
                            + colorDistance(f, n(2, 1)) + colorDistance(f, n(0, -1))
                            + 4 * colorDistance(e, i);
                        if (across < along) {
                            uint32_t closer = colorDistance(e, f) <= colorDistance(e, h) ? f : h;
                            // Transparency stays all or nothing.
                            if ((closer >> 24) != 0 && (e >> 24) != 0) {
                                result = mix(e, closer);
                            }
                        }
                    }
                    int ox = x * 2 + (sx > 0 ? 1 : 0);
                    int oy = y * 2 + (sy > 0 ? 1 : 0);
                    out[static_cast<size_t>(oy) * outWidth + ox] = result;
                }
            }
        }
    }
    return out;
}

int artUpscaleFactor(int width, int height)
{
    // A 4x texture of a whole screen (640 x 480) is 20 MB and a hitch.
    return std::max(width, height) <= 160 ? 4 : 2;
}

} // namespace fallout
