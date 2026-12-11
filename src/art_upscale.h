#ifndef FALLOUT_ART_UPSCALE_H_
#define FALLOUT_ART_UPSCALE_H_

#include <cstdint>
#include <vector>

namespace fallout {

// The game's low resolution art (portraits, backgrounds) redrawn at twice
// its size with an edge directed pixel art scaler: flat areas and straight
// edges are doubled pixel for pixel, the steps of diagonal edges get
// blended corners. Our implementation of the rules of Hyllian's xBR (2011,
// level 1). [pixels] are 0xAARRGGBB, [width] x [height]; returns
// [width] * 2 x [height] * 2 pixels. Alpha in must be 0 or 255 and stays
// that way: a transparent pixel is never blended with an opaque one.
std::vector<uint32_t> artUpscale2x(const uint32_t* pixels, int width, int height);

// How much larger to redraw art of [width] x [height]: 4 (`artUpscale2x`
// twice) for portrait sized art, which is shown many times its size, 2 for
// anything larger.
int artUpscaleFactor(int width, int height);

} // namespace fallout

#endif /* FALLOUT_ART_UPSCALE_H_ */
