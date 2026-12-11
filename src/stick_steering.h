#ifndef FALLOUT_STICK_STEERING_H_
#define FALLOUT_STICK_STEERING_H_

#include <functional>

namespace fallout {

// Pure isometric hex steering and analog speed logic for direct left-stick
// movement. Engine-independent so it can be unit-tested standalone and shared
// across Fallout 1 / Fallout 2 CE.

// Maximum number of lookahead hex steps planned at once.
constexpr int kStickMaxLookahead = 4;

// Radial deadzone and analog walk/run thresholds.
constexpr float kStickDeadZone = 0.22f;
constexpr float kStickRunEnter = 0.68f;
constexpr float kStickRunExit = 0.58f;

struct StickInput {
    // True when stick magnitude exceeds radial deadzone.
    bool active = false;
    // Unit screen-space heading vector (x right, y down).
    float dirX = 0.0f;
    float dirY = 0.0f;
    // Rescaled magnitude in [0, 1].
    float magnitude = 0.0f;
    // True when analog deflection requests running (with hysteresis).
    bool run = false;
};

struct StickSteeringState {
    bool wasRunning = false;
    bool hasHeading = false;
    float lastDirX = 0.0f;
    float lastDirY = 0.0f;
    // Signed perpendicular screen-pixel offset accumulated from the ideal
    // heading ray. Keeps pure vertical (N/S) and off-axis headings tracking
    // true across hex steps without long-term diagonal drift.
    float crossTrackError = 0.0f;
    int lastRotation = -1;

    void reset()
    {
        wasRunning = false;
        hasHeading = false;
        lastDirX = 0.0f;
        lastDirY = 0.0f;
        crossTrackError = 0.0f;
        lastRotation = -1;
    }
};

// Hex step vectors in world pixels (matching tile.cc `_off_tile` / `dword_51D984`).
// Rotation indices: 0=NE, 1=E, 2=SE, 3=SW, 4=W, 5=NW.
void stickHexStepPixels(int rotation, float* dx, float* dy);

// Evaluates raw controller stick axes in [-1, 1] into normalized heading + run
// state with radial deadzone and walk/run hysteresis.
StickInput stickSteeringEvaluate(float rawX, float rawY, bool forceWalk, StickSteeringState* state);

// Updates persistent cross-track error after the character commits one step in
// [rotation] while steering along ([dirX], [dirY]).
void stickSteeringRecordStep(int rotation, float dirX, float dirY, StickSteeringState* state);

// Plans up to [maxSteps] walkable hex rotations from [startTile] along unit
// heading ([dirX], [dirY]) using ray-error tracking and wall-sliding.
//
// [neighborTile](tile, rotation) returns the adjacent tile index or -1.
// [isWalkable](tile) returns true if the character may enter [tile].
// Writes chosen rotations (0..5) into [outRotations] and returns step count.
int stickSteeringPlanSteps(
    int startTile,
    float dirX,
    float dirY,
    int maxSteps,
    const StickSteeringState& state,
    const std::function<int(int, int)>& neighborTile,
    const std::function<bool(int)>& isWalkable,
    unsigned char* outRotations);

// Picks the single best hex rotation (0..5) for discrete combat hex-cursor
// stepping along unit heading ([dirX], [dirY]), or -1 if no neighbor exists.
int stickSteeringDiscreteRotation(
    int fromTile,
    float dirX,
    float dirY,
    float* crossTrackError,
    const std::function<int(int, int)>& neighborTile);

// Projects a screen-space stick heading ([dirX], [dirY]) into automap space
// and snaps it to the 8 compass directions (biasing toward the 4 cardinal
// hallway axes) with hysteresis stored in [*octant].
bool stickSteeringMapHeading(float dirX, float dirY, int* octant, float* outX, float* outY);

} // namespace fallout

#endif /* FALLOUT_STICK_STEERING_H_ */
