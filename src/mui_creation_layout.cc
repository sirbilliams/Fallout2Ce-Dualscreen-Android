#include "mui_creation_layout.h"

namespace fallout {

CreationLayout creationLayoutFor(bool creating, MuiSurface creationSurface, bool bottomActive, int setting)
{
    if (!creating || !bottomActive || creationSurface != MuiSurface::Top) {
        return CreationLayout::Single;
    }
    return setting == 1 ? CreationLayout::SheetTop : CreationLayout::EditorTop;
}

} // namespace fallout
