#ifndef FALLOUT_STICK_MOVE_H_
#define FALLOUT_STICK_MOVE_H_

#include "obj_types.h"

namespace fallout {

// Direct left-stick character control on the map ([touch] left_stick_mode == 1).
// Exploration steers gDude and highlights nearby objects; combat steps a hex
// cursor; right stick pans freely and R3 toggles the precision cursor.

bool stickMoveIsEnabled();
bool stickMoveCursorModeActive();
void stickMoveToggleCursorMode();
void stickMoveRecenterCamera();
void stickMoveSuspend();
void stickMoveReset();

// Called by the steering animation after a hex is committed.
void stickMoveOnHexStep(int rotation);

// Called once per input frame from `gamepadTick()` while playing on the map.
void stickMoveTick(float leftX, float leftY, float rightX, float rightY, float seconds);

// Map button handlers when `stickMoveIsEnabled()` is true. Return true if the
// button was consumed by direct-stick mode.
bool stickMoveHandlePrimary();
bool stickMoveHandleContext();
bool stickMoveHandleBack();
bool stickMoveHandleCycle(int delta);
bool stickMoveHandleRadialDpad(int delta);

// Smoothed 8-way compass heading for map arrows while left-stick steering is
// active, avoiding hex zig-zag jitter on North/South travel.
bool stickMoveMapHeading(float* outX, float* outY);

// Autotest inspection helpers.
int stickMoveCombatCursorTile();
Object* stickMoveFocusedInteractable();

} // namespace fallout

#endif /* FALLOUT_STICK_MOVE_H_ */
