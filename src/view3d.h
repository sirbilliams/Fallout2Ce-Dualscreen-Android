#ifndef VIEW3D_H
#define VIEW3D_H

// Throwaway spike (F2_VIEW3D): a read-only 3D view of the live map in a second
// SDL window with its own OpenGL 3.3 core context. See docs/view3d-spike.md.
#ifdef F2_VIEW3D

#include <SDL.h>

namespace fallout {

// Called once per main-loop iteration; renders the 3D window when it is open.
void view3dTick();

// Called for every SDL event from the input pump. Returns true when the event
// was consumed (F11 toggle, or any event that belongs to the 3D window).
bool view3dHandleEvent(SDL_Event* event);
void view3dIsoChanged(bool enabled);
struct Object;
void view3dFloatText(Object* owner, const char* str);

} // namespace fallout

#endif // F2_VIEW3D

#endif /* VIEW3D_H */
