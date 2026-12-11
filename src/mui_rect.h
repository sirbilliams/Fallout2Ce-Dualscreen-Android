#ifndef FALLOUT_MUI_RECT_H_
#define FALLOUT_MUI_RECT_H_

namespace fallout {

// A rectangle of the mobile UI, in renderer output pixels (mui_draw.h).
// On its own so layout code and its tests need nothing else.
struct MuiRect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;

    bool contains(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
    MuiRect inset(float d) const { return { x + d, y + d, w - d * 2.0f, h - d * 2.0f }; }
    MuiRect inset(float dx, float dy) const { return { x + dx, y + dy, w - dx * 2.0f, h - dy * 2.0f }; }
    float right() const { return x + w; }
    float bottom() const { return y + h; }
    float centerX() const { return x + w / 2.0f; }
    float centerY() const { return y + h / 2.0f; }
};

} // namespace fallout

#endif /* FALLOUT_MUI_RECT_H_ */
