#ifndef FALLOUT_MUI_SURFACE_H_
#define FALLOUT_MUI_SURFACE_H_

namespace fallout {

// The device's screens the mobile UI draws on: the game's (Top) and, on
// dual-screen devices (AYN Thor), the bottom screen (bottom_screen.h).
// Without a bottom screen everything is on Top, as on any phone.
enum class MuiSurface {
    Top,
    Bottom,
};

constexpr int kMuiSurfaceCount = 2;

} // namespace fallout

#endif /* FALLOUT_MUI_SURFACE_H_ */
