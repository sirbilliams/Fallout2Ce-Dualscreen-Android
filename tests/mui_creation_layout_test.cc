// What goes on which screen while making a character (mui_creation_layout.h).

#include <stdio.h>
#include <stdlib.h>

#include "mui_creation_layout.h"

#define CHECK(condition)                                                  \
    do {                                                                  \
        if (!(condition)) {                                               \
            fprintf(stderr, "FAIL: line %d: %s\n", __LINE__, #condition); \
            exit(EXIT_FAILURE);                                           \
        }                                                                 \
    } while (false)

using namespace fallout;

int main()
{
    // The character screen in a game (level ups) keeps its single layout.
    CHECK(creationLayoutFor(false, MuiSurface::Top, true, 0) == CreationLayout::Single);
    // No bottom screen in use, or creation placed on it: single layout.
    CHECK(creationLayoutFor(true, MuiSurface::Top, false, 1) == CreationLayout::Single);
    CHECK(creationLayoutFor(true, MuiSurface::Bottom, true, 0) == CreationLayout::Single);
    // Creation on top with both screens: the setting picks.
    CHECK(creationLayoutFor(true, MuiSurface::Top, true, 0) == CreationLayout::EditorTop);
    CHECK(creationLayoutFor(true, MuiSurface::Top, true, 1) == CreationLayout::SheetTop);
    // Anything else is the default.
    CHECK(creationLayoutFor(true, MuiSurface::Top, true, 7) == CreationLayout::EditorTop);

    printf("mui_creation_layout_test: ok\n");
    return EXIT_SUCCESS;
}
