#ifndef FALLOUT_MUI_CREATION_LAYOUT_H_
#define FALLOUT_MUI_CREATION_LAYOUT_H_

#include "mui_surface.h"

namespace fallout {

// How making a character uses the screens (docs/screen-placement.md).
enum class CreationLayout {
    // The character screen alone, as on one screen.
    Single,
    // The editor on the top screen; the picture card and points on the other.
    EditorTop,
    // The whole character, read-only, on the top screen; the editing on the other.
    SheetTop,
};

// [creating] - making a new character; [creationSurface] - where character
// creation is placed; [bottomActive] - the bottom screen is in use;
// [setting] - `[touch] creation_layout`.
CreationLayout creationLayoutFor(bool creating, MuiSurface creationSurface, bool bottomActive, int setting);

} // namespace fallout

#endif /* FALLOUT_MUI_CREATION_LAYOUT_H_ */
